/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef _QCOM_SMBX_Z01R_H
#define _QCOM_SMBX_Z01R_H
#include <linux/errno.h>
#include <linux/kconfig.h>
#include <linux/types.h>
struct device_node;
/*
 * The stubs let the VBUS regulator build without the charger. They return an
 * error, never success, so protection is not assumed to have happened.
 */
#if IS_REACHABLE(CONFIG_CHARGER_QCOM_SMB2)
int qcom_smbx_set_thermal_suspend(struct device_node *node, bool suspend);
int qcom_smbx_z01r_sleep(struct device_node *node, bool sleep);
#else
static inline int qcom_smbx_set_thermal_suspend(struct device_node *node, bool suspend)
{
	return -EOPNOTSUPP;
}
static inline int qcom_smbx_z01r_sleep(struct device_node *node, bool sleep)
{
	return -EOPNOTSUPP;
}
#endif
#endif
