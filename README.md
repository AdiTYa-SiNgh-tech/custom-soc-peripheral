# Custom SoC Peripheral — Linux Driver Project

A complete Linux kernel device driver for a custom SoC peripheral, written entirely in C.
Emulates real hardware (CRC32 accelerator, PWM generator, DMA engine) inside the kernel
module, making it fully testable on any Linux machine without physical hardware.

## Project Structure

```
custom-soc-peripheral/
├── Makefile                    # Top-level build
├── include/
│   ├── custom_soc_regs.h      # Register map (shared kernel/user)
│   └── custom_soc_ioctl.h     # ioctl commands (shared kernel/user)
├── kernel/
│   ├── Makefile               # Kernel module build
│   ├── custom_soc_drv.h       # Driver internal header
│   └── custom_soc_drv.c       # Kernel driver (main)
└── userspace/
    ├── Makefile               # Userspace build
    ├── libcustom_soc.h        # Library API header
    ├── libcustom_soc.c        # Library implementation
    └── test_app.c             # Test suite + benchmark
```

## Features

| Feature | Description |
|---------|-------------|
| **Character Device** | `/dev/csoc0` with read/write/ioctl |
| **CRC32 Engine** | IEEE 802.3 hardware-style CRC32 accelerator |
| **PWM Generator** | Configurable period/duty cycle with shadow registers |
| **DMA Engine** | Memory-to-memory copy with optional CRC passthrough |
| **sysfs Interface** | `/sys/class/csoc/csoc0/{version,status,scratch,stats}` |
| **Interrupt Simulation** | Kernel timer + workqueue based IRQ emulation |
| **ioctl API** | 9 commands for register, CRC, PWM, DMA, and info access |

## Quick Start

```bash
# 1. Build everything
make all

# 2. Load the kernel module
sudo insmod kernel/custom_soc_drv.ko

# 3. Verify device node was created
ls -la /dev/csoc0

# 4. Check sysfs
cat /sys/class/csoc/csoc0/version
cat /sys/class/csoc/csoc0/status

# 5. Run test suite
sudo ./userspace/test_app

# 6. Run specific test
sudo ./userspace/test_app crc
sudo ./userspace/test_app bench

# 7. Unload driver
sudo rmmod custom_soc_drv
```

## Register Map

| Offset | Name | Access | Description |
|--------|------|--------|-------------|
| 0x00 | CTRL | RW | Global enable, soft reset, CRC reset |
| 0x04 | STATUS | RO | Ready, CRC busy, PWM active, DMA busy |
| 0x08 | SCRATCH | RW | Loopback test register |
| 0x0C | CRC_DATA | WO | Write bytes to CRC engine |
| 0x10 | CRC_RESULT | RO | Current CRC32 result |
| 0x14 | CRC_SEED | RW | CRC seed (write reinitializes) |
| 0x18 | PWM_PERIOD | RW | PWM period in nanoseconds |
| 0x1C | PWM_DUTY | RW | PWM duty cycle in nanoseconds |
| 0x20 | PWM_CTRL | RW | PWM enable/invert |
| 0x24 | VERSION | RO | IP version (v1.0.0) |
| 0x28 | IRQ_STATUS | R/W1C | Interrupt status (write-1-to-clear) |
| 0x2C | IRQ_ENABLE | RW | Interrupt enable mask |
| 0x30 | BYTE_COUNT | RO | CRC bytes processed |
| 0x34-0x44 | DMA_* | RW/RO | DMA source, dest, length, control, status |

## ioctl Commands

| Command | Direction | Description |
|---------|-----------|-------------|
| `CSOC_IOC_REG_READ` | IOWR | Read a single register |
| `CSOC_IOC_REG_WRITE` | IOW | Write a single register |
| `CSOC_IOC_CRC_COMPUTE` | IOWR | Compute CRC32 on a buffer |
| `CSOC_IOC_CRC_RESET` | IO | Reset CRC engine state |
| `CSOC_IOC_PWM_CONFIG` | IOW | Configure PWM output |
| `CSOC_IOC_PWM_GET_CONFIG` | IOR | Read current PWM config |
| `CSOC_IOC_DMA_TRANSFER` | IOWR | Perform DMA mem-to-mem copy |
| `CSOC_IOC_GET_INFO` | IOR | Get device info + stats |
| `CSOC_IOC_SOFT_RESET` | IO | Reset all peripheral state |

## Key Concepts Demonstrated

- **Linux kernel module** lifecycle (`module_init`/`module_exit`)
- **Character device** registration (`cdev`, `file_operations`)
- **ioctl interface** design (`_IOW`, `_IOR`, `_IOWR`)
- **Memory-mapped I/O** register model (`spinlock`-protected)
- **sysfs attributes** (`DEVICE_ATTR_RO`, `DEVICE_ATTR_RW`)
- **Interrupt handling** simulation (kernel timers + workqueues)
- **User↔Kernel data transfer** (`copy_from_user`/`copy_to_user`)
- **Proper error handling** with `goto`-based cleanup
- **Concurrency** with `mutex` (process context) and `spinlock` (IRQ context)

## Requirements

- Linux kernel headers (`linux-headers-$(uname -r)`)
- GCC and Make
- Root access (for `insmod`/`rmmod`)

## License

GPL-2.0
