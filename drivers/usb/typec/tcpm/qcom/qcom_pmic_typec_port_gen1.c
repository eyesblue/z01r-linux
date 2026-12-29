// SPDX-License-Identifier: GPL-2.0
/*
 * Qualcomm Type-C port backend (1st gen)
 *
 * GEN1 predates the standalone PM8150B-style Type-C register block.
 * Its CC/role controls live in the USBIN peripheral, while the PD PHY
 * is a separate PMIC peripheral.
 */

#include <linux/interrupt.h>
#include <linux/jiffies.h>
#include <linux/kernel.h>
#include <linux/mutex.h>
#include <linux/notifier.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/property.h>
#include <linux/regmap.h>
#include <linux/regulator/consumer.h>
#include <linux/slab.h>
#include <linux/usb/pd.h>
#include <linux/usb/tcpm.h>
#include <linux/workqueue.h>

#include "qcom_pmic_typec.h"
#include "qcom_pmic_typec_port.h"
#include "qcom_pmic_typec_port_gen1.h"

/* USBIN Type-C status */
#define TYPEC_STATUS_1_REG				0x0b
#define  UFP_TYPEC_MASK					GENMASK(7, 5)
#define  UFP_TYPEC_RDSTD				BIT(7)
#define  UFP_TYPEC_RD1P5				BIT(6)
#define  UFP_TYPEC_RD3P0				BIT(5)

#define TYPEC_STATUS_2_REG				0x0c
#define  DFP_TYPEC_MASK					GENMASK(3, 0)
#define  DFP_RD_OPEN					BIT(3)
#define  DFP_RD_RA_VCONN				BIT(2)
#define  DFP_RD_RD					BIT(1)
#define  DFP_RA_RA					BIT(0)

#define TYPEC_STATUS_4_REG				0x0e
#define  UFP_DFP_MODE_STATUS				BIT(7)
#define  TYPEC_VBUS_STATUS				BIT(6)
#define  TYPEC_VBUS_ERROR				BIT(5)
#define  TYPEC_DEBOUNCE_DONE				BIT(4)
#define  CC_ORIENTATION					BIT(1)
#define  CC_ATTACHED					BIT(0)

/* USBIN Type-C configuration */
#define TYPEC_CFG_REG					0x58
#define  TYPEC_OR_U_USB					BIT(0)

#define TYPEC_CFG_2_REG					0x59
#define  EN_TRY_SOURCE_MODE				BIT(3)
#define  EN_80UA_180UA_CUR_SOURCE			BIT(0)

#define TYPEC_CFG_3_REG					0x5a
#define  EN_TRYSINK_MODE				BIT(2)

/* Software selects the CC pin through VCONN_EN_ORIENTATION. */
#define TAPER_TIMER_SEL_CFG_REG				0x64
#define  TYPEC_SPARE_CFG				BIT(7)

#define TYPEC_INTRPT_ENB_REG				0x67
#define  VBUS_ERROR_INT_EN				BIT(5)
#define  DEBOUNCE_DONE_INT_EN				BIT(3)
#define  CCSTATE_CHANGE_INT_EN				BIT(2)
#define  VBUS_DEASSERT_INT_EN				BIT(1)
#define  VBUS_ASSERT_INT_EN				BIT(0)

#define TYPEC_SW_CTRL_REG				0x68
#define  EXIT_SNK_BASED_ON_CC				BIT(7)
#define  VCONN_EN_ORIENTATION				BIT(6)
#define  VCONN_EN_SRC					BIT(4)
#define  VCONN_EN_VALUE					BIT(3)
#define  POWER_ROLE_CMD_MASK				GENMASK(2, 0)
#define  UFP_EN_CMD					BIT(2)
#define  DFP_EN_CMD					BIT(1)
#define  TYPEC_DISABLE_CMD				BIT(0)

/* GEN1 TYPEC_PBS_WA_BIT workaround used by the downstream SMB2 driver. */
/* Offset of the MISC peripheral from the USBIN base that holds Type-C. */
#define MISC_BASE_OFFSET				0x300
#define MISC_CFG_REG					0x52
#define  TCC_DEBOUNCE_20MS				BIT(5)
#define TM_IO_DTEST4_SEL				0xe9
#define PBS_CRUDE_SENSOR_ENABLE				0xa5
/* MISC registers from 0xa0 up take one write after each unlock. */
#define MISC_SEC_ACCESS					0xd0
#define  MISC_SEC_UNLOCK				0xa5

/*
 * GEN1 has no vSafe0V detection for sourced VBUS. The downstream policy
 * engine waits 500 ms between switching the source off and sending PS_RDY in
 * a power role swap. TCPM itself waits PD_T_CC_DEBOUNCE after VBUS is gone,
 * so report VBUS for the rest of that time. The sum stays below
 * tSrcSwapStdby (650 ms).
 */
#define SRC_OFF_TO_PS_RDY_MS				500
#define SRC_DISCHARGE_MS	(SRC_OFF_TO_PS_RDY_MS - PD_T_CC_DEBOUNCE)

/* Interrupt numbers */
#define PMIC_TYPEC_CHANGE_IRQ				0x0

struct gen1_typec_port {
	struct device		*dev;
	struct tcpm_port	*tcpm_port;
	struct regmap		*regmap;
	u32			base;
	int			irq;

	struct regulator	*vbus;
	struct notifier_block	vbus_nb;
	struct delayed_work	discharge_work;
	unsigned long		discharge_end;	/* jiffies */
	bool			vbus_enabled;
	bool			vbus_present;
	bool			vbus_valid;
	bool			fast_debounce;
	bool			cc_locked;	/* CC pin selected by software */
	bool			exit_on_cc;	/* EXIT_SNK_BASED_ON_CC is set */
	unsigned int		role;	/* last commanded power role */
	struct mutex		lock; /* serializes register RMW and VBUS state */
};

const struct pmic_typec_port_resources gen1_port_res = {
	.nr_irqs = 1,
	.irq_params = {
		{
			.irq_name = "type-c-change",
			.virq = PMIC_TYPEC_CHANGE_IRQ,
		},
	},
};

/*
 * Failure of this workaround write is non-fatal and
 * we can continue with the role transition.
 */
static void gen1_typec_pbs_wa(struct gen1_typec_port *port, bool sink)
{
	const struct reg_sequence seq[] = {
		{ port->base + MISC_BASE_OFFSET + MISC_SEC_ACCESS,
		  MISC_SEC_UNLOCK },
		{ port->base + MISC_BASE_OFFSET + TM_IO_DTEST4_SEL,
		  sink ? 0 : PBS_CRUDE_SENSOR_ENABLE },
	};
	int ret;

	ret = regmap_multi_reg_write(port->regmap, seq, ARRAY_SIZE(seq));
	if (!ret)
		return;

	dev_warn(port->dev,
		 "failed to update GEN1 Type-C PBS workaround: %d\n",
		 ret);
}

/* Failure is not fatal: the port then keeps the previous debounce time. */
static void gen1_typec_set_fast_debounce(struct gen1_typec_port *port, bool on)
{
	int ret;

	if (port->fast_debounce == on)
		return;

	ret = regmap_update_bits(port->regmap, port->base +
				 MISC_BASE_OFFSET + MISC_CFG_REG,
				 TCC_DEBOUNCE_20MS,
				 on ? TCC_DEBOUNCE_20MS : 0);
	if (ret)
		dev_warn(port->dev, "failed to set GEN1 tCC debounce: %d\n",
			 ret);
	else
		port->fast_debounce = on;
}

static int gen1_typec_unlock_cc(struct gen1_typec_port *port)
{
	int ret;

	ret = regmap_update_bits(port->regmap,
				 port->base + TAPER_TIMER_SEL_CFG_REG,
				 TYPEC_SPARE_CFG, 0);
	if (ret)
		dev_err(port->dev, "failed to release the CC pin: %d\n", ret);
	else
		port->cc_locked = false;

	return ret;
}

static int gen1_typec_set_power_role(struct gen1_typec_port *port,
				     unsigned int role)
{
	int ret;

	/* Disabled or toggling: hardware must find the CC pin again. */
	if (role != UFP_EN_CMD && role != DFP_EN_CMD) {
		ret = gen1_typec_unlock_cc(port);
		if (ret)
			return ret;
	}

	/*
	 * Like downstream, debounce CC for 20 ms instead of about 120 ms while
	 * the port goes straight from source to sink or back, which happens in
	 * a power role swap and in Try.SNK. The IRQ handler restores the
	 * default when CC has settled in the new role.
	 */
	/*
	 * The last term keeps the short debounce when the same role is
	 * commanded again before the IRQ handler has seen CC settle.
	 */
	gen1_typec_set_fast_debounce(port,
				     (port->role == DFP_EN_CMD && role == UFP_EN_CMD) ||
				     (port->role == UFP_EN_CMD && role == DFP_EN_CMD) ||
				     (port->role == role && port->fast_debounce));

	gen1_typec_pbs_wa(port, role == UFP_EN_CMD);

	/* A new role ends the hard reset, see gen1_typec_set_snk_hard_reset(). */
	ret = regmap_update_bits(port->regmap,
				 port->base + TYPEC_SW_CTRL_REG,
				 POWER_ROLE_CMD_MASK | EXIT_SNK_BASED_ON_CC,
				 role);
	if (ret) {
		dev_err(port->dev, "failed to set Type-C power role: %d\n", ret);
	} else {
		port->role = role;
		port->exit_on_cc = false;
	}

	return ret;
}

/* Sourced VBUS is still present while enabled or discharging. */
static bool gen1_typec_source_vbus(struct gen1_typec_port *port)
{
	return port->vbus_enabled ||
	       time_before(jiffies, port->discharge_end);
}

static void gen1_typec_discharge_work(struct work_struct *work)
{
	struct gen1_typec_port *port =
		container_of(to_delayed_work(work), struct gen1_typec_port,
			     discharge_work);

	/* TCPM reads get_vbus() again, so a new source enable is harmless. */
	mutex_lock(&port->lock);
	if (port->tcpm_port)
		tcpm_vbus_change(port->tcpm_port);
	mutex_unlock(&port->lock);
}

static int gen1_typec_get_vbus(struct tcpc_dev *tcpc)
{
	struct pmic_typec *tcpm = tcpc_to_tcpm(tcpc);
	struct gen1_typec_port *port = tcpm->pmic_typec_port;
	unsigned int status;
	int ret;

	mutex_lock(&port->lock);
	ret = regmap_read(port->regmap, port->base +
			  TYPEC_STATUS_4_REG, &status);
	if (ret)
		ret = gen1_typec_source_vbus(port);
	else
		ret = gen1_typec_source_vbus(port) ||
		      !!(status & TYPEC_VBUS_STATUS);
	mutex_unlock(&port->lock);

	return ret;
}

static int gen1_typec_set_vbus(struct tcpc_dev *tcpc, bool on, bool sink)
{
	struct pmic_typec *tcpm = tcpc_to_tcpm(tcpc);
	struct gen1_typec_port *port = tcpm->pmic_typec_port;
	bool changed = false;
	int ret = 0;

	if (!port->vbus)
		return 0;

	mutex_lock(&port->lock);

	if (port->vbus_enabled == on)
		goto out;

	if (on)
		ret = regulator_enable(port->vbus);
	else
		ret = regulator_disable(port->vbus);

	if (!ret) {
		port->vbus_enabled = on;
		changed = true;
		if (!on)
			port->discharge_end = jiffies +
				msecs_to_jiffies(SRC_DISCHARGE_MS);
	}

out:
	/*
	 * set_vbus() may run during tcpm_register_port() before port_start()
	 * provides tcpm_port. Once registered, notify TCPM whenever the
	 * source regulator actually changes state. get_vbus() also accounts
	 * for vbus_enabled when GEN1 does not reflect sourced VBUS in
	 * TYPEC_VBUS_STATUS. After a disable, notify once VBUS has had time
	 * to discharge. tcpm_vbus_change() only queues work, so it is safe
	 * under the lock that port_stop() uses to clear tcpm_port.
	 */
	if (changed && port->tcpm_port) {
		if (on)
			tcpm_vbus_change(port->tcpm_port);
		else
			mod_delayed_work(system_percpu_wq,
					 &port->discharge_work,
					 msecs_to_jiffies(SRC_DISCHARGE_MS));
	}
	mutex_unlock(&port->lock);

	return ret;
}

static int gen1_typec_get_cc(struct tcpc_dev *tcpc,
			     enum typec_cc_status *cc1,
			     enum typec_cc_status *cc2)
{
	struct pmic_typec *tcpm = tcpc_to_tcpm(tcpc);
	struct gen1_typec_port *port = tcpm->pmic_typec_port;
	enum typec_cc_status active = TYPEC_CC_OPEN;
	unsigned int status1, status2, status4;
	bool orientation_cc2;
	int ret;

	*cc1 = TYPEC_CC_OPEN;
	*cc2 = TYPEC_CC_OPEN;

	mutex_lock(&port->lock);

	ret = regmap_read(port->regmap, port->base +
			  TYPEC_STATUS_4_REG, &status4);
	if (ret)
		goto out;

	if (!(status4 & CC_ATTACHED))
		goto out;

	/*
	 * CC is not stable until tCCDebounce has elapsed. TCPM ignores
	 * -EBUSY and the DEBOUNCE_DONE interrupt triggers a new read.
	 */
	if (!(status4 & TYPEC_DEBOUNCE_DONE)) {
		ret = -EBUSY;
		goto out;
	}

	ret = regmap_read(port->regmap, port->base +
			  TYPEC_STATUS_1_REG, &status1);
	if (ret)
		goto out;

	ret = regmap_read(port->regmap, port->base +
			  TYPEC_STATUS_2_REG, &status2);
	if (ret)
		goto out;

	orientation_cc2 = !!(status4 & CC_ORIENTATION);

	if (status4 & UFP_DFP_MODE_STATUS) {
		/* Local port is DFP/source; decode the partner's Rd/Ra. */
		switch (status2 & DFP_TYPEC_MASK) {
		case DFP_RA_RA:
			*cc1 = TYPEC_CC_RA;
			*cc2 = TYPEC_CC_RA;
			goto out;
		case DFP_RD_RD:
			*cc1 = TYPEC_CC_RD;
			*cc2 = TYPEC_CC_RD;
			goto out;
		case DFP_RD_RA_VCONN:
			active = TYPEC_CC_RD;
			*cc1 = TYPEC_CC_RA;
			*cc2 = TYPEC_CC_RA;
			break;
		case DFP_RD_OPEN:
			active = TYPEC_CC_RD;
			break;
		default:
			dev_dbg(port->dev, "unhandled GEN1 DFP status %#x\n",
				status2);
			goto out;
		}
	} else {
		/* Local port is UFP/sink; decode the partner's advertised Rp. */
		switch (status1 & UFP_TYPEC_MASK) {
		case UFP_TYPEC_RDSTD:
			active = TYPEC_CC_RP_DEF;
			break;
		case UFP_TYPEC_RD1P5:
			active = TYPEC_CC_RP_1_5;
			break;
		case UFP_TYPEC_RD3P0:
			active = TYPEC_CC_RP_3_0;
			break;
		default:
			dev_dbg(port->dev, "unhandled GEN1 UFP status %#x\n",
				status1);
			goto out;
		}
	}

	if (orientation_cc2)
		*cc2 = active;
	else
		*cc1 = active;

out:
	mutex_unlock(&port->lock);
	return ret;
}

static int gen1_typec_set_cc(struct tcpc_dev *tcpc,
			     enum typec_cc_status cc)
{
	struct pmic_typec *tcpm = tcpc_to_tcpm(tcpc);
	struct gen1_typec_port *port = tcpm->pmic_typec_port;
	unsigned int role;
	unsigned int rp_current = 0;
	int ret;

	switch (cc) {
	case TYPEC_CC_OPEN:
		role = TYPEC_DISABLE_CMD;
		break;
	case TYPEC_CC_RD:
		role = UFP_EN_CMD;
		break;
	case TYPEC_CC_RP_DEF:
		role = DFP_EN_CMD;
		rp_current = 0;
		break;
	case TYPEC_CC_RP_1_5:
	case TYPEC_CC_RP_3_0:
		/*
		 * GEN1 can only source 80 uA (default) or 180 uA (1.5 A).
		 * Advertise 1.5 A for 3.0 A requests, TCPM ignores set_cc()
		 * errors and would otherwise keep a stale Rp.
		 */
		role = DFP_EN_CMD;
		rp_current = EN_80UA_180UA_CUR_SOURCE;
		break;
	default:
		return -EINVAL;
	}

	mutex_lock(&port->lock);

	if (role == DFP_EN_CMD) {
		ret = regmap_update_bits(port->regmap,
					 port->base + TYPEC_CFG_2_REG,
					 EN_80UA_180UA_CUR_SOURCE,
					 rp_current);
		if (ret)
			goto out;
	}

	ret = gen1_typec_set_power_role(port, role);

out:
	mutex_unlock(&port->lock);
	return ret;
}

static int gen1_typec_set_polarity(struct tcpc_dev *tcpc,
				   enum typec_cc_polarity polarity)
{
	struct pmic_typec *tcpm = tcpc_to_tcpm(tcpc);
	struct gen1_typec_port *port = tcpm->pmic_typec_port;
	unsigned int status4;
	int ret;

	/*
	 * USB PHY orientation is handled outside this PMIC Type-C block, but
	 * the PD PHY uses the CC pin that this block selects. In a power role
	 * swap both ports present Rd for a while. GEN1 then reports a detach
	 * and loses the orientation, so PS_RDY would go out on the wrong pin.
	 * Like downstream, let software hold the pin while attached.
	 * VCONN_EN_ORIENTATION selects the VCONN pin, the opposite one.
	 */
	mutex_lock(&port->lock);

	ret = regmap_read(port->regmap, port->base +
			  TYPEC_STATUS_4_REG, &status4);
	if (ret)
		goto out;

	/* TCPM also resets the polarity after a detach. */
	if (!(status4 & CC_ATTACHED)) {
		ret = gen1_typec_unlock_cc(port);
		goto out;
	}

	ret = regmap_update_bits(port->regmap,
				 port->base + TYPEC_SW_CTRL_REG,
				 VCONN_EN_ORIENTATION,
				 polarity == TYPEC_POLARITY_CC2 ?
				 0 : VCONN_EN_ORIENTATION);
	if (ret)
		goto out;

	ret = regmap_update_bits(port->regmap,
				 port->base + TAPER_TIMER_SEL_CFG_REG,
				 TYPEC_SPARE_CFG, TYPEC_SPARE_CFG);
	if (!ret)
		port->cc_locked = true;

out:
	mutex_unlock(&port->lock);
	return ret;
}

static int gen1_typec_set_vconn(struct tcpc_dev *tcpc, bool on)
{
	struct pmic_typec *tcpm = tcpc_to_tcpm(tcpc);
	struct gen1_typec_port *port = tcpm->pmic_typec_port;
	unsigned int status4, orientation, mask, val;
	int ret;

	mutex_lock(&port->lock);

	ret = regmap_read(port->regmap, port->base +
			  TYPEC_STATUS_4_REG, &status4);
	if (ret)
		goto out;

	/* VCONN is driven on the inactive CC pin. */
	orientation = (status4 & CC_ORIENTATION) ?
		      0 : VCONN_EN_ORIENTATION;

	if (on && port->cc_locked) {
		/* set_polarity() has already selected the pin. */
		mask = VCONN_EN_VALUE;
		val = VCONN_EN_VALUE;
	} else if (on) {
		mask = VCONN_EN_ORIENTATION | VCONN_EN_VALUE;
		val = orientation | VCONN_EN_VALUE;
	} else {
		mask = VCONN_EN_VALUE;
		val = 0;
	}

	ret = regmap_update_bits(port->regmap,
				 port->base + TYPEC_SW_CTRL_REG,
				 mask, val);

out:
	mutex_unlock(&port->lock);
	return ret;
}

/*
 * After a hard reset the source turns VBUS off for up to a second. The hardware
 * takes that for a detach, although Rp is still there. TCPM then starts over
 * with a new connection and also forgets how many hard resets it has sent.
 *
 * Like downstream, force the sink role, so Rd stays, and let the hardware look
 * at CC instead of VBUS for the time of the hard reset. The forced role stays
 * until TCPM sets another one, as after a power role swap.
 *
 * Downstream has a workaround for PMI8998 2.x, which may miss a removal on CC2
 * in this mode. It is not needed here: TCPM only asks for this mode while it is
 * attached, and then it detaches when VBUS is not back in time, or when VBUS
 * goes away later on, even if CC still looks connected.
 */
static void gen1_typec_set_snk_hard_reset(struct tcpc_dev *tcpc, bool on)
{
	struct pmic_typec *tcpm = tcpc_to_tcpm(tcpc);
	struct gen1_typec_port *port = tcpm->pmic_typec_port;
	unsigned int status4;
	int ret = 0;

	mutex_lock(&port->lock);

	if (port->exit_on_cc == on)
		goto out;

	if (on) {
		ret = regmap_read(port->regmap, port->base +
				  TYPEC_STATUS_4_REG, &status4);
		/* Too late if the port has left the sink role already. */
		if (ret || !(status4 & CC_ATTACHED) ||
		    (status4 & UFP_DFP_MODE_STATUS))
			goto out;

		ret = gen1_typec_set_power_role(port, UFP_EN_CMD);
		if (ret)
			goto out;
	}

	ret = regmap_update_bits(port->regmap,
				 port->base + TYPEC_SW_CTRL_REG,
				 EXIT_SNK_BASED_ON_CC,
				 on ? EXIT_SNK_BASED_ON_CC : 0);
	if (!ret)
		port->exit_on_cc = on;

out:
	mutex_unlock(&port->lock);

	/* Not fatal: the port detaches and attaches again. */
	if (ret)
		dev_warn(port->dev, "failed to %s the sink for a hard reset: %d\n",
			 on ? "hold" : "release", ret);
}

/*
 * A port that found its partner by toggling has no forced role. When the
 * source removes VBUS and Rp in a power role swap, the hardware takes that for
 * a detach and toggles again, so Rd is gone while the partner still needs it.
 *
 * Like downstream, force the present role. It stays until TCPM sets another
 * one, or until the port is reset or detached.
 */
static void gen1_typec_hold_power_role(struct tcpc_dev *tcpc,
				       enum typec_role role)
{
	struct pmic_typec *tcpm = tcpc_to_tcpm(tcpc);
	struct gen1_typec_port *port = tcpm->pmic_typec_port;

	mutex_lock(&port->lock);

	/* Errors are logged. Not fatal: the swap may still work. */
	if (!port->role)
		gen1_typec_set_power_role(port, role == TYPEC_SINK ?
					  UFP_EN_CMD : DFP_EN_CMD);

	mutex_unlock(&port->lock);
}

static int gen1_typec_start_toggling(struct tcpc_dev *tcpc,
				     enum typec_port_type port_type,
				     enum typec_cc_status cc)
{
	struct pmic_typec *tcpm = tcpc_to_tcpm(tcpc);
	struct gen1_typec_port *port = tcpm->pmic_typec_port;
	unsigned int role;
	unsigned int try_src = 0;
	unsigned int try_snk = 0;
	int ret;

	switch (port_type) {
	case TYPEC_PORT_SRC:
		role = DFP_EN_CMD;
		break;
	case TYPEC_PORT_SNK:
		role = UFP_EN_CMD;
		break;
	case TYPEC_PORT_DRP:
		/*
		 * Neither UFP_EN_CMD nor DFP_EN_CMD: no forced role, so the
		 * hardware toggles. Try.SNK was once disabled here because of a
		 * latched VBUS_ERROR status and that change was reverted; the
		 * status is also seen on healthy connections (see the IRQ
		 * handler).
		 */
		role = 0;
		/*
		 * Like the PM8150B backend, keep hardware Try.SNK enabled
		 * while TCPM owns the policy state machine.
		 */
		try_snk = EN_TRYSINK_MODE;
		break;
	default:
		return -EINVAL;
	}

	mutex_lock(&port->lock);

	ret = regmap_update_bits(port->regmap,
				 port->base + TYPEC_CFG_2_REG,
				 EN_TRY_SOURCE_MODE, try_src);
	if (ret)
		goto out;

	ret = regmap_update_bits(port->regmap,
				 port->base + TYPEC_CFG_3_REG,
				 EN_TRYSINK_MODE, try_snk);
	if (ret)
		goto out;

	/* Disable first so the state machine restarts toggling. */
	ret = gen1_typec_set_power_role(port, TYPEC_DISABLE_CMD);
	if (ret)
		goto out;

	ret = gen1_typec_set_power_role(port, role);

out:
	mutex_unlock(&port->lock);
	return ret;
}

static void gen1_typec_check_state(struct gen1_typec_port *port, bool force)
{
	unsigned int status4;
	bool vbus;
	bool vbus_changed = false;

	/*
	 * GEN1 exposes a single aggregate Type-C change interrupt. Always
	 * notify TCPM of CC changes. Only generate a VBUS event when the
	 * hardware VBUS state changes, or on the first observation so TCPM
	 * can establish the initial vSafe0V state.
	 */
	mutex_lock(&port->lock);

	if (!regmap_read(port->regmap, port->base +
			 TYPEC_STATUS_4_REG, &status4)) {
		/*
		 * GEN1 can retain this detection status with valid sink VBUS.
		 * Like downstream, keep it diagnostic; source faults use the
		 * regulator notifier. Always pass CC/VBUS changes to TCPM below.
		 */
		if (status4 & TYPEC_VBUS_ERROR)
			dev_dbg_ratelimited(port->dev,
					    "GEN1 VBUS detection status: %#x\n",
					    status4);

		if ((status4 & CC_ATTACHED) && (status4 & TYPEC_DEBOUNCE_DONE) &&
		    !!(status4 & UFP_DFP_MODE_STATUS) == (port->role == DFP_EN_CMD))
			gen1_typec_set_fast_debounce(port, false);

		vbus = !!(status4 & TYPEC_VBUS_STATUS);

		if (force || !port->vbus_valid || vbus != port->vbus_present) {
			port->vbus_present = vbus;
			port->vbus_valid = true;
			vbus_changed = true;
		}
	}

	mutex_unlock(&port->lock);

	/*
	 * No lock needed: before port_stop() clears tcpm_port, the IRQ is
	 * disabled and the resume work cancelled.
	 */
	if (port->tcpm_port) {
		if (vbus_changed)
			tcpm_vbus_change(port->tcpm_port);

		tcpm_cc_change(port->tcpm_port);
	}
}

static irqreturn_t gen1_typec_irq(int irq, void *data)
{
	gen1_typec_check_state(data, false);

	return IRQ_HANDLED;
}

static void gen1_typec_port_resume(struct pmic_typec *tcpm)
{
	gen1_typec_check_state(tcpm->pmic_typec_port, true);
}

static int gen1_typec_vbus_fault(struct notifier_block *nb,
				unsigned long event, void *unused)
{
	struct gen1_typec_port *port = container_of(nb, struct gen1_typec_port,
						    vbus_nb);

	if (!(event & (REGULATOR_EVENT_FAIL | REGULATOR_EVENT_OVER_CURRENT)))
		return NOTIFY_DONE;

	/* Queue recovery without taking TCPM or regulator locks in the callback. */
	tcpm_port_error_recovery(port->tcpm_port);
	return NOTIFY_OK;
}

static int gen1_typec_port_start(struct pmic_typec *tcpm,
				 struct tcpm_port *tcpm_port)
{
	struct gen1_typec_port *port = tcpm->pmic_typec_port;
	unsigned int irq_mask;
	int ret;

	/*
	 * TYPE_C_OR_U_USB == 0 selects the Type-C state machine on GEN1.
	 */
	ret = regmap_update_bits(port->regmap,
				 port->base + TYPEC_CFG_REG,
				 TYPEC_OR_U_USB, 0);
	if (ret)
		return ret;

	/*
	 * GEN1 exposes a single aggregate type-c-change interrupt, the
	 * handler re-reads TYPEC_STATUS_4 to find out what changed.
	 */
	irq_mask = CCSTATE_CHANGE_INT_EN | DEBOUNCE_DONE_INT_EN |
		   VBUS_ASSERT_INT_EN | VBUS_DEASSERT_INT_EN |
		   VBUS_ERROR_INT_EN;

	ret = regmap_write(port->regmap,
			   port->base + TYPEC_INTRPT_ENB_REG,
			   irq_mask);
	if (ret)
		return ret;

	/* A previous boot stage or driver instance may have left this set. */
	ret = regmap_update_bits(port->regmap, port->base +
				 MISC_BASE_OFFSET + MISC_CFG_REG,
				 TCC_DEBOUNCE_20MS, 0);
	if (ret)
		return ret;

	ret = gen1_typec_unlock_cc(port);
	if (ret)
		return ret;

	/*
	 * Select software control for VCONN, initially disabled. Do not keep a
	 * hard reset setting from before either.
	 */
	ret = regmap_update_bits(port->regmap,
				 port->base + TYPEC_SW_CTRL_REG,
				 EXIT_SNK_BASED_ON_CC |
				 VCONN_EN_SRC | VCONN_EN_VALUE,
				 VCONN_EN_SRC);
	if (ret)
		return ret;

	/*
	 * The IRQ handler and the regulator notifier use tcpm_port without a
	 * check under lock, so publish it before registering either of them.
	 */
	port->tcpm_port = tcpm_port;
	if (port->vbus) {
		port->vbus_nb.notifier_call = gen1_typec_vbus_fault;
		ret = regulator_register_notifier(port->vbus, &port->vbus_nb);
		if (ret) {
			port->tcpm_port = NULL;
			return ret;
		}
	}
	enable_irq(port->irq);

	return 0;
}

static void gen1_typec_port_stop(struct pmic_typec *tcpm)
{
	struct gen1_typec_port *port = tcpm->pmic_typec_port;

	disable_irq(port->irq);
	if (port->vbus)
		regulator_unregister_notifier(port->vbus, &port->vbus_nb);
	/* Later set_vbus() calls must not queue the work again. */
	mutex_lock(&port->lock);
	port->tcpm_port = NULL;
	mutex_unlock(&port->lock);
	cancel_delayed_work_sync(&port->discharge_work);
}

int qcom_pmic_typec_gen1_port_probe(struct platform_device *pdev,
				    struct pmic_typec *tcpm,
				    const struct pmic_typec_port_resources *res,
				    struct regmap *regmap,
				    u32 base)
{
	struct device *dev = &pdev->dev;
	struct gen1_typec_port *port;
	struct fwnode_handle *connector;
	int ret;

	if (!res->nr_irqs || res->nr_irqs > PMIC_TYPEC_MAX_IRQS)
		return -EINVAL;

	port = devm_kzalloc(dev, sizeof(*port), GFP_KERNEL);
	if (!port)
		return -ENOMEM;

	connector = device_get_named_child_node(dev, "connector");
	if (!connector)
		return -EINVAL;

	port->vbus = devm_of_regulator_get_optional(dev,
						    to_of_node(connector),
						    "vbus");
	fwnode_handle_put(connector);
	if (IS_ERR(port->vbus)) {
		if (PTR_ERR(port->vbus) != -ENODEV)
			return PTR_ERR(port->vbus);
		port->vbus = NULL;
	}

	port->irq = platform_get_irq_byname(pdev,
					    res->irq_params[0].irq_name);
	if (port->irq < 0)
		return port->irq;

	port->dev = dev;
	port->regmap = regmap;
	port->base = base;
	port->discharge_end = jiffies;
	mutex_init(&port->lock);
	INIT_DELAYED_WORK(&port->discharge_work, gen1_typec_discharge_work);

	/*
	 * IRQF_NO_AUTOEN: the handler needs tcpm_port, which only exists
	 * once port_start() runs, so that enables the IRQ.
	 */
	ret = devm_request_threaded_irq(dev, port->irq, NULL,
					gen1_typec_irq,
					IRQF_ONESHOT | IRQF_NO_AUTOEN,
					res->irq_params[0].irq_name, port);
	if (ret)
		return ret;

	tcpm->pmic_typec_port = port;

	tcpm->tcpc.get_vbus = gen1_typec_get_vbus;
	tcpm->tcpc.set_vbus = gen1_typec_set_vbus;
	tcpm->tcpc.get_cc = gen1_typec_get_cc;
	tcpm->tcpc.set_cc = gen1_typec_set_cc;
	tcpm->tcpc.set_polarity = gen1_typec_set_polarity;
	tcpm->tcpc.set_vconn = gen1_typec_set_vconn;
	tcpm->tcpc.start_toggling = gen1_typec_start_toggling;
	tcpm->tcpc.set_snk_hard_reset = gen1_typec_set_snk_hard_reset;
	tcpm->tcpc.hold_power_role = gen1_typec_hold_power_role;

	tcpm->port_start = gen1_typec_port_start;
	tcpm->port_stop = gen1_typec_port_stop;
	tcpm->port_resume = gen1_typec_port_resume;

	return 0;
}
