/*
 * libcustom_soc.c - Userspace Library Implementation
 *
 * Wraps ioctl calls to provide a clean C API for the custom SoC
 * peripheral kernel driver.
 *
 * SPDX-License-Identifier: GPL-2.0
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <sys/ioctl.h>

#include "libcustom_soc.h"
#include "../include/custom_soc_regs.h"
#include "../include/custom_soc_ioctl.h"

/* ================================================================
 *  Lifecycle
 * ================================================================ */

int csoc_open(csoc_handle_t *h)
{
    if (!h)
        return -EINVAL;

    h->fd = open(CSOC_DEV_PATH, O_RDWR);
    if (h->fd < 0) {
        perror("csoc_open: failed to open " CSOC_DEV_PATH);
        return -errno;
    }
    return 0;
}

void csoc_close(csoc_handle_t *h)
{
    if (h && h->fd >= 0) {
        close(h->fd);
        h->fd = -1;
    }
}

/* ================================================================
 *  Register access
 * ================================================================ */

int csoc_reg_read(csoc_handle_t *h, uint32_t offset, uint32_t *value)
{
    struct csoc_reg_access ra;
    int ret;

    if (!h || h->fd < 0 || !value)
        return -EINVAL;

    ra.offset = offset;
    ra.value  = 0;

    ret = ioctl(h->fd, CSOC_IOC_REG_READ, &ra);
    if (ret < 0)
        return -errno;

    *value = ra.value;
    return 0;
}

int csoc_reg_write(csoc_handle_t *h, uint32_t offset, uint32_t value)
{
    struct csoc_reg_access ra;

    if (!h || h->fd < 0)
        return -EINVAL;

    ra.offset = offset;
    ra.value  = value;

    if (ioctl(h->fd, CSOC_IOC_REG_WRITE, &ra) < 0)
        return -errno;
    return 0;
}

/* ================================================================
 *  CRC32 engine
 * ================================================================ */

int csoc_crc32(csoc_handle_t *h, const void *data, uint32_t len,
               uint32_t seed, uint32_t *result)
{
    struct csoc_crc_request req;

    if (!h || h->fd < 0 || !data || !result || len == 0)
        return -EINVAL;

    req.data   = (uint32_t)(unsigned long)data;
    req.length = len;
    req.seed   = seed;
    req.result = 0;

    if (ioctl(h->fd, CSOC_IOC_CRC_COMPUTE, &req) < 0)
        return -errno;

    *result = req.result;
    return 0;
}

int csoc_crc32_reset(csoc_handle_t *h)
{
    if (!h || h->fd < 0)
        return -EINVAL;

    if (ioctl(h->fd, CSOC_IOC_CRC_RESET) < 0)
        return -errno;
    return 0;
}

/* ================================================================
 *  PWM control
 * ================================================================ */

int csoc_pwm_set(csoc_handle_t *h, uint32_t period_ns, uint32_t duty_ns,
                 bool enable, bool invert)
{
    struct csoc_pwm_config cfg;

    if (!h || h->fd < 0)
        return -EINVAL;

    cfg.period_ns = period_ns;
    cfg.duty_ns   = duty_ns;
    cfg.enable    = enable ? 1 : 0;
    cfg.invert    = invert ? 1 : 0;

    if (ioctl(h->fd, CSOC_IOC_PWM_CONFIG, &cfg) < 0)
        return -errno;
    return 0;
}

int csoc_pwm_get(csoc_handle_t *h, uint32_t *period_ns, uint32_t *duty_ns,
                 bool *enable, bool *invert)
{
    struct csoc_pwm_config cfg;

    if (!h || h->fd < 0)
        return -EINVAL;

    if (ioctl(h->fd, CSOC_IOC_PWM_GET_CONFIG, &cfg) < 0)
        return -errno;

    if (period_ns) *period_ns = cfg.period_ns;
    if (duty_ns)   *duty_ns   = cfg.duty_ns;
    if (enable)    *enable    = cfg.enable != 0;
    if (invert)    *invert    = cfg.invert != 0;
    return 0;
}

/* ================================================================
 *  DMA transfer
 * ================================================================ */

int csoc_dma_copy(csoc_handle_t *h, void *dst, const void *src, uint32_t len)
{
    struct csoc_dma_request req;

    if (!h || h->fd < 0 || !dst || !src || len == 0)
        return -EINVAL;

    req.src_addr   = (uint32_t)(unsigned long)src;
    req.dst_addr   = (uint32_t)(unsigned long)dst;
    req.length     = len;
    req.crc_mode   = 0;
    req.crc_result = 0;
    req.status     = 0;

    if (ioctl(h->fd, CSOC_IOC_DMA_TRANSFER, &req) < 0)
        return -errno;
    return 0;
}

int csoc_dma_copy_crc(csoc_handle_t *h, void *dst, const void *src,
                      uint32_t len, uint32_t *crc_out)
{
    struct csoc_dma_request req;

    if (!h || h->fd < 0 || !dst || !src || len == 0 || !crc_out)
        return -EINVAL;

    req.src_addr   = (uint32_t)(unsigned long)src;
    req.dst_addr   = (uint32_t)(unsigned long)dst;
    req.length     = len;
    req.crc_mode   = 1;
    req.crc_result = 0;
    req.status     = 0;

    if (ioctl(h->fd, CSOC_IOC_DMA_TRANSFER, &req) < 0)
        return -errno;

    *crc_out = req.crc_result;
    return 0;
}

/* ================================================================
 *  Device info
 * ================================================================ */

int csoc_get_version(csoc_handle_t *h, uint32_t *version)
{
    struct csoc_dev_info info;

    if (!h || h->fd < 0 || !version)
        return -EINVAL;

    if (ioctl(h->fd, CSOC_IOC_GET_INFO, &info) < 0)
        return -errno;

    *version = info.version;
    return 0;
}

int csoc_get_stats(csoc_handle_t *h, uint32_t *irqs, uint32_t *crc_ops,
                   uint32_t *dma_ops, uint32_t *uptime)
{
    struct csoc_dev_info info;

    if (!h || h->fd < 0)
        return -EINVAL;

    if (ioctl(h->fd, CSOC_IOC_GET_INFO, &info) < 0)
        return -errno;

    if (irqs)     *irqs     = info.irq_count;
    if (crc_ops)  *crc_ops  = info.crc_ops;
    if (dma_ops)  *dma_ops  = info.dma_ops;
    if (uptime)   *uptime   = info.uptime_secs;
    return 0;
}

/* ================================================================
 *  Control
 * ================================================================ */

int csoc_soft_reset(csoc_handle_t *h)
{
    if (!h || h->fd < 0)
        return -EINVAL;

    if (ioctl(h->fd, CSOC_IOC_SOFT_RESET) < 0)
        return -errno;
    return 0;
}

/* ================================================================
 *  Scratch register
 * ================================================================ */

int csoc_scratch_write(csoc_handle_t *h, uint32_t val)
{
    return csoc_reg_write(h, CSOC_REG_SCRATCH, val);
}

int csoc_scratch_read(csoc_handle_t *h, uint32_t *val)
{
    return csoc_reg_read(h, CSOC_REG_SCRATCH, val);
}
