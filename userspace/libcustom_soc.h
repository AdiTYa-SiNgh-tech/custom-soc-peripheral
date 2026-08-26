/*
 * libcustom_soc.h - Userspace Library for Custom SoC Peripheral
 *
 * Provides a clean C API for interacting with the kernel driver
 * via ioctl and sysfs interfaces.
 *
 * SPDX-License-Identifier: GPL-2.0
 */

#ifndef _LIBCUSTOM_SOC_H_
#define _LIBCUSTOM_SOC_H_

#include <stdint.h>
#include <stdbool.h>

#define CSOC_DEV_PATH   "/dev/csoc0"
#define CSOC_SYS_PATH   "/sys/class/csoc/csoc0"

/* Opaque handle */
typedef struct csoc_handle {
    int fd;
} csoc_handle_t;

/* ---- Lifecycle ---- */
int  csoc_open(csoc_handle_t *h);
void csoc_close(csoc_handle_t *h);

/* ---- Register access ---- */
int csoc_reg_read(csoc_handle_t *h, uint32_t offset, uint32_t *value);
int csoc_reg_write(csoc_handle_t *h, uint32_t offset, uint32_t value);

/* ---- CRC32 engine ---- */
int csoc_crc32(csoc_handle_t *h, const void *data, uint32_t len,
               uint32_t seed, uint32_t *result);
int csoc_crc32_reset(csoc_handle_t *h);

/* ---- PWM control ---- */
int csoc_pwm_set(csoc_handle_t *h, uint32_t period_ns, uint32_t duty_ns,
                 bool enable, bool invert);
int csoc_pwm_get(csoc_handle_t *h, uint32_t *period_ns, uint32_t *duty_ns,
                 bool *enable, bool *invert);

/* ---- DMA transfer ---- */
int csoc_dma_copy(csoc_handle_t *h, void *dst, const void *src, uint32_t len);
int csoc_dma_copy_crc(csoc_handle_t *h, void *dst, const void *src,
                      uint32_t len, uint32_t *crc_out);

/* ---- Device info ---- */
int csoc_get_version(csoc_handle_t *h, uint32_t *version);
int csoc_get_stats(csoc_handle_t *h, uint32_t *irqs, uint32_t *crc_ops,
                   uint32_t *dma_ops, uint32_t *uptime);

/* ---- Control ---- */
int csoc_soft_reset(csoc_handle_t *h);

/* ---- Scratch register (test) ---- */
int csoc_scratch_write(csoc_handle_t *h, uint32_t val);
int csoc_scratch_read(csoc_handle_t *h, uint32_t *val);

#endif /* _LIBCUSTOM_SOC_H_ */
