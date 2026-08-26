/*
 * custom_soc_drv.c - Custom SoC Peripheral Linux Kernel Driver
 *
 * Implements a character device driver with emulated hardware:
 *   - CRC32 hardware accelerator engine
 *   - Configurable PWM generator
 *   - Simple DMA engine (memory-to-memory copy)
 *   - Interrupt simulation via kernel timers
 *   - sysfs attributes for device status
 *
 * SPDX-License-Identifier: GPL-2.0
 */

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/slab.h>
#include <linux/uaccess.h>
#include <linux/mutex.h>
#include <linux/spinlock.h>
#include <linux/timer.h>
#include <linux/workqueue.h>
#include <linux/ktime.h>
#include <linux/atomic.h>

#include "../include/custom_soc_regs.h"
#include "../include/custom_soc_ioctl.h"

#define DRIVER_NAME     "custom_soc"
#define CLASS_NAME      "csoc"
#define DEVICE_NAME     "csoc0"
#define CRC32_POLY      0xEDB88320U
#define MAX_DMA_SIZE    (1024 * 1024)

/* ================================================================
 *  Device context
 * ================================================================ */
struct csoc_device {
    struct cdev     cdev;
    struct device   *dev;
    dev_t           devt;
    u32             regs[CSOC_REG_SPACE_SIZE / 4];
    u32             crc_accum;
    u32             byte_count;
    struct mutex    lock;
    spinlock_t      hw_lock;
    struct work_struct irq_work;
    struct timer_list  irq_timer;
    ktime_t         load_time;
    atomic_t        open_count;
    atomic_t        irq_count;
    atomic_t        crc_ops;
    atomic_t        dma_ops;
};

static struct csoc_device *csoc_dev;
static struct class *csoc_class;
static dev_t csoc_devt;

/* ================================================================
 *  CRC32 Engine (IEEE 802.3 polynomial, byte-at-a-time)
 * ================================================================ */
static u32 csoc_crc32_byte(u32 crc, u8 byte)
{
    int i;
    crc ^= byte;
    for (i = 0; i < 8; i++)
        crc = (crc >> 1) ^ ((crc & 1) ? CRC32_POLY : 0);
    return crc;
}

static u32 csoc_crc32_buf(u32 seed, const u8 *buf, size_t len)
{
    size_t i;
    u32 crc = seed;
    for (i = 0; i < len; i++)
        crc = csoc_crc32_byte(crc, buf[i]);
    return crc;
}

/* ================================================================
 *  Emulated Register Access
 * ================================================================ */
static u32 csoc_reg_read(struct csoc_device *d, u32 off)
{
    unsigned long flags;
    u32 val;

    if (off >= CSOC_REG_SPACE_SIZE)
        return 0xDEADBEEF;

    spin_lock_irqsave(&d->hw_lock, flags);

    switch (off) {
    case CSOC_REG_STATUS:
        val = CSOC_STATUS_READY;
        if (d->regs[CSOC_REG_PWM_CTRL / 4] & CSOC_PWM_CTRL_ENABLE)
            val |= CSOC_STATUS_PWM_ACTIVE;
        break;
    case CSOC_REG_CRC_RESULT:
        val = ~d->crc_accum;
        break;
    case CSOC_REG_VERSION:
        val = CSOC_VERSION_VALUE;
        break;
    case CSOC_REG_BYTE_COUNT:
        val = d->byte_count;
        break;
    default:
        val = d->regs[off / 4];
        break;
    }

    spin_unlock_irqrestore(&d->hw_lock, flags);
    return val;
}

static void csoc_reg_write(struct csoc_device *d, u32 off, u32 val)
{
    unsigned long flags;

    if (off >= CSOC_REG_SPACE_SIZE)
        return;

    spin_lock_irqsave(&d->hw_lock, flags);

    switch (off) {
    case CSOC_REG_CTRL:
        d->regs[off / 4] = val;
        if (val & CSOC_CTRL_SOFT_RESET) {
            memset(d->regs, 0, sizeof(d->regs));
            d->crc_accum = 0xFFFFFFFF;
            d->byte_count = 0;
        }
        if (val & CSOC_CTRL_CRC_RESET) {
            d->crc_accum = 0xFFFFFFFF;
            d->byte_count = 0;
        }
        break;
    case CSOC_REG_CRC_DATA:
        d->crc_accum = csoc_crc32_byte(d->crc_accum, (u8)(val & 0xFF));
        d->byte_count++;
        break;
    case CSOC_REG_CRC_SEED:
        d->regs[off / 4] = val;
        d->crc_accum = val;
        d->byte_count = 0;
        break;
    case CSOC_REG_IRQ_STATUS:
        /* Write-1-to-clear */
        d->regs[off / 4] &= ~val;
        break;
    case CSOC_REG_STATUS:
    case CSOC_REG_CRC_RESULT:
    case CSOC_REG_VERSION:
    case CSOC_REG_BYTE_COUNT:
    case CSOC_REG_DMA_STATUS:
        /* Read-only registers: ignore writes */
        break;
    default:
        d->regs[off / 4] = val;
        break;
    }

    spin_unlock_irqrestore(&d->hw_lock, flags);
}

static void csoc_hw_reset(struct csoc_device *d)
{
    unsigned long flags;

    spin_lock_irqsave(&d->hw_lock, flags);
    memset(d->regs, 0, sizeof(d->regs));
    d->crc_accum = 0xFFFFFFFF;
    d->byte_count = 0;
    spin_unlock_irqrestore(&d->hw_lock, flags);

    atomic_set(&d->irq_count, 0);
    atomic_set(&d->crc_ops, 0);
    atomic_set(&d->dma_ops, 0);
}

/* ================================================================
 *  CRC32 ioctl handler
 * ================================================================ */
static int csoc_do_crc(struct csoc_device *d, struct csoc_crc_request __user *ureq)
{
    struct csoc_crc_request req;
    u8 *kbuf;
    u32 crc;

    if (copy_from_user(&req, ureq, sizeof(req)))
        return -EFAULT;

    if (req.length == 0 || req.length > MAX_DMA_SIZE)
        return -EINVAL;

    kbuf = kmalloc(req.length, GFP_KERNEL);
    if (!kbuf)
        return -ENOMEM;

    if (copy_from_user(kbuf, (void __user *)(unsigned long)req.data, req.length)) {
        kfree(kbuf);
        return -EFAULT;
    }

    crc = csoc_crc32_buf(req.seed, kbuf, req.length);
    req.result = ~crc;  /* Final inversion */
    kfree(kbuf);

    /* Update hardware state */
    d->crc_accum = crc;
    d->byte_count += req.length;
    atomic_inc(&d->crc_ops);

    /* Set IRQ flag */
    d->regs[CSOC_REG_IRQ_STATUS / 4] |= CSOC_IRQ_CRC_DONE;

    if (copy_to_user(ureq, &req, sizeof(req)))
        return -EFAULT;

    return 0;
}

/* ================================================================
 *  PWM ioctl handlers
 * ================================================================ */
static int csoc_pwm_set(struct csoc_device *d, struct csoc_pwm_config __user *ucfg)
{
    struct csoc_pwm_config cfg;

    if (copy_from_user(&cfg, ucfg, sizeof(cfg)))
        return -EFAULT;

    csoc_reg_write(d, CSOC_REG_PWM_PERIOD, cfg.period_ns);
    csoc_reg_write(d, CSOC_REG_PWM_DUTY, cfg.duty_ns);

    {
        u32 ctrl = 0;
        if (cfg.enable)  ctrl |= CSOC_PWM_CTRL_ENABLE;
        if (cfg.invert)  ctrl |= CSOC_PWM_CTRL_INVERT;
        csoc_reg_write(d, CSOC_REG_PWM_CTRL, ctrl);
    }

    dev_info(d->dev, "PWM configured: period=%u duty=%u enable=%u\n",
             cfg.period_ns, cfg.duty_ns, cfg.enable);
    return 0;
}

static int csoc_pwm_get(struct csoc_device *d, struct csoc_pwm_config __user *ucfg)
{
    struct csoc_pwm_config cfg;
    u32 ctrl;

    cfg.period_ns = csoc_reg_read(d, CSOC_REG_PWM_PERIOD);
    cfg.duty_ns   = csoc_reg_read(d, CSOC_REG_PWM_DUTY);
    ctrl = csoc_reg_read(d, CSOC_REG_PWM_CTRL);
    cfg.enable = !!(ctrl & CSOC_PWM_CTRL_ENABLE);
    cfg.invert = !!(ctrl & CSOC_PWM_CTRL_INVERT);

    if (copy_to_user(ucfg, &cfg, sizeof(cfg)))
        return -EFAULT;
    return 0;
}

/* ================================================================
 *  DMA ioctl handler (emulated mem-to-mem copy)
 * ================================================================ */
static int csoc_do_dma(struct csoc_device *d, struct csoc_dma_request __user *ureq)
{
    struct csoc_dma_request req;
    u8 *kbuf;

    if (copy_from_user(&req, ureq, sizeof(req)))
        return -EFAULT;

    if (req.length == 0 || req.length > MAX_DMA_SIZE)
        return -EINVAL;

    kbuf = kmalloc(req.length, GFP_KERNEL);
    if (!kbuf)
        return -ENOMEM;

    /* Copy from user source buffer */
    if (copy_from_user(kbuf, (void __user *)(unsigned long)req.src_addr, req.length)) {
        kfree(kbuf);
        return -EFAULT;
    }

    /* Optional CRC on the data */
    if (req.crc_mode) {
        u32 crc = csoc_crc32_buf(0xFFFFFFFF, kbuf, req.length);
        req.crc_result = ~crc;
    }

    /* Copy to user destination buffer */
    if (copy_to_user((void __user *)(unsigned long)req.dst_addr, kbuf, req.length)) {
        kfree(kbuf);
        return -EFAULT;
    }

    kfree(kbuf);
    req.status = CSOC_DMA_STATUS_DONE;
    atomic_inc(&d->dma_ops);
    d->regs[CSOC_REG_IRQ_STATUS / 4] |= CSOC_IRQ_DMA_DONE;

    if (copy_to_user(ureq, &req, sizeof(req)))
        return -EFAULT;
    return 0;
}

/* ================================================================
 *  Interrupt simulation (timer + workqueue)
 * ================================================================ */
static void csoc_irq_work_handler(struct work_struct *work)
{
    struct csoc_device *d = container_of(work, struct csoc_device, irq_work);
    u32 status, enabled;

    status  = d->regs[CSOC_REG_IRQ_STATUS / 4];
    enabled = d->regs[CSOC_REG_IRQ_ENABLE / 4];

    if (status & enabled) {
        atomic_inc(&d->irq_count);
        dev_dbg(d->dev, "IRQ: status=0x%08x enabled=0x%08x\n", status, enabled);
    }
}

static void csoc_irq_timer_cb(struct timer_list *t)
{
    struct csoc_device *d = from_timer(d, t, irq_timer);

    schedule_work(&d->irq_work);
    mod_timer(&d->irq_timer, jiffies + msecs_to_jiffies(100));
}

/* ================================================================
 *  File operations
 * ================================================================ */
static int csoc_open(struct inode *inode, struct file *filp)
{
    filp->private_data = csoc_dev;
    atomic_inc(&csoc_dev->open_count);
    dev_info(csoc_dev->dev, "Device opened (count=%d)\n",
             atomic_read(&csoc_dev->open_count));
    return 0;
}

static int csoc_release(struct inode *inode, struct file *filp)
{
    struct csoc_device *d = filp->private_data;
    atomic_dec(&d->open_count);
    dev_info(d->dev, "Device closed (count=%d)\n",
             atomic_read(&d->open_count));
    return 0;
}

/* read(): read register space sequentially */
static ssize_t csoc_read(struct file *filp, char __user *buf,
                          size_t count, loff_t *off)
{
    struct csoc_device *d = filp->private_data;
    u32 val;
    size_t bytes_read = 0;

    if (*off >= CSOC_REG_SPACE_SIZE)
        return 0;
    if (*off + count > CSOC_REG_SPACE_SIZE)
        count = CSOC_REG_SPACE_SIZE - *off;

    mutex_lock(&d->lock);
    while (bytes_read < count) {
        u32 aligned_off = (*off + bytes_read) & ~3U;
        val = csoc_reg_read(d, aligned_off);
        if (copy_to_user(buf + bytes_read, &val, sizeof(val))) {
            mutex_unlock(&d->lock);
            return -EFAULT;
        }
        bytes_read += sizeof(val);
    }
    mutex_unlock(&d->lock);

    *off += bytes_read;
    return bytes_read;
}

/* write(): write to register space sequentially */
static ssize_t csoc_write(struct file *filp, const char __user *buf,
                           size_t count, loff_t *off)
{
    struct csoc_device *d = filp->private_data;
    u32 val;
    size_t bytes_written = 0;

    if (*off >= CSOC_REG_SPACE_SIZE)
        return -ENOSPC;

    mutex_lock(&d->lock);
    while (bytes_written < count && (*off + bytes_written) < CSOC_REG_SPACE_SIZE) {
        if (copy_from_user(&val, buf + bytes_written, sizeof(val))) {
            mutex_unlock(&d->lock);
            return -EFAULT;
        }
        csoc_reg_write(d, (*off + bytes_written) & ~3U, val);
        bytes_written += sizeof(val);
    }
    mutex_unlock(&d->lock);

    *off += bytes_written;
    return bytes_written;
}

/* ioctl dispatcher */
static long csoc_ioctl(struct file *filp, unsigned int cmd, unsigned long arg)
{
    struct csoc_device *d = filp->private_data;
    struct csoc_reg_access ra;
    struct csoc_dev_info info;
    int ret = 0;

    if (_IOC_TYPE(cmd) != CSOC_IOC_MAGIC)
        return -ENOTTY;
    if (_IOC_NR(cmd) > CSOC_IOC_MAXNR)
        return -ENOTTY;

    mutex_lock(&d->lock);

    switch (cmd) {
    case CSOC_IOC_REG_READ:
        if (copy_from_user(&ra, (void __user *)arg, sizeof(ra))) {
            ret = -EFAULT; break;
        }
        ra.value = csoc_reg_read(d, ra.offset);
        if (copy_to_user((void __user *)arg, &ra, sizeof(ra)))
            ret = -EFAULT;
        break;

    case CSOC_IOC_REG_WRITE:
        if (copy_from_user(&ra, (void __user *)arg, sizeof(ra))) {
            ret = -EFAULT; break;
        }
        csoc_reg_write(d, ra.offset, ra.value);
        break;

    case CSOC_IOC_CRC_COMPUTE:
        ret = csoc_do_crc(d, (struct csoc_crc_request __user *)arg);
        break;

    case CSOC_IOC_CRC_RESET:
        csoc_reg_write(d, CSOC_REG_CRC_SEED, 0xFFFFFFFF);
        break;

    case CSOC_IOC_PWM_CONFIG:
        ret = csoc_pwm_set(d, (struct csoc_pwm_config __user *)arg);
        break;

    case CSOC_IOC_PWM_GET_CONFIG:
        ret = csoc_pwm_get(d, (struct csoc_pwm_config __user *)arg);
        break;

    case CSOC_IOC_DMA_TRANSFER:
        ret = csoc_do_dma(d, (struct csoc_dma_request __user *)arg);
        break;

    case CSOC_IOC_GET_INFO:
        info.version     = CSOC_VERSION_VALUE;
        info.irq_count   = atomic_read(&d->irq_count);
        info.crc_ops     = atomic_read(&d->crc_ops);
        info.dma_ops     = atomic_read(&d->dma_ops);
        info.uptime_secs = (u32)ktime_get_seconds() -
                           (u32)ktime_to_ns(d->load_time) / NSEC_PER_SEC;
        if (copy_to_user((void __user *)arg, &info, sizeof(info)))
            ret = -EFAULT;
        break;

    case CSOC_IOC_SOFT_RESET:
        csoc_hw_reset(d);
        dev_info(d->dev, "Soft reset performed\n");
        break;

    default:
        ret = -ENOTTY;
    }

    mutex_unlock(&d->lock);
    return ret;
}

static const struct file_operations csoc_fops = {
    .owner          = THIS_MODULE,
    .open           = csoc_open,
    .release        = csoc_release,
    .read           = csoc_read,
    .write          = csoc_write,
    .unlocked_ioctl = csoc_ioctl,
};

/* ================================================================
 *  sysfs attributes
 * ================================================================ */
static ssize_t version_show(struct device *dev, struct device_attribute *attr,
                             char *buf)
{
    return sysfs_emit(buf, "%d.%d.%d\n",
                      CSOC_VERSION_MAJOR, CSOC_VERSION_MINOR, CSOC_VERSION_PATCH);
}
static DEVICE_ATTR_RO(version);

static ssize_t status_show(struct device *dev, struct device_attribute *attr,
                            char *buf)
{
    u32 st = csoc_reg_read(csoc_dev, CSOC_REG_STATUS);
    return sysfs_emit(buf, "0x%08x\n", st);
}
static DEVICE_ATTR_RO(status);

static ssize_t crc_result_show(struct device *dev, struct device_attribute *attr,
                                char *buf)
{
    u32 crc = csoc_reg_read(csoc_dev, CSOC_REG_CRC_RESULT);
    return sysfs_emit(buf, "0x%08x\n", crc);
}
static DEVICE_ATTR_RO(crc_result);

static ssize_t scratch_show(struct device *dev, struct device_attribute *attr,
                             char *buf)
{
    return sysfs_emit(buf, "0x%08x\n", csoc_reg_read(csoc_dev, CSOC_REG_SCRATCH));
}

static ssize_t scratch_store(struct device *dev, struct device_attribute *attr,
                              const char *buf, size_t count)
{
    u32 val;
    if (kstrtou32(buf, 0, &val))
        return -EINVAL;
    csoc_reg_write(csoc_dev, CSOC_REG_SCRATCH, val);
    return count;
}
static DEVICE_ATTR_RW(scratch);

static ssize_t stats_show(struct device *dev, struct device_attribute *attr,
                           char *buf)
{
    return sysfs_emit(buf, "irqs=%d crc_ops=%d dma_ops=%d opens=%d\n",
                      atomic_read(&csoc_dev->irq_count),
                      atomic_read(&csoc_dev->crc_ops),
                      atomic_read(&csoc_dev->dma_ops),
                      atomic_read(&csoc_dev->open_count));
}
static DEVICE_ATTR_RO(stats);

static struct attribute *csoc_attrs[] = {
    &dev_attr_version.attr,
    &dev_attr_status.attr,
    &dev_attr_crc_result.attr,
    &dev_attr_scratch.attr,
    &dev_attr_stats.attr,
    NULL,
};
ATTRIBUTE_GROUPS(csoc);

/* ================================================================
 *  Module init / exit
 * ================================================================ */
static int __init csoc_init(void)
{
    int ret;

    /* Allocate device context */
    csoc_dev = kzalloc(sizeof(*csoc_dev), GFP_KERNEL);
    if (!csoc_dev)
        return -ENOMEM;

    /* Register character device region */
    ret = alloc_chrdev_region(&csoc_devt, 0, 1, DRIVER_NAME);
    if (ret < 0) {
        pr_err("csoc: failed to alloc chrdev region\n");
        goto err_free;
    }
    csoc_dev->devt = csoc_devt;

    /* Create device class */
    csoc_class = class_create(CLASS_NAME);
    if (IS_ERR(csoc_class)) {
        ret = PTR_ERR(csoc_class);
        goto err_unreg;
    }

    /* Initialize cdev */
    cdev_init(&csoc_dev->cdev, &csoc_fops);
    csoc_dev->cdev.owner = THIS_MODULE;
    ret = cdev_add(&csoc_dev->cdev, csoc_devt, 1);
    if (ret < 0)
        goto err_class;

    /* Create device node */
    csoc_dev->dev = device_create_with_groups(csoc_class, NULL, csoc_devt,
                                               csoc_dev, csoc_groups,
                                               DEVICE_NAME);
    if (IS_ERR(csoc_dev->dev)) {
        ret = PTR_ERR(csoc_dev->dev);
        goto err_cdev;
    }

    /* Initialize synchronization */
    mutex_init(&csoc_dev->lock);
    spin_lock_init(&csoc_dev->hw_lock);

    /* Initialize hardware state */
    csoc_hw_reset(csoc_dev);
    csoc_dev->load_time = ktime_get();
    atomic_set(&csoc_dev->open_count, 0);

    /* Setup interrupt simulation */
    INIT_WORK(&csoc_dev->irq_work, csoc_irq_work_handler);
    timer_setup(&csoc_dev->irq_timer, csoc_irq_timer_cb, 0);
    mod_timer(&csoc_dev->irq_timer, jiffies + msecs_to_jiffies(100));

    pr_info("csoc: Custom SoC Peripheral driver loaded (major=%d)\n",
            MAJOR(csoc_devt));
    return 0;

err_cdev:
    cdev_del(&csoc_dev->cdev);
err_class:
    class_destroy(csoc_class);
err_unreg:
    unregister_chrdev_region(csoc_devt, 1);
err_free:
    kfree(csoc_dev);
    return ret;
}

static void __exit csoc_exit(void)
{
    del_timer_sync(&csoc_dev->irq_timer);
    cancel_work_sync(&csoc_dev->irq_work);
    device_destroy(csoc_class, csoc_devt);
    cdev_del(&csoc_dev->cdev);
    class_destroy(csoc_class);
    unregister_chrdev_region(csoc_devt, 1);
    kfree(csoc_dev);
    pr_info("csoc: driver unloaded\n");
}

module_init(csoc_init);
module_exit(csoc_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Custom SoC Project");
MODULE_DESCRIPTION("Custom SoC Peripheral Driver with CRC32, PWM, DMA");
MODULE_VERSION("1.0.0");
