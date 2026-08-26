/*
 * custom_soc_ioctl.h - IOCTL Command Definitions
 *
 * Defines ioctl commands for the custom SoC peripheral driver.
 * Shared between kernel space and user space.
 *
 * SPDX-License-Identifier: GPL-2.0
 */

#ifndef _CUSTOM_SOC_IOCTL_H_
#define _CUSTOM_SOC_IOCTL_H_

#ifdef __KERNEL__
#include <linux/ioctl.h>
#include <linux/types.h>
#else
#include <sys/ioctl.h>
#include <stdint.h>
typedef uint32_t __u32;
typedef uint8_t  __u8;
#endif

/* IOCTL magic number - unique per driver (use 'C' for Custom) */
#define CSOC_IOC_MAGIC  'C'

/* ================================================================
 *  Data structures for ioctl transfers
 * ================================================================ */

/**
 * struct csoc_reg_access - Register read/write structure
 * @offset: Register byte offset (must be 4-byte aligned)
 * @value:  Data value to write, or value read back
 */
struct csoc_reg_access {
    __u32 offset;
    __u32 value;
};

/**
 * struct csoc_crc_request - CRC32 computation request
 * @data:     Pointer to input data buffer (userspace address)
 * @length:   Length of data in bytes
 * @seed:     Initial CRC seed value (use 0xFFFFFFFF for standard)
 * @result:   Computed CRC32 value (output)
 */
struct csoc_crc_request {
    __u32 data;       /* Will be cast to pointer in driver */
    __u32 length;
    __u32 seed;
    __u32 result;
};

/**
 * struct csoc_pwm_config - PWM configuration
 * @period_ns:   Period in nanoseconds
 * @duty_ns:     Duty cycle in nanoseconds (high time)
 * @enable:      1 = enable, 0 = disable
 * @invert:      1 = invert output, 0 = normal
 */
struct csoc_pwm_config {
    __u32 period_ns;
    __u32 duty_ns;
    __u32 enable;
    __u32 invert;
};

/**
 * struct csoc_dma_request - DMA transfer request
 * @src_addr:   Source buffer (userspace address)
 * @dst_addr:   Destination buffer (userspace address)
 * @length:     Transfer length in bytes
 * @crc_mode:   1 = also compute CRC on data, 0 = plain copy
 * @crc_result: CRC32 result if crc_mode=1 (output)
 * @status:     Transfer status (output)
 */
struct csoc_dma_request {
    __u32 src_addr;
    __u32 dst_addr;
    __u32 length;
    __u32 crc_mode;
    __u32 crc_result;
    __u32 status;
};

/**
 * struct csoc_dev_info - Device information
 * @version:      IP core version
 * @irq_count:    Total interrupts serviced
 * @crc_ops:      Total CRC operations performed
 * @dma_ops:      Total DMA operations performed
 * @uptime_secs:  Seconds since driver load
 */
struct csoc_dev_info {
    __u32 version;
    __u32 irq_count;
    __u32 crc_ops;
    __u32 dma_ops;
    __u32 uptime_secs;
};

/* ================================================================
 *  IOCTL command definitions
 * ================================================================ */

/* Register access */
#define CSOC_IOC_REG_READ       _IOWR(CSOC_IOC_MAGIC, 1, struct csoc_reg_access)
#define CSOC_IOC_REG_WRITE      _IOW (CSOC_IOC_MAGIC, 2, struct csoc_reg_access)

/* CRC32 engine */
#define CSOC_IOC_CRC_COMPUTE    _IOWR(CSOC_IOC_MAGIC, 3, struct csoc_crc_request)
#define CSOC_IOC_CRC_RESET      _IO  (CSOC_IOC_MAGIC, 4)

/* PWM control */
#define CSOC_IOC_PWM_CONFIG     _IOW (CSOC_IOC_MAGIC, 5, struct csoc_pwm_config)
#define CSOC_IOC_PWM_GET_CONFIG _IOR (CSOC_IOC_MAGIC, 6, struct csoc_pwm_config)

/* DMA engine */
#define CSOC_IOC_DMA_TRANSFER   _IOWR(CSOC_IOC_MAGIC, 7, struct csoc_dma_request)

/* Device info */
#define CSOC_IOC_GET_INFO       _IOR (CSOC_IOC_MAGIC, 8, struct csoc_dev_info)

/* Soft reset */
#define CSOC_IOC_SOFT_RESET     _IO  (CSOC_IOC_MAGIC, 9)

#define CSOC_IOC_MAXNR          9

#endif /* _CUSTOM_SOC_IOCTL_H_ */
