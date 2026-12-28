// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (c) 2016-2019 The Linux Foundation. All rights reserved.
 * Copyright (c) 2023, Linaro Ltd.
 * Author: Casey Connolly <casey.connolly@linaro.org>
 *
 * This driver is for the switch-mode battery charger and boost
 * hardware found in pmi8998 and related PMICs.
 */

#include <linux/bits.h>
#include <linux/iio/consumer.h>
#include <linux/interrupt.h>
#include <linux/kernel.h>
#include <linux/minmax.h>
#include <linux/module.h>
#include <linux/power/qcom_smbx_z01r.h>
#include <linux/mutex.h>
#include <linux/platform_device.h>
#include <linux/pm_wakeirq.h>
#include <linux/of.h>
#include <linux/of_platform.h>
#include <linux/power_supply.h>
#include <linux/regmap.h>
#include <linux/string.h>
#include <linux/timekeeping.h>
#include <linux/types.h>
#include <linux/workqueue.h>

enum smb_generation {
	SMB2,
	SMB5,
};

#define SMB_REG_OFFSET(smb) ((smb)->gen == SMB2 ? 0x600 : 0x100)

/* clang-format off */
#define BATTERY_CHARGER_STATUS_1			0x06
#define BVR_INITIAL_RAMP_BIT				BIT(7)
#define CC_SOFT_TERMINATE_BIT				BIT(6)
#define STEP_CHARGING_STATUS_SHIFT			3
#define STEP_CHARGING_STATUS_MASK			GENMASK(5, 3)
#define BATTERY_CHARGER_STATUS_MASK			GENMASK(2, 0)

#define BATTERY_CHARGER_STATUS_2			0x07
#define INPUT_CURRENT_LIMITED_BIT			BIT(7)
#define CHARGER_ERROR_STATUS_SFT_EXPIRE_BIT		BIT(6)
#define SMB2_CHARGER_ERROR_STATUS_BAT_OV_BIT		BIT(5)
#define CHARGER_ERROR_STATUS_BAT_TERM_MISSING_BIT	BIT(4)
#define BAT_TEMP_STATUS_MASK				GENMASK(3, 0)
#define BAT_TEMP_STATUS_SOFT_LIMIT_MASK			GENMASK(3, 2)
#define SMB2_BAT_TEMP_STATUS_HOT_SOFT_LIMIT_BIT		BIT(3)
#define SMB2_BAT_TEMP_STATUS_COLD_SOFT_LIMIT_BIT	BIT(2)
#define SMB2_BAT_TEMP_STATUS_TOO_HOT_BIT			BIT(1)
#define SMB2_BAT_TEMP_STATUS_TOO_COLD_BIT		BIT(0)

#define SMB5_CHARGER_ERROR_STATUS_BAT_OV_BIT		BIT(1)
#define SMB5_BAT_TEMP_STATUS_HOT_SOFT_BIT		BIT(5)
#define SMB5_BAT_TEMP_STATUS_COLD_SOFT_BIT		BIT(4)
#define SMB5_BAT_TEMP_STATUS_TOO_HOT_BIT			BIT(3)
#define SMB5_BAT_TEMP_STATUS_TOO_COLD_BIT		BIT(2)

#define BATTERY_CHARGER_STATUS_4			0x0A
#define CHARGE_CURRENT_POST_JEITA_MASK			GENMASK(7, 0)

#define BATTERY_CHARGER_STATUS_7			0x0D
#define ENABLE_TRICKLE_BIT				BIT(7)
#define ENABLE_PRE_CHARGING_BIT				BIT(6)
#define ENABLE_FAST_CHARGING_BIT			BIT(5)
#define ENABLE_FULLON_MODE_BIT				BIT(4)
#define TOO_COLD_ADC_BIT				BIT(3)
#define TOO_HOT_ADC_BIT					BIT(2)
#define HOT_SL_ADC_BIT					BIT(1)
#define COLD_SL_ADC_BIT					BIT(0)

#define CHARGING_ENABLE_CMD				0x42
#define CHARGING_ENABLE_CMD_BIT				BIT(0)

#define CHGR_CFG2					0x51
#define CHG_EN_SRC_BIT					BIT(7)
#define CHG_EN_POLARITY_BIT				BIT(6)
#define PRETOFAST_TRANSITION_CFG_BIT			BIT(5)
#define BAT_OV_ECC_BIT					BIT(4)
#define I_TERM_BIT					BIT(3)
#define AUTO_RECHG_BIT					BIT(2)
#define EN_ANALOG_DROP_IN_VBATT_BIT			BIT(1)
#define CHARGER_INHIBIT_BIT				BIT(0)

#define PRE_CHARGE_CURRENT_CFG				0x60
#define PRE_CHARGE_CURRENT_SETTING_MASK			GENMASK(5, 0)

#define FAST_CHARGE_CURRENT_CFG				0x61
#define FAST_CHARGE_CURRENT_SETTING_MASK		GENMASK(7, 0)

#define Z01R_JEITA_EN_CFG 0x90
#define Z01R_JEITA_HARDLIMIT_BIT BIT(4)
/*
 * Time after boot for the fuel gauge to register before its absence is
 * reported as an error. Charging stays disabled meanwhile.
 */
#define Z01R_JEITA_STARTUP_GRACE_SEC 30

#define FLOAT_VOLTAGE_CFG				0x70
#define FVC_RECHARGE_THRESHOLD_CFG			0x81
#define FLOAT_VOLTAGE_SETTING_MASK			GENMASK(7, 0)

#define SMB2_FG_UPDATE_CFG_2_SEL			0x7D
#define SOC_LT_OTG_THRESH_SEL_BIT			BIT(3)
#define SMB2_SOC_LT_CHG_RECHARGE_THRESH_SEL_BIT		BIT(2)
#define SMB2_VBT_LT_CHG_RECHARGE_THRESH_SEL_BIT		BIT(1)
#define IBT_LT_CHG_TERM_THRESH_SEL_BIT			BIT(0)

#define JEITA_EN_CFG					0x90
#define JEITA_EN_HARDLIMIT_BIT				BIT(4)
#define JEITA_EN_HOT_SL_FCV_BIT				BIT(3)
#define JEITA_EN_COLD_SL_FCV_BIT			BIT(2)
#define JEITA_EN_HOT_SL_CCC_BIT				BIT(1)
#define JEITA_EN_COLD_SL_CCC_BIT			BIT(0)

#define INT_RT_STS					0x310
#define TYPE_C_CHANGE_RT_STS_BIT			BIT(7)
#define USBIN_ICL_CHANGE_RT_STS_BIT			BIT(6)
#define USBIN_SOURCE_CHANGE_RT_STS_BIT			BIT(5)
#define USBIN_PLUGIN_RT_STS_BIT				BIT(4)
#define USBIN_OV_RT_STS_BIT				BIT(3)
#define USBIN_UV_RT_STS_BIT				BIT(2)
#define USBIN_LT_3P6V_RT_STS_BIT			BIT(1)
#define USBIN_COLLAPSE_RT_STS_BIT			BIT(0)

#define APSD_STATUS					0x307
#define APSD_STATUS_7_BIT				BIT(7)
#define HVDCP_CHECK_TIMEOUT_BIT				BIT(6)
#define SLOW_PLUGIN_TIMEOUT_BIT				BIT(5)
#define ENUMERATION_DONE_BIT				BIT(4)
#define VADP_CHANGE_DONE_AFTER_AUTH_BIT			BIT(3)
#define QC_AUTH_DONE_STATUS_BIT				BIT(2)
#define QC_CHARGER_BIT					BIT(1)
#define APSD_DTC_STATUS_DONE_BIT			BIT(0)

#define APSD_RESULT_STATUS				0x308
#define ICL_OVERRIDE_LATCH_BIT				BIT(7)
#define APSD_RESULT_STATUS_MASK				GENMASK(6, 0)
#define QC_3P0_BIT					BIT(6)
#define QC_2P0_BIT					BIT(5)
#define FLOAT_CHARGER_BIT				BIT(4)
#define DCP_CHARGER_BIT					BIT(3)
#define CDP_CHARGER_BIT					BIT(2)
#define OCP_CHARGER_BIT					BIT(1)
#define SDP_CHARGER_BIT					BIT(0)

#define USBIN_CMD_IL					0x340
#define USBIN_SUSPEND_BIT				BIT(0)

#define TYPE_C_STATUS_1					0x30B
#define UFP_TYPEC_MASK					GENMASK(7, 5)
#define UFP_TYPEC_RDSTD_BIT				BIT(7)
#define UFP_TYPEC_RD1P5_BIT				BIT(6)
#define UFP_TYPEC_RD3P0_BIT				BIT(5)
#define UFP_TYPEC_FMB_255K_BIT				BIT(4)
#define UFP_TYPEC_FMB_301K_BIT				BIT(3)
#define UFP_TYPEC_FMB_523K_BIT				BIT(2)
#define UFP_TYPEC_FMB_619K_BIT				BIT(1)
#define UFP_TYPEC_OPEN_OPEN_BIT				BIT(0)

#define TYPE_C_STATUS_2					0x30C
#define DFP_RA_OPEN_BIT					BIT(7)
#define TIMER_STAGE_BIT					BIT(6)
#define EXIT_UFP_MODE_BIT				BIT(5)
#define EXIT_DFP_MODE_BIT				BIT(4)
#define DFP_TYPEC_MASK					GENMASK(3, 0)
#define DFP_RD_OPEN_BIT					BIT(3)
#define DFP_RD_RA_VCONN_BIT				BIT(2)
#define DFP_RD_RD_BIT					BIT(1)
#define DFP_RA_RA_BIT					BIT(0)

#define TYPE_C_STATUS_3					0x30D
#define ENABLE_BANDGAP_BIT				BIT(7)
#define U_USB_GND_NOVBUS_BIT				BIT(6)
#define U_USB_FLOAT_NOVBUS_BIT				BIT(5)
#define U_USB_GND_BIT					BIT(4)
#define U_USB_FMB1_BIT					BIT(3)
#define U_USB_FLOAT1_BIT				BIT(2)
#define U_USB_FMB2_BIT					BIT(1)
#define U_USB_FLOAT2_BIT				BIT(0)

#define TYPE_C_STATUS_4					0x30E
#define UFP_DFP_MODE_STATUS_BIT				BIT(7)
#define TYPEC_VBUS_STATUS_BIT				BIT(6)
#define TYPEC_VBUS_ERROR_STATUS_BIT			BIT(5)
#define TYPEC_DEBOUNCE_DONE_STATUS_BIT			BIT(4)
#define TYPEC_UFP_AUDIO_ADAPT_STATUS_BIT		BIT(3)
#define TYPEC_VCONN_OVERCURR_STATUS_BIT			BIT(2)
#define CC_ORIENTATION_BIT				BIT(1)
#define CC_ATTACHED_BIT					BIT(0)

#define TYPE_C_STATUS_5					0x30F
#define TRY_SOURCE_FAILED_BIT				BIT(6)
#define TRY_SINK_FAILED_BIT				BIT(5)
#define TIMER_STAGE_2_BIT				BIT(4)
#define TYPEC_LEGACY_CABLE_STATUS_BIT			BIT(3)
#define TYPEC_NONCOMP_LEGACY_CABLE_STATUS_BIT		BIT(2)
#define TYPEC_TRYSOURCE_DETECT_STATUS_BIT		BIT(1)
#define TYPEC_TRYSINK_DETECT_STATUS_BIT			BIT(0)

#define CMD_APSD					0x341
#define APSD_RERUN_BIT					BIT(0)

#define CMD_ICL_OVERRIDE				0x342
#define ICL_OVERRIDE_BIT				BIT(0)

#define USBIN_TYPE_C_CFG				0x358
#define APSD_START_ON_CC_BIT				BIT(7)
#define WAIT_FOR_APSD_BIT				BIT(6)
#define FACTORY_MODE_DETECTION_EN_BIT			BIT(5)
#define FACTORY_MODE_ICL_3A_4A_BIT			BIT(4)
#define FACTORY_MODE_DIS_CHGING_CFG_BIT			BIT(3)
#define SUSPEND_NON_COMPLIANT_CFG_BIT			BIT(2)
#define VCONN_OC_CFG_BIT				BIT(1)
#define TYPE_C_OR_U_USB_BIT				BIT(0)

#define TYPE_C_CFG_2					0x359
#define TYPE_C_DFP_CURRSRC_MODE_BIT			BIT(7)
#define DFP_CC_1P4V_OR_1P6V_BIT				BIT(6)
#define VCONN_SOFTSTART_CFG_MASK			GENMASK(5, 4)
#define EN_TRY_SOURCE_MODE_BIT				BIT(3)
#define USB_FACTORY_MODE_ENABLE_BIT			BIT(2)
#define TYPE_C_UFP_MODE_BIT				BIT(1)
#define EN_80UA_180UA_CUR_SOURCE_BIT			BIT(0)

#define TYPE_C_CFG_3					0x35A
#define TVBUS_DEBOUNCE_BIT				BIT(7)
#define TYPEC_LEGACY_CABLE_INT_EN_BIT			BIT(6)
#define TYPEC_NONCOMPLIANT_LEGACY_CABLE_INT_EN_B	BIT(5)
#define TYPEC_TRYSOURCE_DETECT_INT_EN_BIT		BIT(4)
#define TYPEC_TRYSINK_DETECT_INT_EN_BIT			BIT(3)
#define EN_TRYSINK_MODE_BIT				BIT(2)
#define EN_LEGACY_CABLE_DETECTION_BIT			BIT(1)
#define ALLOW_PD_DRING_UFP_TCCDB_BIT			BIT(0)

#define USBIN_OPTIONS_1_CFG				0x362
#define CABLE_R_SEL_BIT					BIT(7)
#define HVDCP_AUTH_ALG_EN_CFG_BIT			BIT(6)
#define HVDCP_AUTONOMOUS_MODE_EN_CFG_BIT		BIT(5)
#define INPUT_PRIORITY_BIT				BIT(4)
#define AUTO_SRC_DETECT_BIT				BIT(3)
#define HVDCP_EN_BIT					BIT(2)
#define VADP_INCREMENT_VOLTAGE_LIMIT_BIT		BIT(1)
#define VADP_TAPER_TIMER_EN_BIT				BIT(0)

#define USBIN_OPTIONS_2_CFG				0x363
#define WIPWR_RST_EUD_CFG_BIT				BIT(7)
#define SWITCHER_START_CFG_BIT				BIT(6)
#define DCD_TIMEOUT_SEL_BIT				BIT(5)
#define OCD_CURRENT_SEL_BIT				BIT(4)
#define SLOW_PLUGIN_TIMER_EN_CFG_BIT			BIT(3)
#define FLOAT_OPTIONS_MASK				GENMASK(2, 0)
#define FLOAT_DIS_CHGING_CFG_BIT			BIT(2)
#define SUSPEND_FLOAT_CFG_BIT				BIT(1)
#define FORCE_FLOAT_SDP_CFG_BIT				BIT(0)

#define TAPER_TIMER_SEL_CFG				0x364
#define TYPEC_SPARE_CFG_BIT				BIT(7)
#define TYPEC_DRP_DFP_TIME_CFG_BIT			BIT(5)
#define TAPER_TIMER_SEL_MASK				GENMASK(1, 0)

#define USBIN_LOAD_CFG					0x365
#define USBIN_OV_CH_LOAD_OPTION_BIT			BIT(7)
#define ICL_OVERRIDE_AFTER_APSD_BIT			BIT(4)

#define USBIN_ICL_OPTIONS				0x366
#define CFG_USB3P0_SEL_BIT				BIT(2)
#define USB51_MODE_BIT					BIT(1)
#define USBIN_MODE_CHG_BIT				BIT(0)

#define TYPE_C_INTRPT_ENB_SOFTWARE_CTRL			0x368
#define EXIT_SNK_BASED_ON_CC_BIT			BIT(7)
#define VCONN_EN_ORIENTATION_BIT			BIT(6)
#define TYPEC_VCONN_OVERCURR_INT_EN_BIT			BIT(5)
#define SMB2_VCONN_EN_SRC_BIT				BIT(4)
#define VCONN_EN_VALUE_BIT				BIT(3)
#define TYPEC_POWER_ROLE_CMD_MASK			GENMASK(2, 0)
#define UFP_EN_CMD_BIT					BIT(2)
#define DFP_EN_CMD_BIT					BIT(1)
#define TYPEC_DISABLE_CMD_BIT				BIT(0)

#define USBIN_ADAPTER_ALLOW_CFG				0x360
#define USBIN_ADAPTER_ALLOW_MASK			GENMASK(3, 0)
#define USBIN_ADAPTER_ALLOW_5V_TO_9V			8

/* MISC_BASE + 0xA0 on PMI8998: buck switching frequency, logged at probe. */
#define CFG_BUCKBOOST_FREQ_SELECT_BUCK			0x6A0

#define USBIN_CURRENT_LIMIT_CFG				0x370
#define USBIN_CURRENT_LIMIT_MASK			GENMASK(7, 0)

#define USBIN_AICL_OPTIONS_CFG				0x380
#define SUSPEND_ON_COLLAPSE_USBIN_BIT			BIT(7)
#define USBIN_AICL_HDC_EN_BIT				BIT(6)
#define USBIN_AICL_START_AT_MAX_BIT			BIT(5)
#define USBIN_AICL_PERIODIC_RERUN_EN_BIT		BIT(4)
#define USBIN_AICL_ADC_EN_BIT				BIT(3)
#define USBIN_AICL_EN_BIT				BIT(2)
#define USBIN_HV_COLLAPSE_RESPONSE_BIT			BIT(1)
#define USBIN_LV_COLLAPSE_RESPONSE_BIT			BIT(0)

#define USBIN_5V_AICL_THRESHOLD_CFG			0x381
#define USBIN_5V_AICL_THRESHOLD_CFG_MASK		GENMASK(2, 0)

#define USBIN_CONT_AICL_THRESHOLD_CFG			0x384
#define USBIN_CONT_AICL_THRESHOLD_CFG_MASK		GENMASK(5, 0)

#define DC_ENG_SSUPPLY_CFG2				0x4C1
#define ENG_SSUPPLY_IVREF_OTG_SS_MASK			GENMASK(2, 0)
#define OTG_SS_SLOW					0x3

#define DCIN_AICL_REF_SEL_CFG				0x481

#define DCIN_INT_RT_STS					0x410
#define DCIN_PLUGIN_RT_STS_BIT				BIT(4)

#define DCIN_CURRENT_LIMIT_CFG				0x470
#define DCIN_CURRENT_LIMIT_MASK				GENMASK(7, 0)

#define DCIN_AICL_OPTIONS_CFG				0x480
#define DCIN_AICL_ADC_EN_BIT				BIT(3)
#define DCIN_CONT_AICL_THRESHOLD_CFG_MASK		GENMASK(5, 0)

#define WI_PWR_OPTIONS					0x495
#define CHG_OK_BIT					BIT(7)
#define WIPWR_UVLO_IRQ_OPT_BIT				BIT(6)
#define BUCK_HOLDOFF_ENABLE_BIT				BIT(5)
#define CHG_OK_HW_SW_SELECT_BIT				BIT(4)
#define WIPWR_RST_ENABLE_BIT				BIT(3)
#define DCIN_WIPWR_IRQ_SELECT_BIT			BIT(2)
#define AICL_SWITCH_ENABLE_BIT				BIT(1)
#define ZIN_ICL_ENABLE_BIT				BIT(0)

#define INPUT_CURRENT_LIMIT_MASK			GENMASK(7, 0)

#define SMB2_ICL_STATUS					0x607
#define SMB5_AICL_ICL_STATUS				0x108

#define POWER_PATH_STATUS(smb)				(SMB_REG_OFFSET(smb) + 0x0B)
#define P_PATH_INPUT_SS_DONE_BIT			BIT(7)
#define P_PATH_USBIN_SUSPEND_STS_BIT			BIT(6)
#define P_PATH_DCIN_SUSPEND_STS_BIT			BIT(5)
#define P_PATH_USE_USBIN_BIT				BIT(4)
#define P_PATH_USE_DCIN_BIT				BIT(3)
#define P_PATH_POWER_PATH_MASK				GENMASK(2, 1)
#define P_PATH_VALID_INPUT_POWER_SOURCE_STS_BIT		BIT(0)

#define BARK_BITE_WDOG_PET				0x643
#define BARK_BITE_WDOG_PET_BIT				BIT(0)

#define WD_CFG						0x651
#define WATCHDOG_TRIGGER_AFP_EN_BIT			BIT(7)
#define BARK_WDOG_INT_EN_BIT				BIT(6)
#define BITE_WDOG_INT_EN_BIT				BIT(5)
#define SFT_AFTER_WDOG_IRQ_MASK				GENMASK(4, 3)
#define WDOG_IRQ_SFT_BIT				BIT(2)
#define WDOG_TIMER_EN_ON_PLUGIN_BIT			BIT(1)
#define WDOG_TIMER_EN_BIT				BIT(0)

#define SNARL_BARK_BITE_WD_CFG				0x653
#define BITE_WDOG_DISABLE_CHARGING_CFG_BIT		BIT(7)
#define SNARL_WDOG_TIMEOUT_MASK				GENMASK(6, 4)
#define BARK_WDOG_TIMEOUT_MASK				GENMASK(3, 2)
#define BITE_WDOG_TIMEOUT_MASK				GENMASK(1, 0)

#define AICL_RERUN_TIME_CFG				0x661
#define AICL_RERUN_TIME_MASK				GENMASK(1, 0)
#define AICL_RERUN_TIME_3_SECS				0
#define AICL_RERUN_TIME_12_SECS				1

#define STAT_CFG					0x690
#define STAT_SW_OVERRIDE_VALUE_BIT			BIT(7)
#define STAT_SW_OVERRIDE_CFG_BIT			BIT(6)
#define STAT_PARALLEL_OFF_DG_CFG_MASK			GENMASK(5, 4)
#define STAT_POLARITY_CFG_BIT				BIT(3)
#define STAT_PARALLEL_CFG_BIT				BIT(2)
#define STAT_FUNCTION_CFG_BIT				BIT(1)
#define STAT_IRQ_PULSING_EN_BIT				BIT(0)

#define SDP_CURRENT_UA					500000
#define SMB_APSD_RERUNS_MAX				2
/* How often to look, once per second, for a result that comes after that */
#define SMB_APSD_LATE_CHECKS_MAX			10
#define CDP_CURRENT_UA					1500000
#define DCP_CURRENT_UA					1500000
#define CURRENT_MAX_UA					DCP_CURRENT_UA
/* A Type-C cable is rated for at least 3 A. */
#define TYPEC_CURRENT_MAX_UA				3000000
#define TCPM_PSY_PREFIX					"tcpm-source-psy-"

/* PMI8998 registers represent current in increments of 1/40th of an amp. */
#define SMB2_CURRENT_STEP_UA				25000
/* clang-format on */

enum smb2_charger_status {
	SMB2_TRICKLE_CHARGE = 0,
	SMB2_PRE_CHARGE,
	SMB2_FAST_CHARGE,
	SMB2_FULLON_CHARGE,
	SMB2_TAPER_CHARGE,
	SMB2_TERMINATE_CHARGE,
	SMB2_INHIBIT_CHARGE,
	SMB2_DISABLE_CHARGE,
};

enum smb5_charger_status {
	SMB5_INHIBIT_CHARGE = 0,
	SMB5_TRICKLE_CHARGE,
	SMB5_PRE_CHARGE,
	SMB5_FULLON_CHARGE,
	SMB5_TAPER_CHARGE,
	SMB5_TERMINATE_CHARGE,
	SMB5_PAUSE_CHARGE,
	SMB5_DISABLE_CHARGE,
};

struct smb_init_register {
	u16 addr;
	u8 mask;
	u8 val;
};

struct smb_match_data;

/**
 * struct smb_chip - smb chip structure
 * @dev:		Device reference for power_supply
 * @name:		The platform device name
 * @base:		Base address for smb registers
 * @regmap:		Register map
 * @match_data:		Per-PMIC hardware parameters
 * @gen:		Charger hardware generation
 * @icl_max_ua:		Maximum programmable USB input current
 * @icl_step_ua:	USB input current register step
 * @icl_status:		Effective input current status register offset
 * @usbin_current_scale: USB input current-sense scale
 * @initial_usb_suspend:	USB input suspend state before SMB5 setup
 * @initial_charge_enable: Charging enable state before hardware setup
 * @status_change_work: Worker to handle plug/unplug events
 * @cable_irq:		USB plugin IRQ
 * @wakeup_enabled:	If the cable IRQ will cause a wakeup
 * @usb_in_i_chan:	USB_IN current measurement channel
 * @usb_in_v_chan:	USB_IN voltage measurement channel
 * @jeita_max_fv_uv: Battery float-voltage ceiling copied during power-supply init
 * @fv_level: Index into z01r_fv_levels, the float voltage for the battery age
 * @jeita_max_fcc_ua: Battery charge-current ceiling copied during power-supply init
 * @input_lock: Serializes charger input suspend votes
 * @user_input_suspend: Userspace input suspend vote
 * @thermal_input_suspend: Connector thermal input suspend vote
 * @pm_input_suspend: System PM input suspend vote
 * @pm_sleeping: Worker suspension during system PM
 * @jeita_work: ASUS soft-JEITA worker
 * @jeita_state: Last applied JEITA band
 * @jeita_fcc: Last applied charge-current limit
 * @jeita_fv: Last applied float-voltage limit
 * @jeita_enabled: Last applied charging enable state
 * @chg_psy:		Charger power supply instance
 */
struct smb_chip {
	struct device *dev;
	const char *name;
	unsigned int base;
	struct regmap *regmap;
	const struct smb_match_data *match_data;
	int jeita_max_fv_uv;
	int fv_level;
	int jeita_max_fcc_ua;
	enum smb_generation gen;
	unsigned int icl_max_ua;
	unsigned int icl_step_ua;
	u16 icl_status;
	unsigned int usbin_current_scale;
	u8 initial_usb_suspend;
	u8 initial_charge_enable;

	struct delayed_work status_change_work;
	struct notifier_block psy_nb;
	unsigned int icl_set_ua;
	unsigned int apsd_reruns;
	unsigned int apsd_late_checks;
	/* The plug interrupt fired, the three fields above are outdated */
	bool replugged;
	int cable_irq;
	bool wakeup_enabled;

	struct iio_channel *usb_in_i_chan;
	struct iio_channel *usb_in_v_chan;

	struct power_supply *chg_psy;
	struct mutex input_lock;
	bool user_input_suspend;
	bool thermal_input_suspend;
	bool pm_input_suspend;
	bool pm_sleeping;
	struct delayed_work jeita_work;
	int jeita_state;
	int jeita_fcc, jeita_fv;
	bool jeita_enabled;
	bool jeita_active;
	int charge_limit;
	bool charge_inhibit;
	/* What the last event told the battery driver and userspace. */
	int event_status, event_health;
};

/*
 * Battery charge-current steps for thermal mitigation, from the stock ASUS
 * qcom,thermal-mitigation table (3000/1500/1000/500 mA). As in the vendor
 * smb-lib, level 0 leaves the JEITA current alone and the other levels cap
 * the battery charge current. USB input keeps powering the phone.
 */
static const int smb_charge_limit_ua[] = { 0, 1500000, 1000000, 500000 };

/*
 * ASUS lowers the float voltage as the battery ages: level 1 after 12 months
 * of use, level 2 after 18 months. The recharge threshold has to follow, or a
 * full battery could already sit below it and charge without end. The recharge
 * values are the register selectors ASUS uses (4.147, 4.094 and 4.049 V).
 */
static const struct {
	int fv_uv;
	u8 recharge_sel;
} z01r_fv_levels[] = {
	{ 4357500, 0x58 },
	{ 4300000, 0x51 },
	{ 4250000, 0x4b },
};

/*
 * Only userspace can read the usage record. Start with the voltage for an aged
 * battery, so that a missing or failed service does not overcharge it.
 */
#define Z01R_FV_LEVEL_DEFAULT 1

struct smb_match_data {
	const char *name;
	enum smb_generation gen;
	size_t init_seq_len;
	unsigned int fv_min_uv;
	unsigned int fv_max_uv;
	unsigned int fv_step_uv;
	unsigned int fcc_max_ua;
	unsigned int fcc_step_ua;
	unsigned int icl_max_ua;
	unsigned int icl_step_ua;
	u16 icl_status;
	unsigned int usbin_current_scale;
	const struct smb_init_register *init_seq;
};

static enum power_supply_property smb_properties[] = {
	POWER_SUPPLY_PROP_MANUFACTURER,
	POWER_SUPPLY_PROP_MODEL_NAME,
	POWER_SUPPLY_PROP_CURRENT_MAX,
	POWER_SUPPLY_PROP_CURRENT_NOW,
	POWER_SUPPLY_PROP_VOLTAGE_NOW,
	POWER_SUPPLY_PROP_STATUS,
	POWER_SUPPLY_PROP_HEALTH,
	POWER_SUPPLY_PROP_ONLINE,
	POWER_SUPPLY_PROP_USB_TYPE,
	POWER_SUPPLY_PROP_CHARGE_CONTROL_LIMIT,
	POWER_SUPPLY_PROP_CHARGE_CONTROL_LIMIT_MAX,
	POWER_SUPPLY_PROP_CHARGE_BEHAVIOUR,
	POWER_SUPPLY_PROP_CONSTANT_CHARGE_VOLTAGE,
	POWER_SUPPLY_PROP_CONSTANT_CHARGE_VOLTAGE_MAX,
};

static int smb_get_power_path_status(struct smb_chip *chip, unsigned int *stat)
{
	int rc;

	rc = regmap_read(chip->regmap, chip->base + POWER_PATH_STATUS(chip), stat);
	if (rc < 0)
		dev_err(chip->dev, "Couldn't read power path status: %d\n", rc);

	return rc;
}

static int smb_get_prop_usb_online(struct smb_chip *chip, int *val)
{
	unsigned int stat;
	int rc;

	rc = smb_get_power_path_status(chip, &stat);
	if (rc < 0)
		return rc;

	*val = (stat & P_PATH_USE_USBIN_BIT) &&
	       (stat & P_PATH_VALID_INPUT_POWER_SOURCE_STS_BIT);
	return 0;
}

/* Any valid input, USBIN or DCIN */
static int smb_get_prop_input_present(struct smb_chip *chip, int *val)
{
	unsigned int stat;
	int rc;

	rc = smb_get_power_path_status(chip, &stat);
	if (rc < 0)
		return rc;

	*val = !!(stat & P_PATH_VALID_INPUT_POWER_SOURCE_STS_BIT);
	return 0;
}

/*
 * Qualcomm "automatic power source detection" aka APSD
 * tells us what type of charger we're connected to.
 */
static int smb_apsd_get_charger_type(struct smb_chip *chip, int *val)
{
	unsigned int apsd_stat, stat;
	int usb_online = 0;
	int rc;

	rc = smb_get_prop_usb_online(chip, &usb_online);
	if (!usb_online) {
		*val = POWER_SUPPLY_USB_TYPE_UNKNOWN;
		return rc;
	}

	rc = regmap_read(chip->regmap, chip->base + APSD_STATUS, &apsd_stat);
	if (rc < 0) {
		dev_err(chip->dev, "Failed to read apsd status, rc = %d", rc);
		return rc;
	}
	if (!(apsd_stat & APSD_DTC_STATUS_DONE_BIT)) {
		dev_dbg(chip->dev, "Apsd not ready");
		return -EAGAIN;
	}

	rc = regmap_read(chip->regmap, chip->base + APSD_RESULT_STATUS, &stat);
	if (rc < 0) {
		dev_err(chip->dev, "Failed to read apsd result, rc = %d", rc);
		return rc;
	}

	stat &= APSD_RESULT_STATUS_MASK;

	if (stat & CDP_CHARGER_BIT)
		*val = POWER_SUPPLY_USB_TYPE_CDP;
	else if (stat & (DCP_CHARGER_BIT | OCP_CHARGER_BIT | FLOAT_CHARGER_BIT))
		*val = POWER_SUPPLY_USB_TYPE_DCP;
	else /* SDP_CHARGER_BIT (or others) */
		*val = POWER_SUPPLY_USB_TYPE_SDP;

	return 0;
}

/* Return 1 when in overvoltage state, else 0 or -errno */
static int smbx_ov_status(struct smb_chip *chip)
{
	u8 mask;
	int rc;
	u32 val;

	switch (chip->gen) {
	case SMB2:
		mask = SMB2_CHARGER_ERROR_STATUS_BAT_OV_BIT;
		break;
	case SMB5:
		mask = SMB5_CHARGER_ERROR_STATUS_BAT_OV_BIT;
		break;
	default:
		return -EINVAL;
	}

	rc = regmap_read(chip->regmap,
			 chip->base + BATTERY_CHARGER_STATUS_2, &val);
	if (rc)
		return rc;

	return !!(val & mask);
}

static int smb_map_charge_status(struct smb_chip *chip, u32 stat, int *val)
{
	switch (chip->gen) {
	case SMB2:
		switch (stat) {
		case SMB2_TRICKLE_CHARGE:
		case SMB2_PRE_CHARGE:
		case SMB2_FAST_CHARGE:
		case SMB2_FULLON_CHARGE:
		case SMB2_TAPER_CHARGE:
			*val = POWER_SUPPLY_STATUS_CHARGING;
			return 0;
		case SMB2_TERMINATE_CHARGE:
		case SMB2_INHIBIT_CHARGE:
			*val = POWER_SUPPLY_STATUS_FULL;
			return 0;
		case SMB2_DISABLE_CHARGE:
			*val = POWER_SUPPLY_STATUS_NOT_CHARGING;
			return 0;
		}
		break;
	case SMB5:
		switch (stat) {
		case SMB5_TRICKLE_CHARGE:
		case SMB5_PRE_CHARGE:
		case SMB5_FULLON_CHARGE:
		case SMB5_TAPER_CHARGE:
			*val = POWER_SUPPLY_STATUS_CHARGING;
			return 0;
		case SMB5_TERMINATE_CHARGE:
		case SMB5_INHIBIT_CHARGE:
			*val = POWER_SUPPLY_STATUS_FULL;
			return 0;
		case SMB5_PAUSE_CHARGE:
		case SMB5_DISABLE_CHARGE:
			*val = POWER_SUPPLY_STATUS_NOT_CHARGING;
			return 0;
		}
		break;
	}

	*val = POWER_SUPPLY_STATUS_UNKNOWN;
	return 0;
}

static int smb_get_prop_status(struct smb_chip *chip, int *val)
{
	u32 stat;
	int input_present = 0;
	int rc;

	rc = smb_get_prop_input_present(chip, &input_present);
	if (!input_present) {
		*val = POWER_SUPPLY_STATUS_DISCHARGING;
		return rc;
	}

	rc = regmap_read(chip->regmap,
			 chip->base + BATTERY_CHARGER_STATUS_1, &stat);
	if (rc < 0) {
		dev_err(chip->dev, "Failed to read charging status ret=%d\n",
			rc);
		return rc;
	}

	rc = smbx_ov_status(chip);
	if (rc < 0)
		return rc;

	/* In overvoltage state */
	if (rc == 1) {
		*val = POWER_SUPPLY_STATUS_NOT_CHARGING;
		return 0;
	}

	stat &= BATTERY_CHARGER_STATUS_MASK;

	return smb_map_charge_status(chip, stat, val);
}

static inline int smb_get_current_limit(struct smb_chip *chip,
					 unsigned int *val)
{
	int rc = regmap_read(chip->regmap, chip->base + chip->icl_status, val);

	if (rc >= 0)
		*val *= chip->icl_step_ua;
	return rc;
}

static int smb_set_current_limit(struct smb_chip *chip, unsigned int val)
{
	unsigned char val_raw;
	int rc;

	if (val > chip->icl_max_ua) {
		dev_err(chip->dev,
			"Can't set current limit higher than %uuA",
			chip->icl_max_ua);
		return -EINVAL;
	}
	val_raw = val / chip->icl_step_ua;

	rc = regmap_write(chip->regmap, chip->base + USBIN_CURRENT_LIMIT_CFG,
			  val_raw);
	if (rc || chip->gen != SMB2)
		return rc;

	/*
	 * Outside high-current mode PMI8998 ignores USBIN_CURRENT_LIMIT_CFG and
	 * applies the USB 2.0 100/500 mA limit, so nothing above 500 mA ever
	 * took effect. Downstream switches to high-current mode and keeps the
	 * ICL override after APSD whenever software owns the limit.
	 */
	rc = regmap_update_bits(chip->regmap, chip->base + USBIN_LOAD_CFG,
				ICL_OVERRIDE_AFTER_APSD_BIT,
				ICL_OVERRIDE_AFTER_APSD_BIT);
	if (rc)
		return rc;
	return regmap_update_bits(chip->regmap, chip->base + USBIN_ICL_OPTIONS,
				  USBIN_MODE_CHG_BIT, USBIN_MODE_CHG_BIT);
}

struct smb_typec_limit {
	int current_ua;
	int voltage_uv;
	bool pd;
};

static bool smb_usb_type_is_pd(int type)
{
	return type == POWER_SUPPLY_USB_TYPE_PD ||
	       type == POWER_SUPPLY_USB_TYPE_PD_DRP ||
	       type == POWER_SUPPLY_USB_TYPE_PD_PPS ||
	       type == POWER_SUPPLY_USB_TYPE_PD_SPR_AVS ||
	       type == POWER_SUPPLY_USB_TYPE_PD_PPS_SPR_AVS;
}

/*
 * The Type-C port manager publishes what the source allows: the PD
 * contract voltage and current, or 1.5 A / 3 A from the Rp advertisement.
 * The port manager marks the partner as PD before it sends the Request,
 * so pd is already set while VBUS is still at 5 V.
 */
static int smb_get_typec_limit(struct power_supply *psy, void *data)
{
	struct smb_typec_limit *limit = data;
	union power_supply_propval val;

	if (!psy->desc->name || !str_has_prefix(psy->desc->name, TCPM_PSY_PREFIX))
		return 0;
	if (power_supply_get_property(psy, POWER_SUPPLY_PROP_ONLINE, &val) ||
	    !val.intval)
		return 0;
	if (!power_supply_get_property(psy, POWER_SUPPLY_PROP_USB_TYPE, &val))
		limit->pd = smb_usb_type_is_pd(val.intval);
	if (power_supply_get_property(psy, POWER_SUPPLY_PROP_VOLTAGE_NOW, &val))
		return 1;
	limit->voltage_uv = val.intval;
	/* An Rp current only applies at 5 V; a PD contract holds at its own voltage. */
	if (!limit->pd && val.intval > 5500000)
		return 1;
	if (power_supply_get_property(psy, POWER_SUPPLY_PROP_CURRENT_MAX, &val) ||
	    val.intval <= 0)
		return 1;
	limit->current_ua = val.intval;
	return 1;
}

static int smb_psy_notifier(struct notifier_block *nb, unsigned long event,
			    void *data)
{
	struct smb_chip *chip = container_of(nb, struct smb_chip, psy_nb);
	struct power_supply *psy = data;

	if (event != PSY_EVENT_PROP_CHANGED || psy == chip->chg_psy ||
	    !psy->desc->name || !str_has_prefix(psy->desc->name, TCPM_PSY_PREFIX))
		return NOTIFY_DONE;

	mod_delayed_work(system_percpu_wq, &chip->status_change_work,
			 msecs_to_jiffies(100));
	return NOTIFY_OK;
}

static void smb_unreg_psy_notifier(void *data)
{
	struct smb_chip *chip = data;

	power_supply_unreg_notifier(&chip->psy_nb);
}

static void smb_status_change_work(struct work_struct *work)
{
	struct smb_typec_limit typec = {};
	unsigned int apsd_ua;
	unsigned int charger_type, current_ua;
	int usb_online = 0;
	int count, rc;
	bool late_check = false;
	struct smb_chip *chip;

	chip = container_of(work, struct smb_chip, status_change_work.work);
	if (READ_ONCE(chip->pm_sleeping))
		return;

	/*
	 * Reset the per-attach state, so the next attach gets its own
	 * detection reruns and logs its input limit again. A replug can be
	 * over before this runs, so VBUS alone does not tell.
	 */
	smb_get_prop_usb_online(chip, &usb_online);
	if (xchg(&chip->replugged, false) || !usb_online) {
		chip->apsd_reruns = 0;
		chip->apsd_late_checks = 0;
		chip->icl_set_ua = 0;
	}
	if (!usb_online)
		return;

	for (count = 0; count < 3; count++) {
		dev_dbg(chip->dev, "get charger type retry %d\n", count);
		rc = smb_apsd_get_charger_type(chip, &charger_type);
		if (rc != -EAGAIN)
			break;
		msleep(100);
	}

	if (rc < 0 && rc != -EAGAIN) {
		dev_err(chip->dev, "get charger type failed: %d\n", rc);
		return;
	}

	/*
	 * BC1.2 detection can stay unfinished when a USB host is plugged in
	 * while the gadget is up, and every rerun restarts it. Rerun it a
	 * limited number of times, and not at all under a PD contract, which
	 * sets the input limit by itself. Then go on as SDP, so the Type-C or
	 * PD current still applies.
	 */
	if (rc < 0) {
		power_supply_for_each_psy(&typec, smb_get_typec_limit);
		if (!typec.pd && chip->apsd_reruns < SMB_APSD_RERUNS_MAX) {
			chip->apsd_reruns++;
			regmap_update_bits(chip->regmap, chip->base + CMD_APSD,
					   APSD_RERUN_BIT, APSD_RERUN_BIT);
			schedule_delayed_work(&chip->status_change_work,
					      msecs_to_jiffies(1000));
			dev_dbg(chip->dev, "get charger type failed, rerun apsd\n");
			return;
		}
		if (chip->apsd_reruns <= SMB_APSD_RERUNS_MAX)
			dev_info(chip->dev, "charger detection unfinished%s, treating as SDP\n",
				 typec.pd ? " under PD" : "");
		chip->apsd_reruns = SMB_APSD_RERUNS_MAX + 1;
		charger_type = POWER_SUPPLY_USB_TYPE_SDP;

		/*
		 * The detection goes on and there is no interrupt for its end.
		 * Look again without restarting it, or a CDP or DCP that is
		 * found late stays at the SDP limit until the next attach.
		 */
		if (!typec.pd && chip->apsd_late_checks < SMB_APSD_LATE_CHECKS_MAX) {
			late_check = chip->apsd_late_checks++ > 0;
			schedule_delayed_work(&chip->status_change_work,
					      msecs_to_jiffies(1000));
		}
	}

	switch (charger_type) {
	case POWER_SUPPLY_USB_TYPE_CDP:
		current_ua = CDP_CURRENT_UA;
		break;
	case POWER_SUPPLY_USB_TYPE_DCP:
		current_ua = DCP_CURRENT_UA;
		break;
	case POWER_SUPPLY_USB_TYPE_SDP:
	default:
		current_ua = SDP_CURRENT_UA;
		break;
	}

	/*
	 * A PD contract is what the source agreed to supply, higher or lower
	 * than BC1.2 suggests. Without PD, a Type-C Rp of 1.5 A or 3 A only
	 * ever raises the BC1.2 limit.
	 */
	apsd_ua = current_ua;
	power_supply_for_each_psy(&typec, smb_get_typec_limit);
	if (typec.pd && typec.current_ua > 0)
		current_ua = typec.current_ua;
	else
		current_ua = max_t(unsigned int, current_ua, typec.current_ua);
	current_ua = min_t(unsigned int, current_ua,
			   min(chip->icl_max_ua, TYPEC_CURRENT_MAX_UA));
	current_ua = rounddown(current_ua, chip->icl_step_ua);

	if (chip->icl_set_ua != current_ua)
		dev_info(chip->dev,
			 "input current limit %u mA (BC1.2 %u mA, Type-C %d mA%s at %d mV)\n",
			 current_ua / 1000, apsd_ua / 1000,
			 typec.current_ua / 1000, typec.pd ? " PD" : "",
			 typec.voltage_uv / 1000);
	/* Still unfinished and nothing new: do not send an event every time. */
	if (late_check && chip->icl_set_ua == current_ua)
		return;
	if (!smb_set_current_limit(chip, current_ua))
		chip->icl_set_ua = current_ua;
	power_supply_changed(chip->chg_psy);
}

/* ASUS 100.10.107.110 six-band policy, temperatures in deci-Celsius.
 * Keep hardware hard JEITA enabled. This board-only worker never changes
 * USBIN suspend: connector/moisture votes remain independently authoritative.
 */
static void z01r_stop_charging(void *data)
{
	struct smb_chip *chip = data;

	regmap_update_bits(chip->regmap, chip->base + CHARGING_ENABLE_CMD,
			   CHARGING_ENABLE_CMD_BIT, 0);
}

static void smb_disable_work(void *data)
{
	/* Unlike cancel, this also refuses later requeues from sysfs writes. */
	disable_delayed_work_sync(data);
}

static int smb_get_prop_health(struct smb_chip *chip, int *val);

/*
 * The charger raises no interrupt when charging finishes or restarts, and the
 * battery driver takes its status from these events. So look for a change on
 * every pass, but only send an event when there is one.
 */
static void z01r_notify_charge_change(struct smb_chip *chip)
{
	int status, health;

	if (smb_get_prop_status(chip, &status))
		status = POWER_SUPPLY_STATUS_UNKNOWN;
	if (smb_get_prop_health(chip, &health))
		health = POWER_SUPPLY_HEALTH_UNKNOWN;
	if (status == chip->event_status && health == chip->event_health)
		return;

	chip->event_status = status;
	chip->event_health = health;
	power_supply_changed(chip->chg_psy);
}

static void z01r_jeita_work(struct work_struct *work)
{
	struct smb_chip *chip = container_of(work, struct smb_chip, jeita_work.work);
	struct power_supply *batt;
	union power_supply_propval temp, volt;
	int state = 0, old = chip->jeita_state, rc, fcc, fv, limit, level;
	/*
	 * Band edges in 0.1 degC. state = number of edges reached: 0 is below
	 * 0 degC, 5 is 60 degC or more; charging is allowed only in bands 1-4.
	 * Returning to a band nearer room temperature needs 3 degC of margin
	 * (hysteresis).
	 */
	static const int boundary[] = { 0, 100, 200, 500, 600 };
	bool enable = false;
	bool waiting_for_battery = false;

	if (READ_ONCE(chip->pm_sleeping))
		return;
	batt = power_supply_get_by_name("qcom-battery");
	if (!batt) {
		waiting_for_battery = old < 0 &&
			ktime_get_boottime_seconds() < Z01R_JEITA_STARTUP_GRACE_SEC;
		goto retry;
	}
	rc = power_supply_get_property(batt, POWER_SUPPLY_PROP_TEMP, &temp);
	if (!rc)
		rc = power_supply_get_property(batt, POWER_SUPPLY_PROP_VOLTAGE_NOW, &volt);
	power_supply_put(batt);
	/*
	 * Readings outside -40..100 degC or 2..5 V are not believed: fail
	 * closed.
	 */
	if (rc || temp.intval < -400 || temp.intval > 1000 ||
	    volt.intval < 2000000 || volt.intval > 5000000)
		goto retry;
	while (state < ARRAY_SIZE(boundary) && temp.intval >= boundary[state])
		state++;
	if ((old == 0 && state == 1 && temp.intval <= 30) ||
	    (old == 1 && state == 2 && temp.intval <= 130) ||
	    (old == 2 && state == 3 && temp.intval <= 230) ||
	    (old == 4 && state == 3 && temp.intval >= 470) ||
	    (old == 5 && state == 4 && temp.intval >= 570))
		state = old;
	/* Read once: sysfs can change it at any time. */
	level = READ_ONCE(chip->fv_level);
	fv = min(READ_ONCE(chip->jeita_max_fv_uv), z01r_fv_levels[level].fv_uv);
	fcc = state <= 1 ? 900000 : 1500000;
	/* Retain the validated 1.95 A ceiling; do not import vendor 3 A. */
	if (state == 3 && volt.intval <= 4250000)
		fcc = 1950000;
	enable = state > 0 && state < 5;
	if (state == 4) {
		/* Conservative replacement for vendor FV-register-dependent stop. */
		fv = min(fv, 4057500);
		enable = volt.intval < 4100000;
	}
	fcc = min(fcc, READ_ONCE(chip->jeita_max_fcc_ua));
	/*
	 * Read once: sysfs can change it at any time, and index 0 (no limit)
	 * holds 0 uA, which would stop charging.
	 */
	limit = READ_ONCE(chip->charge_limit);
	if (limit > 0)
		fcc = min(fcc, smb_charge_limit_ua[limit]);
	if (READ_ONCE(chip->charge_inhibit))
		enable = false;
	/*
	 * 3487500 uV is selector 0 of FLOAT_VOLTAGE_CFG and 25000 uA one FCC
	 * step. jeita_max_fv_uv is 0 when the battery node gives no float
	 * voltage, so a missing limit keeps charging disabled.
	 */
	if (fv < 3487500 || fcc < 25000)
		goto retry;
	if (chip->jeita_fcc == fcc && chip->jeita_fv == fv &&
	    chip->jeita_enabled == enable && old == state)
		goto unchanged;
	/* Stop before programming, and only restart after both writes succeed. */
	rc = regmap_update_bits(chip->regmap, chip->base + CHARGING_ENABLE_CMD,
				CHARGING_ENABLE_CMD_BIT, 0);
	if (rc)
		goto retry;
	rc = regmap_write(chip->regmap, chip->base + FAST_CHARGE_CURRENT_CFG,
			  fcc / SMB2_CURRENT_STEP_UA);
	if (!rc)
		rc = regmap_update_bits(chip->regmap, chip->base + FLOAT_VOLTAGE_CFG,
			FLOAT_VOLTAGE_SETTING_MASK, (fv - 3487500) / 7500);
	if (!rc)
		rc = regmap_write(chip->regmap,
				  chip->base + FVC_RECHARGE_THRESHOLD_CFG,
				  z01r_fv_levels[level].recharge_sel);
	if (!rc && enable)
		rc = regmap_update_bits(chip->regmap, chip->base + CHARGING_ENABLE_CMD,
			CHARGING_ENABLE_CMD_BIT, CHARGING_ENABLE_CMD_BIT);
	if (rc)
		goto retry;
	chip->jeita_fcc = fcc;
	chip->jeita_fv = fv;
	chip->jeita_enabled = enable;
	if (old != state) {
		chip->jeita_state = state;
		dev_dbg(chip->dev, "JEITA band=%d temp=%d FCC=%d FV=%d enable=%d\n",
			 state, temp.intval, fcc, fv, enable);
	}
	goto unchanged;
/*
 * Fail closed: disable charging, and forget the applied FCC so that the next
 * good sample programs the hardware again.
 */
retry:
	chip->jeita_fcc = 0;
	chip->jeita_enabled = false;
	rc = regmap_update_bits(chip->regmap, chip->base + CHARGING_ENABLE_CMD,
				CHARGING_ENABLE_CMD_BIT, 0);
	if (rc)
		dev_err_ratelimited(chip->dev, "JEITA could not disable charging: %d\n", rc);
	else if (!waiting_for_battery)
		dev_err_ratelimited(chip->dev, "JEITA unavailable: charging disabled\n");
unchanged:
	z01r_notify_charge_change(chip);
	if (!READ_ONCE(chip->pm_sleeping))
		schedule_delayed_work(&chip->jeita_work, msecs_to_jiffies(5000));
}

static int smb_get_iio_chan(struct smb_chip *chip, struct iio_channel *chan,
			     int *val)
{
	int rc, status;

	rc = smb_get_prop_status(chip, &status);
	if (rc < 0 || status != POWER_SUPPLY_STATUS_CHARGING) {
		*val = 0;
		return 0;
	}

	if (IS_ERR(chan)) {
		dev_err(chip->dev, "Failed to chan, err = %pe", chan);
		return PTR_ERR(chan);
	}

	rc = iio_read_channel_processed(chan, val);
	/*
	 * Most errors here drop the whole uevent, -ENODATA only leaves out this
	 * property. The ADC driver logs why a conversion failed.
	 */
	return rc < 0 ? -ENODATA : rc;
}

static int smb_get_prop_current_now(struct smb_chip *chip, int *val)
{
	s64 current_ua;
	int rc;

	rc = smb_get_iio_chan(chip, chip->usb_in_i_chan, val);
	if (rc < 0)
		return rc;

	current_ua = (s64)*val * chip->usbin_current_scale;
	if (current_ua < INT_MIN || current_ua > INT_MAX)
		return -ERANGE;

	*val = (int)current_ua;
	return 0;
}

static int smb5_get_prop_health(struct smb_chip *chip, int *val)
{
	int rc;
	unsigned int stat;

	rc = smbx_ov_status(chip);
	if (rc < 0) {
		dev_err(chip->dev,
			"Couldn't determine overvoltage status: %d\n", rc);
		return rc;
	}
	if (rc) {
		*val = POWER_SUPPLY_HEALTH_OVERVOLTAGE;
		return 0;
	}

	rc = regmap_read(chip->regmap, chip->base + BATTERY_CHARGER_STATUS_7,
			 &stat);
	if (rc < 0) {
		dev_err(chip->dev, "Couldn't read charger status 7 rc=%d\n", rc);
		return rc;
	}

	if (stat & SMB5_BAT_TEMP_STATUS_TOO_COLD_BIT)
		*val = POWER_SUPPLY_HEALTH_COLD;
	else if (stat & SMB5_BAT_TEMP_STATUS_TOO_HOT_BIT)
		*val = POWER_SUPPLY_HEALTH_OVERHEAT;
	else if (stat & SMB5_BAT_TEMP_STATUS_COLD_SOFT_BIT)
		*val = POWER_SUPPLY_HEALTH_COOL;
	else if (stat & SMB5_BAT_TEMP_STATUS_HOT_SOFT_BIT)
		*val = POWER_SUPPLY_HEALTH_WARM;
	else
		*val = POWER_SUPPLY_HEALTH_GOOD;

	return 0;
}

static int smb2_get_prop_health(struct smb_chip *chip, int *val)
{
	int rc;
	unsigned int stat;

	rc = regmap_read(chip->regmap, chip->base + BATTERY_CHARGER_STATUS_2,
			 &stat);
	if (rc < 0) {
		dev_err(chip->dev, "Couldn't read charger status rc=%d\n", rc);
		return rc;
	}

	if (stat & SMB2_CHARGER_ERROR_STATUS_BAT_OV_BIT)
		*val = POWER_SUPPLY_HEALTH_OVERVOLTAGE;
	else if (stat & SMB2_BAT_TEMP_STATUS_TOO_COLD_BIT)
		*val = POWER_SUPPLY_HEALTH_COLD;
	else if (stat & SMB2_BAT_TEMP_STATUS_TOO_HOT_BIT)
		*val = POWER_SUPPLY_HEALTH_OVERHEAT;
	else if (stat & SMB2_BAT_TEMP_STATUS_COLD_SOFT_LIMIT_BIT)
		*val = POWER_SUPPLY_HEALTH_COOL;
	else if (stat & SMB2_BAT_TEMP_STATUS_HOT_SOFT_LIMIT_BIT)
		*val = POWER_SUPPLY_HEALTH_WARM;
	else
		*val = POWER_SUPPLY_HEALTH_GOOD;

	return 0;
}

static int smb_get_prop_health(struct smb_chip *chip, int *val)
{
	switch (chip->gen) {
	case SMB2:
		return smb2_get_prop_health(chip, val);
	case SMB5:
		return smb5_get_prop_health(chip, val);
	default:
		dev_err(chip->dev, "unsupported SMB chip generation\n");
		return -EINVAL;
	}
}

static int smb_get_property(struct power_supply *psy,
			     enum power_supply_property psp,
			     union power_supply_propval *val)
{
	struct smb_chip *chip = power_supply_get_drvdata(psy);
	int rc;

	switch (psp) {
	case POWER_SUPPLY_PROP_MANUFACTURER:
		val->strval = "Qualcomm";
		return 0;
	case POWER_SUPPLY_PROP_MODEL_NAME:
		val->strval = chip->name;
		return 0;
	case POWER_SUPPLY_PROP_CURRENT_MAX:
		return smb_get_current_limit(chip, &val->intval);
	case POWER_SUPPLY_PROP_CURRENT_NOW:
		return smb_get_prop_current_now(chip, &val->intval);
	case POWER_SUPPLY_PROP_VOLTAGE_NOW:
		return smb_get_iio_chan(chip, chip->usb_in_v_chan,
					 &val->intval);
	case POWER_SUPPLY_PROP_ONLINE:
		return smb_get_prop_usb_online(chip, &val->intval);
	case POWER_SUPPLY_PROP_STATUS:
		return smb_get_prop_status(chip, &val->intval);
	case POWER_SUPPLY_PROP_HEALTH:
		return smb_get_prop_health(chip, &val->intval);
	case POWER_SUPPLY_PROP_USB_TYPE:
		rc = smb_apsd_get_charger_type(chip, &val->intval);
		/*
		 * An error here drops the whole uevent, so report a detection
		 * that is still running as unknown.
		 */
		if (rc == -EAGAIN) {
			val->intval = POWER_SUPPLY_USB_TYPE_UNKNOWN;
			rc = 0;
		}
		return rc;
	case POWER_SUPPLY_PROP_CHARGE_CONTROL_LIMIT:
		val->intval = READ_ONCE(chip->charge_limit);
		return 0;
	case POWER_SUPPLY_PROP_CHARGE_CONTROL_LIMIT_MAX:
		val->intval = ARRAY_SIZE(smb_charge_limit_ua) - 1;
		return 0;
	case POWER_SUPPLY_PROP_CHARGE_BEHAVIOUR:
		val->intval = READ_ONCE(chip->charge_inhibit) ?
			      POWER_SUPPLY_CHARGE_BEHAVIOUR_INHIBIT_CHARGE :
			      POWER_SUPPLY_CHARGE_BEHAVIOUR_AUTO;
		return 0;
	case POWER_SUPPLY_PROP_CONSTANT_CHARGE_VOLTAGE:
		if (!chip->jeita_active)
			return -ENODATA;
		val->intval = z01r_fv_levels[READ_ONCE(chip->fv_level)].fv_uv;
		return 0;
	case POWER_SUPPLY_PROP_CONSTANT_CHARGE_VOLTAGE_MAX:
		if (!chip->jeita_active)
			return -ENODATA;
		val->intval = z01r_fv_levels[0].fv_uv;
		return 0;
	default:
		dev_err(chip->dev, "invalid property: %d\n", psp);
		return -EINVAL;
	}
}

/*
 * USB input has independent votes (user, connector guard, system sleep) and
 * stays suspended while any is set, so one owner cannot undo another. Called
 * with input_lock held.
 */
static int smb_set_input_suspend_locked(struct smb_chip *chip)
{
	bool suspend = chip->user_input_suspend ||
		       chip->thermal_input_suspend ||
		       chip->pm_input_suspend;
	int rc;

	rc = regmap_update_bits(chip->regmap, chip->base + USBIN_CMD_IL,
				USBIN_SUSPEND_BIT, suspend ? USBIN_SUSPEND_BIT : 0);
	/*
	 * USBIN reads offline while suspended, so a source plugged in or
	 * changed meanwhile never got its input limit. Set it on resume.
	 */
	if (!rc && !suspend)
		mod_delayed_work(system_percpu_wq, &chip->status_change_work,
				 msecs_to_jiffies(100));
	return rc;
}

/*
 * Connector thermal protection uses a separate vote so a generic
 * POWER_SUPPLY_PROP_STATUS writer cannot clear it by accident.
 */
static struct platform_driver qcom_spmi_smb;

int qcom_smbx_set_thermal_suspend(struct device_node *node, bool suspend)
{
	struct platform_device *pdev;
	struct smb_chip *chip;
	bool old_suspend;
	int ret = -EPROBE_DEFER;

	pdev = of_find_device_by_node(node);
	if (!pdev)
		return -EPROBE_DEFER;
	/* A device reference alone does not keep the driver's devres alive. */
	device_lock(&pdev->dev);
	if (pdev->dev.driver != &qcom_spmi_smb.driver)
		goto out;
	chip = platform_get_drvdata(pdev);

	mutex_lock(&chip->input_lock);
	old_suspend = chip->thermal_input_suspend;
	chip->thermal_input_suspend = suspend;
	ret = smb_set_input_suspend_locked(chip);
	/*
	 * Keep the vote if clearing it failed. A failed set stays recorded, so
	 * the next register update still applies it.
	 */
	if (ret && !suspend)
		chip->thermal_input_suspend = old_suspend;
	mutex_unlock(&chip->input_lock);
	if (!ret)
		power_supply_changed(chip->chg_psy);
out:
	device_unlock(&pdev->dev);
	put_device(&pdev->dev);

	return ret;
}
EXPORT_SYMBOL_GPL(qcom_smbx_set_thermal_suspend);

/* Board suspend coordinator: no software-only protection is assumed asleep.
 * Called from the VBUS guard prepare/complete while all buses are available.
 * The PM vote is independent of user and connector votes.
 */
int qcom_smbx_z01r_sleep(struct device_node *node, bool sleep)
{
	struct platform_device *pdev = of_find_device_by_node(node);
	struct smb_chip *chip;
	unsigned int cmd, input;
	int ret = 0, rc;

	if (!pdev)
		return -EPROBE_DEFER;
	device_lock(&pdev->dev);
	if (pdev->dev.driver != &qcom_spmi_smb.driver) {
		ret = -EPROBE_DEFER;
		goto out;
	}
	chip = platform_get_drvdata(pdev);
	if (chip->gen != SMB2 ||
	    !device_property_read_bool(&pdev->dev, "asus,soft-jeita")) {
		ret = -ENODEV;
		goto out;
	}
	if (sleep) {
		WRITE_ONCE(chip->pm_sleeping, true);
		cancel_delayed_work_sync(&chip->jeita_work);
		cancel_delayed_work_sync(&chip->status_change_work);
		mutex_lock(&chip->input_lock);
		chip->pm_input_suspend = true;
		ret = smb_set_input_suspend_locked(chip);
		rc = regmap_update_bits(chip->regmap,
			chip->base + CHARGING_ENABLE_CMD, CHARGING_ENABLE_CMD_BIT, 0);
		if (!ret)
			ret = rc;
		if (!ret)
			ret = regmap_read(chip->regmap,
				chip->base + CHARGING_ENABLE_CMD, &cmd);
		if (!ret)
			ret = regmap_read(chip->regmap,
				chip->base + USBIN_CMD_IL, &input);
		if (!ret && ((cmd & CHARGING_ENABLE_CMD_BIT) ||
			     !(input & USBIN_SUSPEND_BIT)))
			ret = -EIO;
		chip->jeita_enabled = false;
		chip->jeita_fcc = 0; /* force a fresh policy write on return */
		mutex_unlock(&chip->input_lock);
		if (!ret)
			dev_info(chip->dev, "suspend: USB input and charging disabled (readback verified)\n");
	} else {
		/* Connector has been checked by the caller; input stays off until
		 * a fresh battery sample and FCC/FV programming have completed.
		 * A failed battery sample leaves charging disabled via JEITA.
		 */
		/* A prior resume attempt may have rearmed the periodic job. */
		cancel_delayed_work_sync(&chip->jeita_work);
		WRITE_ONCE(chip->pm_sleeping, false);
		/*
		 * Run it through the workqueue: a direct call could run beside
		 * one queued by a sysfs write and leave charging enabled while
		 * the cached state says it is off.
		 */
		mod_delayed_work(system_percpu_wq, &chip->jeita_work, 0);
		flush_delayed_work(&chip->jeita_work);
		mod_delayed_work(system_percpu_wq, &chip->status_change_work,
				 msecs_to_jiffies(1000));
		mutex_lock(&chip->input_lock);
		chip->pm_input_suspend = false;
		ret = smb_set_input_suspend_locked(chip);
		if (ret)
			chip->pm_input_suspend = true;
		mutex_unlock(&chip->input_lock);
	}
	power_supply_changed(chip->chg_psy);
out:
	device_unlock(&pdev->dev);
	put_device(&pdev->dev);
	return ret;
}
EXPORT_SYMBOL_GPL(qcom_smbx_z01r_sleep);


static int smb_set_property(struct power_supply *psy,
			     enum power_supply_property psp,
			     const union power_supply_propval *val)
{
	struct smb_chip *chip = power_supply_get_drvdata(psy);
	int ret, i;

	switch (psp) {
	case POWER_SUPPLY_PROP_STATUS:
		mutex_lock(&chip->input_lock);
		chip->user_input_suspend = !val->intval;
		ret = smb_set_input_suspend_locked(chip);
		mutex_unlock(&chip->input_lock);
		return ret;
	case POWER_SUPPLY_PROP_CURRENT_MAX:
		return smb_set_current_limit(chip, val->intval);
	case POWER_SUPPLY_PROP_CHARGE_CONTROL_LIMIT:
		/* The JEITA worker owns charge current and enable. */
		if (!chip->jeita_active)
			return -EOPNOTSUPP;
		if (val->intval < 0 ||
		    val->intval >= ARRAY_SIZE(smb_charge_limit_ua))
			return -EINVAL;
		WRITE_ONCE(chip->charge_limit, val->intval);
		mod_delayed_work(system_percpu_wq, &chip->jeita_work, 0);
		return 0;
	case POWER_SUPPLY_PROP_CHARGE_BEHAVIOUR:
		if (!chip->jeita_active)
			return -EOPNOTSUPP;
		if (val->intval != POWER_SUPPLY_CHARGE_BEHAVIOUR_AUTO &&
		    val->intval != POWER_SUPPLY_CHARGE_BEHAVIOUR_INHIBIT_CHARGE)
			return -EINVAL;
		WRITE_ONCE(chip->charge_inhibit,
			   val->intval == POWER_SUPPLY_CHARGE_BEHAVIOUR_INHIBIT_CHARGE);
		mod_delayed_work(system_percpu_wq, &chip->jeita_work, 0);
		return 0;
	case POWER_SUPPLY_PROP_CONSTANT_CHARGE_VOLTAGE:
		if (!chip->jeita_active)
			return -EOPNOTSUPP;
		/* Only the ASUS steps: each has its own recharge threshold. */
		for (i = 0; i < ARRAY_SIZE(z01r_fv_levels); i++)
			if (val->intval == z01r_fv_levels[i].fv_uv)
				break;
		if (i == ARRAY_SIZE(z01r_fv_levels))
			return -EINVAL;
		WRITE_ONCE(chip->fv_level, i);
		mod_delayed_work(system_percpu_wq, &chip->jeita_work, 0);
		return 0;
	default:
		dev_err(chip->dev, "No setter for property: %d\n", psp);
		return -EINVAL;
	}
}

static int smb_property_is_writable(struct power_supply *psy,
				     enum power_supply_property psp)
{
	switch (psp) {
	case POWER_SUPPLY_PROP_STATUS:
	case POWER_SUPPLY_PROP_CURRENT_MAX:
	case POWER_SUPPLY_PROP_CHARGE_CONTROL_LIMIT:
	case POWER_SUPPLY_PROP_CHARGE_BEHAVIOUR:
	case POWER_SUPPLY_PROP_CONSTANT_CHARGE_VOLTAGE:
		return 1;
	default:
		return 0;
	}
}

static irqreturn_t smb_handle_batt_overvoltage(int irq, void *data)
{
	struct smb_chip *chip = data;
	int rc;

	rc = smbx_ov_status(chip);
	if (rc < 0) {
		dev_err(chip->dev, "could not read overvoltage status: %d\n", rc);
		return IRQ_HANDLED;
	}

	if (rc) {
		/* The hardware stops charging automatically */
		dev_err(chip->dev, "battery overvoltage detected\n");
	}

	power_supply_changed(chip->chg_psy);

	return IRQ_HANDLED;
}

static irqreturn_t smb_handle_usb_plugin(int irq, void *data)
{
	struct smb_chip *chip = data;

	power_supply_changed(chip->chg_psy);

	/* Let a new attach settle, also when a late check is pending. */
	WRITE_ONCE(chip->replugged, true);
	mod_delayed_work(system_percpu_wq, &chip->status_change_work,
			 msecs_to_jiffies(1500));

	return IRQ_HANDLED;
}

static irqreturn_t smb_handle_dcin_plugin(int irq, void *data)
{
	struct smb_chip *chip = data;
	unsigned int stat;
	int rc;

	rc = regmap_read(chip->regmap, chip->base + DCIN_INT_RT_STS, &stat);
	if (rc < 0)
		dev_err(chip->dev, "Couldn't read DCIN status: %d\n", rc);
	else
		dev_dbg(chip->dev, "DCIN %s\n",
			stat & DCIN_PLUGIN_RT_STS_BIT ? "plugged" : "unplugged");

	power_supply_changed(chip->chg_psy);

	return IRQ_HANDLED;
}

static irqreturn_t smb_handle_usb_icl_change(int irq, void *data)
{
	struct smb_chip *chip = data;

	power_supply_changed(chip->chg_psy);

	return IRQ_HANDLED;
}

static irqreturn_t smb_handle_chg_state_change(int irq, void *data)
{
	struct smb_chip *chip = data;

	power_supply_changed(chip->chg_psy);

	return IRQ_HANDLED;
}

static irqreturn_t smb_handle_wdog_bark(int irq, void *data)
{
	struct smb_chip *chip = data;
	int rc;

	power_supply_changed(chip->chg_psy);

	rc = regmap_write(chip->regmap, chip->base + BARK_BITE_WDOG_PET,
			  BARK_BITE_WDOG_PET_BIT);
	if (rc < 0)
		dev_err(chip->dev, "Couldn't pet the dog rc=%d\n", rc);

	return IRQ_HANDLED;
}

static bool smb_batt_info_has_prop(struct power_supply_battery_info *batt_info,
				   enum power_supply_property prop)
{
	return power_supply_battery_info_has_prop(batt_info, prop);
}

static int smb_power_supply_init(struct power_supply *psy)
{
	struct smb_chip *chip = power_supply_get_drvdata(psy);
	const struct smb_match_data *match_data = chip->match_data;
	struct power_supply_battery_info *batt_info;
	unsigned int fast_charge_current_sel;
	unsigned int float_voltage_sel;
	bool program_float_voltage = true;
	int fast_charge_current_ua;
	int float_voltage_uv;
	int rc;

	rc = power_supply_get_battery_info(psy, &batt_info);
	if (rc)
		return dev_err_probe(chip->dev, rc,
				     "Failed to get battery info\n");

	if (smb_batt_info_has_prop(batt_info,
				   POWER_SUPPLY_PROP_CONSTANT_CHARGE_VOLTAGE_MAX)) {
		float_voltage_uv = batt_info->constant_charge_voltage_max_uv;
	} else if (smb_batt_info_has_prop(batt_info,
					  POWER_SUPPLY_PROP_VOLTAGE_MAX_DESIGN)) {
		float_voltage_uv = batt_info->voltage_max_design_uv;
	} else {
		dev_warn(chip->dev,
			 "No battery float voltage; preserving hardware setting\n");
		program_float_voltage = false;
	}

	if (program_float_voltage) {
		if (float_voltage_uv < match_data->fv_min_uv ||
		    float_voltage_uv > match_data->fv_max_uv) {
			rc = dev_err_probe(chip->dev, -EINVAL,
					   "float voltage %d uV outside %u-%u uV\n",
					   float_voltage_uv,
					   match_data->fv_min_uv,
					   match_data->fv_max_uv);
			goto out_put_batt_info;
		}

		float_voltage_sel =
			(float_voltage_uv - match_data->fv_min_uv) /
			match_data->fv_step_uv;
		rc = regmap_update_bits(chip->regmap,
					chip->base + FLOAT_VOLTAGE_CFG,
					FLOAT_VOLTAGE_SETTING_MASK,
					float_voltage_sel);
		if (rc < 0) {
			rc = dev_err_probe(chip->dev, rc,
					   "could not set float voltage\n");
			goto out_put_batt_info;
		}
	}

	if (chip->gen == SMB5) {
		if (smb_batt_info_has_prop(batt_info,
					   POWER_SUPPLY_PROP_CONSTANT_CHARGE_CURRENT_MAX))
			fast_charge_current_ua =
				batt_info->constant_charge_current_max_ua;
		else
			fast_charge_current_ua = DCP_CURRENT_UA;

		if (fast_charge_current_ua > match_data->fcc_max_ua) {
			rc = dev_err_probe(chip->dev, -EINVAL,
					   "fast charge current %d uA exceeds %u uA\n",
					   fast_charge_current_ua,
					   match_data->fcc_max_ua);
			goto out_put_batt_info;
		}

		fast_charge_current_sel = fast_charge_current_ua /
			match_data->fcc_step_ua;
		rc = regmap_update_bits(chip->regmap,
					chip->base + FAST_CHARGE_CURRENT_CFG,
					FAST_CHARGE_CURRENT_SETTING_MASK,
					fast_charge_current_sel);
		if (rc < 0) {
			rc = dev_err_probe(chip->dev, rc,
					   "could not set fast charge current\n");
			goto out_put_batt_info;
		}

		rc = smb_set_current_limit(chip, SDP_CURRENT_UA);
		if (rc < 0) {
			rc = dev_err_probe(chip->dev, rc,
					   "could not set USB input current\n");
			goto out_put_batt_info;
		}

		if (program_float_voltage)
			dev_info(chip->dev,
				 "charge limits: float=%u uV fast=%u uA input=%u uA\n",
				 match_data->fv_min_uv +
				 float_voltage_sel * match_data->fv_step_uv,
				 fast_charge_current_sel * match_data->fcc_step_ua,
				 SDP_CURRENT_UA);
		else
			dev_info(chip->dev,
				 "charge limits: float=firmware fast=%u uA input=%u uA\n",
				 fast_charge_current_sel * match_data->fcc_step_ua,
				 SDP_CURRENT_UA);
	}

	/*
	 * Copy scalars: batt_info is released below. Without a charge current
	 * in the battery node, fall back to 1.5 A, as the 7.1 port did; a
	 * missing float voltage has no fallback and keeps charging off.
	 */
	if (chip->gen == SMB2 &&
	    device_property_read_bool(chip->dev, "asus,soft-jeita")) {
		WRITE_ONCE(chip->jeita_max_fv_uv,
			   program_float_voltage ? float_voltage_uv : 0);
		WRITE_ONCE(chip->jeita_max_fcc_ua,
			   smb_batt_info_has_prop(batt_info,
				POWER_SUPPLY_PROP_CONSTANT_CHARGE_CURRENT_MAX) ?
			   batt_info->constant_charge_current_max_ua : DCP_CURRENT_UA);
	}
	rc = 0;

out_put_batt_info:
	power_supply_put_battery_info(psy, batt_info);

	if (rc)
		return rc;

	if (chip->gen != SMB5)
		return 0;

	rc = regmap_update_bits(chip->regmap,
				chip->base + CHARGING_ENABLE_CMD,
				CHARGING_ENABLE_CMD_BIT,
				CHARGING_ENABLE_CMD_BIT);
	if (rc < 0)
		return dev_err_probe(chip->dev, rc,
				     "could not enable charging\n");

	rc = regmap_update_bits(chip->regmap,
				chip->base + USBIN_CMD_IL,
				USBIN_SUSPEND_BIT, 0);
	if (rc < 0)
		return dev_err_probe(chip->dev, rc,
				     "could not enable USB input\n");

	return 0;
}

static const struct power_supply_desc smb_psy_desc = {
	.name = "pmi8998_charger",
	.type = POWER_SUPPLY_TYPE_USB,
	.usb_types = BIT(POWER_SUPPLY_USB_TYPE_SDP) |
		     BIT(POWER_SUPPLY_USB_TYPE_CDP) |
		     BIT(POWER_SUPPLY_USB_TYPE_DCP) |
		     BIT(POWER_SUPPLY_USB_TYPE_UNKNOWN),
	.charge_behaviours = BIT(POWER_SUPPLY_CHARGE_BEHAVIOUR_AUTO) |
			     BIT(POWER_SUPPLY_CHARGE_BEHAVIOUR_INHIBIT_CHARGE),
	.properties = smb_properties,
	.num_properties = ARRAY_SIZE(smb_properties),
	.get_property = smb_get_property,
	.set_property = smb_set_property,
	.property_is_writeable = smb_property_is_writable,
	.init = smb_power_supply_init,
};

/* Init sequence derived from vendor downstream driver */
static const struct smb_init_register smb5_init_seq[] = {
	/*
	 * TCPM owns the separate Type-C peripheral. This register only
	 * controls how the charger's USBIN peripheral starts BC1.2 detection.
	 */
	{ .addr = USBIN_TYPE_C_CFG,
	  .mask = APSD_START_ON_CC_BIT,
	  .val = 0 },
	/* Enable BC1.2 source detection without unsupported HVDCP negotiation. */
	{ .addr = USBIN_OPTIONS_1_CFG,
	  .mask = HVDCP_AUTH_ALG_EN_CFG_BIT |
		  HVDCP_AUTONOMOUS_MODE_EN_CFG_BIT | AUTO_SRC_DETECT_BIT |
		  HVDCP_EN_BIT,
	  .val = AUTO_SRC_DETECT_BIT },
	/* Set the default SDP charger type to a 500ma USB 2.0 port */
	{ .addr = USBIN_ICL_OPTIONS,
	  .mask = USBIN_MODE_CHG_BIT,
	  .val = USBIN_MODE_CHG_BIT },
	{ .addr = CMD_ICL_OVERRIDE,
	  .mask = ICL_OVERRIDE_BIT,
	  .val = 0 },
	{ .addr = USBIN_LOAD_CFG,
	  .mask = ICL_OVERRIDE_AFTER_APSD_BIT,
	  .val = 0 },
	/* Disable watchdog */
	{ .addr = SNARL_BARK_BITE_WD_CFG, .mask = 0xff, .val = 0 },
	{ .addr = WD_CFG,
	  .mask = WATCHDOG_TRIGGER_AFP_EN_BIT | WDOG_TIMER_EN_ON_PLUGIN_BIT |
		  BARK_WDOG_INT_EN_BIT,
	  .val = 0 },
	/*
	 * Enable Automatic Input Current Limit, this will slowly ramp up the current
	 * When connected to a wall charger, and automatically stop when it detects
	 * the charger current limit (voltage drop?) or it reaches the programmed limit.
	 */
	{ .addr = USBIN_AICL_OPTIONS_CFG,
	  .mask = USBIN_AICL_PERIODIC_RERUN_EN_BIT | USBIN_AICL_ADC_EN_BIT
			| USBIN_AICL_EN_BIT | SUSPEND_ON_COLLAPSE_USBIN_BIT,
	  .val = USBIN_AICL_PERIODIC_RERUN_EN_BIT | USBIN_AICL_EN_BIT |
		 SUSPEND_ON_COLLAPSE_USBIN_BIT },
	{ .addr = AICL_RERUN_TIME_CFG,
	  .mask = AICL_RERUN_TIME_MASK,
	  .val = AICL_RERUN_TIME_12_SECS },
};

/* Init sequence derived from vendor downstream driver */
static const struct smb_init_register smb2_init_seq[] = {
	{ .addr = AICL_RERUN_TIME_CFG,
	  .mask = AICL_RERUN_TIME_MASK,
	  .val = AICL_RERUN_TIME_3_SECS },
	/*
	 * By default configure us as an upstream facing port
	 * FIXME: This will be handled by the type-c driver
	 */
	{ .addr = TYPE_C_INTRPT_ENB_SOFTWARE_CTRL,
	  .mask = TYPEC_POWER_ROLE_CMD_MASK | SMB2_VCONN_EN_SRC_BIT |
		  VCONN_EN_VALUE_BIT,
	  .val = SMB2_VCONN_EN_SRC_BIT },
	/*
	 * Disable Type-C factory mode and stay in Attached.SRC state when VCONN
	 * over-current happens
	 */
	{ .addr = USBIN_TYPE_C_CFG,
	  .mask = FACTORY_MODE_DETECTION_EN_BIT | VCONN_OC_CFG_BIT,
	  .val = 0 },
	/*
	 * Use VBAT to determine the recharge threshold when battery is full
	 * rather than the state of charge.
	 */
	{ .addr = SMB2_FG_UPDATE_CFG_2_SEL,
	  .mask = SMB2_SOC_LT_CHG_RECHARGE_THRESH_SEL_BIT |
		  SMB2_VBT_LT_CHG_RECHARGE_THRESH_SEL_BIT,
	  .val = SMB2_VBT_LT_CHG_RECHARGE_THRESH_SEL_BIT },
	{ .addr = USBIN_OPTIONS_1_CFG, .mask = HVDCP_EN_BIT, .val = 0 },
	/*
	 * Match downstream defaults
	 * CHG_EN_SRC_BIT - charger enable is controlled by software
	 * CHG_EN_POLARITY_BIT - polarity of charge enable pin when in HW control
	 *                       pulled low on OnePlus 6 and SHIFT6mq
	 * PRETOFAST_TRANSITION_CFG_BIT -
	 * BAT_OV_ECC_BIT -
	 * I_TERM_BIT - Current termination ?? 0 = enabled
	 * AUTO_RECHG_BIT - Enable automatic recharge when battery is full
	 *                  0 = enabled
	 * EN_ANALOG_DROP_IN_VBATT_BIT
	 * CHARGER_INHIBIT_BIT - Inhibit charging based on battery voltage
	 *                       instead of ??
	 */
	{ .addr = CHGR_CFG2,
	  .mask = CHG_EN_SRC_BIT | CHG_EN_POLARITY_BIT |
		  PRETOFAST_TRANSITION_CFG_BIT | BAT_OV_ECC_BIT | I_TERM_BIT |
		  AUTO_RECHG_BIT | EN_ANALOG_DROP_IN_VBATT_BIT |
		  CHARGER_INHIBIT_BIT,
	  .val = CHARGER_INHIBIT_BIT },
	/*
	 * Set the enable command only once CHGR_CFG2 has selected software
	 * control, or a charger its watchdog has disabled stays disabled.
	 */
	{ .addr = CHARGING_ENABLE_CMD,
	  .mask = CHARGING_ENABLE_CMD_BIT,
	  .val = CHARGING_ENABLE_CMD_BIT },
	/* STAT pin software override, match downstream. Parallel charging? */
	{ .addr = STAT_CFG,
	  .mask = STAT_SW_OVERRIDE_CFG_BIT,
	  .val = STAT_SW_OVERRIDE_CFG_BIT },
	/* Set the default SDP charger type to a 500ma USB 2.0 port */
	{ .addr = USBIN_ICL_OPTIONS,
	  .mask = USB51_MODE_BIT | USBIN_MODE_CHG_BIT,
	  .val = USB51_MODE_BIT },
	/* Disable watchdog */
	{ .addr = SNARL_BARK_BITE_WD_CFG, .mask = 0xff, .val = 0 },
	{ .addr = WD_CFG,
	  .mask = WATCHDOG_TRIGGER_AFP_EN_BIT | WDOG_TIMER_EN_ON_PLUGIN_BIT |
		  BARK_WDOG_INT_EN_BIT,
	  .val = 0 },
	/* These bits aren't documented anywhere */
	{ .addr = USBIN_5V_AICL_THRESHOLD_CFG,
	  .mask = USBIN_5V_AICL_THRESHOLD_CFG_MASK,
	  .val = 0x3 },
	{ .addr = USBIN_CONT_AICL_THRESHOLD_CFG,
	  .mask = USBIN_CONT_AICL_THRESHOLD_CFG_MASK,
	  .val = 0x3 },
	/*
	 * Enable Automatic Input Current Limit, this will slowly ramp up the current
	 * When connected to a wall charger, and automatically stop when it detects
	 * the charger current limit (voltage drop?) or it reaches the programmed limit.
	 */
	{ .addr = USBIN_AICL_OPTIONS_CFG,
	  .mask = USBIN_AICL_START_AT_MAX_BIT | USBIN_AICL_ADC_EN_BIT |
		  USBIN_AICL_EN_BIT | SUSPEND_ON_COLLAPSE_USBIN_BIT |
		  USBIN_HV_COLLAPSE_RESPONSE_BIT |
		  USBIN_LV_COLLAPSE_RESPONSE_BIT,
	  .val = USBIN_HV_COLLAPSE_RESPONSE_BIT |
		 USBIN_LV_COLLAPSE_RESPONSE_BIT | USBIN_AICL_EN_BIT },
	/*
	 * Set pre charge current to default, the OnePlus 6 bootloader
	 * sets this very conservatively.
	 */
	{ .addr = PRE_CHARGE_CURRENT_CFG,
	  .mask = PRE_CHARGE_CURRENT_SETTING_MASK,
	  .val = 500000 / SMB2_CURRENT_STEP_UA },
	/*
	 * Not so with asus,soft-jeita (Z01R): z01r_jeita_work() rewrites this
	 * register at run time, up to 1.95 A.
	 */
	/*
	 * This overrides all of the current limit options exposed to userspace
	 * and prevents the device from pulling more than ~1A. This is done
	 * to minimise potential fire hazard risks.
	 */
	{ .addr = FAST_CHARGE_CURRENT_CFG,
	  .mask = FAST_CHARGE_CURRENT_SETTING_MASK,
	  .val = 1000000 / SMB2_CURRENT_STEP_UA },
	/*
	 * DCIN is fed by a wireless power receiver on some boards. Don't use
	 * the WiPower protocol and limit the input current to what a 5V
	 * baseline power profile transmitter can deliver.
	 */
	{ .addr = WI_PWR_OPTIONS, .mask = 0xff, .val = 0 },
	{ .addr = DCIN_AICL_REF_SEL_CFG, .mask = 0xff, .val = 0x02 },
	{ .addr = DCIN_AICL_OPTIONS_CFG, .mask = DCIN_AICL_ADC_EN_BIT, .val = 0 },
	{ .addr = DCIN_CURRENT_LIMIT_CFG,
	  .mask = DCIN_CURRENT_LIMIT_MASK,
	  .val = 700000 / SMB2_CURRENT_STEP_UA },
};

static const struct smb_match_data pmi8998_match_data = {
	.init_seq = smb2_init_seq,
	.init_seq_len = ARRAY_SIZE(smb2_init_seq),
	.name = "pmi8998",
	.gen = SMB2,
	.fv_min_uv = 3487500,
	.fv_max_uv = 4920000,
	.fv_step_uv = 7500,
	.fcc_max_ua = 4500000,
	.fcc_step_ua = 25000,
	.icl_max_ua = 4800000,
	.icl_step_ua = 25000,
	.icl_status = SMB2_ICL_STATUS,
	.usbin_current_scale = 1,
};

static const struct smb_match_data pm660_match_data = {
	.init_seq = smb2_init_seq,
	.init_seq_len = ARRAY_SIZE(smb2_init_seq),
	.name = "pm660",
	.gen = SMB2,
	.fv_min_uv = 3487500,
	.fv_max_uv = 4920000,
	.fv_step_uv = 7500,
	.fcc_max_ua = 4500000,
	.fcc_step_ua = 25000,
	.icl_max_ua = 4800000,
	.icl_step_ua = 25000,
	.icl_status = SMB2_ICL_STATUS,
	.usbin_current_scale = 1,
};

static const struct smb_match_data pm8150b_match_data = {
	.init_seq = smb5_init_seq,
	.init_seq_len = ARRAY_SIZE(smb5_init_seq),
	.name = "pm8150b",
	.gen = SMB5,
	.fv_min_uv = 3600000,
	.fv_max_uv = 4790000,
	.fv_step_uv = 10000,
	.fcc_max_ua = 8000000,
	.fcc_step_ua = 50000,
	.icl_max_ua = 5000000,
	.icl_step_ua = 50000,
	.icl_status = SMB5_AICL_ICL_STATUS,
	.usbin_current_scale = 5,
};

static int smb_init_hw(struct smb_chip *chip,
		       const struct smb_init_register *init_seq, size_t len)
{
	struct device_node *typec;
	bool gen1_typec = false;
	int rc, i;

	if (chip->gen == SMB2 && IS_ENABLED(CONFIG_TYPEC_QCOM_PMIC)) {
		typec = of_get_compatible_child(chip->dev->parent->of_node,
					       "qcom,pmi8998-typec");
		gen1_typec = of_device_is_available(typec);
		of_node_put(typec);
	}

	for (i = 0; i < len; i++) {
		/* TCPM owns the SMB2 CC role and VCONN when its node is enabled. */
		if (gen1_typec && init_seq[i].addr == TYPE_C_INTRPT_ENB_SOFTWARE_CTRL)
			continue;

		/* Do not enable charging during probe before the first JEITA sample. */
		if (chip->gen == SMB2 &&
		    device_property_read_bool(chip->dev, "asus,soft-jeita") &&
		    init_seq[i].addr == CHARGING_ENABLE_CMD) {
			rc = regmap_update_bits(chip->regmap,
				chip->base + CHARGING_ENABLE_CMD,
				CHARGING_ENABLE_CMD_BIT, 0);
			if (rc)
				return rc;
			/* Enable autonomous hard JEITA without removing soft safeguards. */
			rc = regmap_update_bits(chip->regmap,
				chip->base + Z01R_JEITA_EN_CFG,
				Z01R_JEITA_HARDLIMIT_BIT, Z01R_JEITA_HARDLIMIT_BIT);
			if (rc)
				return rc;
			continue;
		}

		dev_dbg(chip->dev, "%d: Writing 0x%02x to 0x%02x\n", i,
			init_seq[i].val, init_seq[i].addr);
		rc = regmap_update_bits(chip->regmap,
					chip->base + init_seq[i].addr,
					init_seq[i].mask,
					init_seq[i].val);
		if (rc < 0)
			return dev_err_probe(chip->dev, rc,
					     "%s: init command %d failed\n",
					     __func__, i);
	}

	return 0;
}

static void smb_restore_charge_enable(void *data)
{
	struct smb_chip *chip = data;
	int rc;

	rc = regmap_update_bits(chip->regmap,
				chip->base + CHARGING_ENABLE_CMD,
				CHARGING_ENABLE_CMD_BIT,
				chip->initial_charge_enable);
	if (rc < 0)
		dev_err(chip->dev, "Couldn't restore charging state: %d\n", rc);
}

static int smb_init_irq(struct smb_chip *chip, int *irq, const char *name,
			 irqreturn_t (*handler)(int irq, void *data))
{
	int irqnum;
	int rc;

	irqnum = platform_get_irq_byname(to_platform_device(chip->dev), name);
	if (irqnum < 0)
		return irqnum;

	rc = devm_request_threaded_irq(chip->dev, irqnum, NULL, handler,
				       IRQF_ONESHOT, name, chip);
	if (rc < 0)
		return rc;

	if (irq)
		*irq = irqnum;

	return 0;
}

static void smb_restore_charge_state(void *data)
{
	struct smb_chip *chip = data;
	int rc;

	rc = regmap_update_bits(chip->regmap,
				chip->base + CHARGING_ENABLE_CMD,
				CHARGING_ENABLE_CMD_BIT,
				chip->initial_charge_enable);
	if (rc < 0) {
		dev_err(chip->dev, "could not restore charging state: %d\n", rc);
		return;
	}

	if (chip->gen == SMB5) {
		rc = regmap_update_bits(chip->regmap,
					chip->base + USBIN_CMD_IL,
					USBIN_SUSPEND_BIT,
					chip->initial_usb_suspend);
		if (rc < 0)
			dev_err(chip->dev,
				"could not restore USB input state: %d\n", rc);
	}
}

/* Read-only diagnostic snapshot; no register or temperature injection. */
static ssize_t thermal_protection_show(struct device *dev,
				       struct device_attribute *attr, char *buf)
{
	struct smb_chip *chip = dev_get_drvdata(dev);
	unsigned int bat, range, jeita;
	int rc;

	rc = regmap_read(chip->regmap, chip->base + BATTERY_CHARGER_STATUS_2, &bat);
	if (rc)
		return rc;
	rc = regmap_read(chip->regmap, chip->base + SMB_REG_OFFSET(chip) + 0x06, &range);
	if (rc)
		return rc;
	rc = regmap_read(chip->regmap, chip->base + Z01R_JEITA_EN_CFG, &jeita);
	if (rc)
		return rc;
	return sysfs_emit(buf, "battery_status=0x%02x jeita_cfg=0x%02x temp_range=0x%02x thermal_reg=%u tlim=%u jeita_band=%d fcc_ua=%d fv_uv=%d enabled=%u pm_sleep=%u pm_input=%u user_input=%u thermal_input=%u max_fcc_ua=%d max_fv_uv=%d charge_limit=%d charge_inhibit=%u\n",
		bat, jeita, range, !!(range & BIT(6)), !!(range & BIT(5)),
		READ_ONCE(chip->jeita_state), READ_ONCE(chip->jeita_fcc),
		READ_ONCE(chip->jeita_fv), READ_ONCE(chip->jeita_enabled),
		READ_ONCE(chip->pm_sleeping), READ_ONCE(chip->pm_input_suspend),
		READ_ONCE(chip->user_input_suspend), READ_ONCE(chip->thermal_input_suspend),
		READ_ONCE(chip->jeita_max_fcc_ua), READ_ONCE(chip->jeita_max_fv_uv),
		READ_ONCE(chip->charge_limit), READ_ONCE(chip->charge_inhibit));
}
static DEVICE_ATTR_RO(thermal_protection);
static struct attribute *z01r_protection_attrs[] = {
	&dev_attr_thermal_protection.attr, NULL,
};
static const struct attribute_group z01r_protection_group = {
	.attrs = z01r_protection_attrs,
};

static int smb_probe(struct platform_device *pdev)
{
	struct power_supply_config supply_config = {};
	struct power_supply_desc *desc;
	struct smb_chip *chip;
	unsigned int charge_enable;
	const struct smb_match_data *match_data;
	unsigned int reg;
	int rc, irq;

	chip = devm_kzalloc_obj(&pdev->dev, *chip);
	if (!chip)
		return -ENOMEM;

	chip->dev = &pdev->dev;
	chip->name = pdev->name;
	mutex_init(&chip->input_lock);

	chip->regmap = dev_get_regmap(pdev->dev.parent, NULL);
	if (!chip->regmap)
		return dev_err_probe(chip->dev, -ENODEV,
				     "failed to locate the regmap\n");

	rc = device_property_read_u32(chip->dev, "reg", &chip->base);
	if (rc < 0)
		return dev_err_probe(chip->dev, rc,
				     "Couldn't read base address\n");

	chip->usb_in_v_chan = devm_iio_channel_get(chip->dev, "usbin_v");
	if (IS_ERR(chip->usb_in_v_chan))
		return dev_err_probe(chip->dev, PTR_ERR(chip->usb_in_v_chan),
				     "Couldn't get usbin_v IIO channel\n");

	chip->usb_in_i_chan = devm_iio_channel_get(chip->dev, "usbin_i");
	if (IS_ERR(chip->usb_in_i_chan)) {
		return dev_err_probe(chip->dev, PTR_ERR(chip->usb_in_i_chan),
				     "Couldn't get usbin_i IIO channel\n");
	}

	match_data = device_get_match_data(chip->dev);
	if (!match_data)
		return dev_err_probe(chip->dev, -ENODEV,
				     "missing match data\n");

	chip->gen = match_data->gen;
	chip->match_data = match_data;
	chip->icl_max_ua = match_data->icl_max_ua;
	chip->icl_step_ua = match_data->icl_step_ua;
	chip->icl_status = match_data->icl_status;
	chip->usbin_current_scale = match_data->usbin_current_scale;

	dev_info(chip->dev, "Generation %s\n", chip->gen == SMB2 ? "SMB2" : "SMB5");
	if (chip->gen == SMB5) {
		rc = regmap_read(chip->regmap, chip->base + USBIN_CMD_IL, &reg);
		if (rc < 0)
			return dev_err_probe(chip->dev, rc,
					     "could not read USB input state\n");
		chip->initial_usb_suspend = reg & USBIN_SUSPEND_BIT;
	}

	rc = regmap_read(chip->regmap,
			 chip->base + CHARGING_ENABLE_CMD, &reg);
	if (rc < 0)
		return dev_err_probe(chip->dev, rc,
				     "could not read charging state\n");
	chip->initial_charge_enable = reg & CHARGING_ENABLE_CMD_BIT;

	rc = devm_add_action_or_reset(chip->dev,
				      smb_restore_charge_state, chip);
	if (rc < 0)
		return rc;

	if (chip->gen == SMB5) {
		/* Do not use bootloader charge limits while configuring SMB5. */
		rc = regmap_update_bits(chip->regmap,
					chip->base + USBIN_CMD_IL,
					USBIN_SUSPEND_BIT, USBIN_SUSPEND_BIT);
		if (rc < 0)
			return dev_err_probe(chip->dev, rc,
					     "could not suspend USB input\n");

		rc = regmap_update_bits(chip->regmap,
					chip->base + CHARGING_ENABLE_CMD,
					CHARGING_ENABLE_CMD_BIT, 0);
		if (rc < 0)
			return dev_err_probe(chip->dev, rc,
					     "could not disable charging\n");
	}

	if (chip->gen == SMB2) {
		/* A soft-JEITA probe failure must never restore firmware charging. */
		if (device_property_read_bool(chip->dev, "asus,soft-jeita")) {
			chip->initial_charge_enable = 0;
		} else {
			rc = regmap_read(chip->regmap,
					 chip->base + CHARGING_ENABLE_CMD,
					 &charge_enable);
			if (rc < 0)
				return dev_err_probe(chip->dev, rc,
						     "Couldn't read charging state\n");
			chip->initial_charge_enable =
				charge_enable & CHARGING_ENABLE_CMD_BIT;
		}
		rc = devm_add_action_or_reset(chip->dev,
					   smb_restore_charge_enable, chip);
		if (rc)
			return dev_err_probe(chip->dev, rc,
					     "Couldn't register charging state rollback\n");
	}

	rc = smb_init_hw(chip, match_data->init_seq, match_data->init_seq_len);
	if (rc < 0)
		return rc;

	supply_config.drv_data = chip;
	supply_config.fwnode = dev_fwnode(&pdev->dev);

	desc = devm_kzalloc_obj(chip->dev, *desc);
	if (!desc)
		return -ENOMEM;
	memcpy(desc, &smb_psy_desc, sizeof(smb_psy_desc));
	desc->name =
		devm_kasprintf(chip->dev, GFP_KERNEL, "%s-charger",
			       match_data->name);
	if (!desc->name)
		return -ENOMEM;

	/* sysfs writers can queue these as soon as the supply is registered. */
	INIT_DELAYED_WORK(&chip->status_change_work, smb_status_change_work);
	INIT_DELAYED_WORK(&chip->jeita_work, z01r_jeita_work);
	chip->jeita_state = -1;
	chip->event_status = -1;
	chip->event_health = -1;
	chip->fv_level = Z01R_FV_LEVEL_DEFAULT;

	chip->chg_psy =
		devm_power_supply_register(chip->dev, desc, &supply_config);
	if (IS_ERR(chip->chg_psy))
		return dev_err_probe(chip->dev, PTR_ERR(chip->chg_psy),
				     "failed to register power supply\n");

	/*
	 * Added after the supply so that devres disables the works before it
	 * unregisters it: JEITA first, then stop charging.
	 */
	if (chip->gen == SMB2 &&
	    device_property_read_bool(chip->dev, "asus,soft-jeita")) {
		rc = devm_add_action_or_reset(chip->dev, z01r_stop_charging, chip);
		if (rc)
			return rc;
		rc = devm_add_action_or_reset(chip->dev, smb_disable_work,
					      &chip->jeita_work);
		if (rc)
			return rc;
	}
	rc = devm_add_action_or_reset(chip->dev, smb_disable_work,
				      &chip->status_change_work);
	if (rc)
		return rc;

	/*
	 * PMI8998 drops USBIN when VBUS is outside the allowed adapter range.
	 * Stock ASUS firmware sets 5-9 V once and never changes it, and never
	 * takes 12 V. Do the same: rewriting the range while a cable is
	 * attached restarts input detection.
	 */
	if (chip->gen == SMB2) {
		unsigned int allow = 0, fsw = 0;

		regmap_read(chip->regmap, chip->base + USBIN_ADAPTER_ALLOW_CFG, &allow);
		regmap_read(chip->regmap, chip->base + CFG_BUCKBOOST_FREQ_SELECT_BUCK, &fsw);
		dev_info(chip->dev, "boot USB input range 0x%02x, buck frequency 0x%02x\n",
			 allow, fsw);
		if ((allow & USBIN_ADAPTER_ALLOW_MASK) != USBIN_ADAPTER_ALLOW_5V_TO_9V) {
			rc = regmap_update_bits(chip->regmap,
						chip->base + USBIN_ADAPTER_ALLOW_CFG,
						USBIN_ADAPTER_ALLOW_MASK,
						USBIN_ADAPTER_ALLOW_5V_TO_9V);
			if (rc)
				return dev_err_probe(chip->dev, rc,
						     "Failed to set USB input range\n");
			dev_info(chip->dev, "USB input range set to 5-9 V\n");
		}
	}

	chip->psy_nb.notifier_call = smb_psy_notifier;
	rc = power_supply_reg_notifier(&chip->psy_nb);
	if (rc)
		return dev_err_probe(chip->dev, rc,
				     "Failed to register power supply notifier\n");
	rc = devm_add_action_or_reset(chip->dev, smb_unreg_psy_notifier, chip);
	if (rc)
		return rc;

	rc = smb_init_irq(chip, &irq, "bat-ov", smb_handle_batt_overvoltage);
	if (rc < 0)
		return rc;

	rc = smb_init_irq(chip, &chip->cable_irq, "usb-plugin",
			   smb_handle_usb_plugin);
	if (rc < 0)
		return rc;

	rc = smb_init_irq(chip, &irq, "usbin-icl-change",
			   smb_handle_usb_icl_change);
	if (rc < 0)
		return rc;
	rc = smb_init_irq(chip, &irq, "wdog-bark", smb_handle_wdog_bark);
	if (rc < 0)
		return rc;

	/* Optional, only boards with a DCIN supply describe it */
	if (platform_get_irq_byname_optional(pdev, "dcin-plugin") > 0) {
		rc = smb_init_irq(chip, &irq, "dcin-plugin",
				  smb_handle_dcin_plugin);
		if (rc < 0)
			return rc;
	}

	/* Optional: not every device tree lists it */
	irq = platform_get_irq_byname_optional(pdev, "chg-state-change");
	if (irq > 0) {
		rc = devm_request_threaded_irq(chip->dev, irq, NULL,
					       smb_handle_chg_state_change,
					       IRQF_ONESHOT, "chg-state-change",
					       chip);
		if (rc < 0)
			return dev_err_probe(chip->dev, rc,
					     "Couldn't request irq chg-state-change\n");
	} else if (irq != -ENXIO) {
		return dev_err_probe(chip->dev, irq,
				     "Couldn't get irq chg-state-change\n");
	}

	devm_device_init_wakeup(chip->dev);

	rc = devm_pm_set_wake_irq(chip->dev, chip->cable_irq);
	if (rc < 0)
		return dev_err_probe(chip->dev, rc, "Couldn't set wake irq\n");

	devm_remove_action(chip->dev, smb_restore_charge_state, chip);

	platform_set_drvdata(pdev, chip);

	if (chip->gen == SMB2 &&
	    device_property_read_bool(chip->dev, "asus,soft-jeita")) {
		chip->jeita_active = true;
		rc = regmap_update_bits(chip->regmap, chip->base + CHARGING_ENABLE_CMD,
					CHARGING_ENABLE_CMD_BIT, 0);
		if (rc)
			return rc;
		rc = devm_device_add_group(chip->dev, &z01r_protection_group);
		if (rc)
			return rc;
		schedule_delayed_work(&chip->jeita_work, 0);
	}

	/* Initialise charger state */
	schedule_delayed_work(&chip->status_change_work, 0);

	/*
	 * Removed only now that probe can no longer fail: until here devres
	 * puts the charge enable back (to off with soft JEITA) on any error.
	 */
	if (chip->gen == SMB2)
		devm_remove_action(chip->dev, smb_restore_charge_enable, chip);

	return 0;
}

static const struct of_device_id smb_match_id_table[] = {
	{ .compatible = "qcom,pmi8998-charger", .data = &pmi8998_match_data },
	{ .compatible = "qcom,pm660-charger", .data = &pm660_match_data },
	{ .compatible = "qcom,pm8150b-charger", .data = &pm8150b_match_data },
	{ /* sentinal */ }
};
MODULE_DEVICE_TABLE(of, smb_match_id_table);

static struct platform_driver qcom_spmi_smb = {
	.probe = smb_probe,
	.driver = {
		.name = "qcom-smbx-charger",
		.of_match_table = smb_match_id_table,
		},
};

module_platform_driver(qcom_spmi_smb);

MODULE_AUTHOR("Casey Connolly <casey.connolly@linaro.org>");
MODULE_DESCRIPTION("Qualcomm SMB2 and SMB5 Charger Driver");
MODULE_LICENSE("GPL");
MODULE_IMPORT_NS("IIO_CONSUMER");
