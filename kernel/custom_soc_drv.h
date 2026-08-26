/*
 * custom_soc_drv.h - Internal driver header
 *
 * Private data structures for the custom SoC peripheral driver.
 * This file is internal to the kernel module only.
 *
 * SPDX-License-Identifier: GPL-2.0
 */

#ifndef _CUSTOM_SOC_DRV_H_
#define _CUSTOM_SOC_DRV_H_

#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/mutex.h>
#include <linux/spinlock.h>
#include <linux/workqueue.h>
#include <linux/ktime.h>
#include <linux/atomic.h>

#include "../include/custom_soc_regs.h"
#include "../include/custom_soc_ioctl.h"

#define CSOC_DRIVER_NAME    "custom_soc"
#define CSOC_CLASS_NAME     "csoc"
#define CSOC_DEVICE_NAME    "csoc0"

/* CRC32 polynomial (IEEE 802.3, reversed) */
#define CRC32_POLYNOMIAL    0xEDB88320U

/* Maximum DMA transfer size */
#define CSOC_MAX_DMA_SIZE   (1024 * 1024)

#endif /* _CUSTOM_SOC_DRV_H_ */
