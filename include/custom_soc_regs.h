/*
 * custom_soc_regs.h - Register Map Definitions for Custom SoC Peripheral
 *
 * This header defines the memory-mapped register offsets and bit fields
 * for the custom SoC peripheral. Shared between kernel driver and
 * userspace library.
 *
 * SPDX-License-Identifier: GPL-2.0
 */

#ifndef _CUSTOM_SOC_REGS_H_
#define _CUSTOM_SOC_REGS_H_

/* ================================================================
 *  Register Offsets (byte-addressed, 32-bit aligned)
 * ================================================================ */

#define CSOC_REG_CTRL           0x00    /* [RW]   Control register          */
#define CSOC_REG_STATUS         0x04    /* [RO]   Status register           */
#define CSOC_REG_SCRATCH        0x08    /* [RW]   Scratch register (test)   */
#define CSOC_REG_CRC_DATA       0x0C    /* [WO]   CRC data input            */
#define CSOC_REG_CRC_RESULT     0x10    /* [RO]   CRC32 result              */
#define CSOC_REG_CRC_SEED       0x14    /* [RW]   CRC seed (write=reinit)   */
#define CSOC_REG_PWM_PERIOD     0x18    /* [RW]   PWM period (clk cycles)   */
#define CSOC_REG_PWM_DUTY       0x1C    /* [RW]   PWM duty  (clk cycles)    */
#define CSOC_REG_PWM_CTRL       0x20    /* [RW]   PWM control               */
#define CSOC_REG_VERSION        0x24    /* [RO]   IP core version            */
#define CSOC_REG_IRQ_STATUS     0x28    /* [R/W1C] Interrupt status          */
#define CSOC_REG_IRQ_ENABLE     0x2C    /* [RW]   Interrupt enable mask      */
#define CSOC_REG_BYTE_COUNT     0x30    /* [RO]   CRC bytes processed        */
#define CSOC_REG_DMA_SRC        0x34    /* [RW]   DMA source address         */
#define CSOC_REG_DMA_DST        0x38    /* [RW]   DMA destination address    */
#define CSOC_REG_DMA_LEN        0x3C    /* [RW]   DMA transfer length        */
#define CSOC_REG_DMA_CTRL       0x40    /* [RW]   DMA control register       */
#define CSOC_REG_DMA_STATUS     0x44    /* [RO]   DMA status register        */

#define CSOC_REG_SPACE_SIZE     0x48    /* Total register space size         */

/* ================================================================
 *  CTRL register bit definitions (offset 0x00)
 * ================================================================ */

#define CSOC_CTRL_ENABLE        (1U << 0)   /* Global peripheral enable     */
#define CSOC_CTRL_SOFT_RESET    (1U << 1)   /* Software reset (self-clear)  */
#define CSOC_CTRL_CRC_RESET     (1U << 2)   /* Reset CRC engine             */
#define CSOC_CTRL_LOOPBACK      (1U << 3)   /* Enable loopback mode         */

/* ================================================================
 *  STATUS register bit definitions (offset 0x04)
 * ================================================================ */

#define CSOC_STATUS_READY       (1U << 0)   /* Peripheral ready             */
#define CSOC_STATUS_CRC_BUSY    (1U << 1)   /* CRC engine busy              */
#define CSOC_STATUS_PWM_ACTIVE  (1U << 2)   /* PWM output active            */
#define CSOC_STATUS_DMA_BUSY    (1U << 3)   /* DMA transfer in progress     */
#define CSOC_STATUS_IRQ_PENDING (1U << 4)   /* Interrupt pending            */

/* ================================================================
 *  PWM_CTRL register bit definitions (offset 0x20)
 * ================================================================ */

#define CSOC_PWM_CTRL_ENABLE    (1U << 0)   /* PWM output enable            */
#define CSOC_PWM_CTRL_INVERT    (1U << 1)   /* Invert PWM output            */

/* ================================================================
 *  IRQ status/enable bit definitions (offsets 0x28, 0x2C)
 * ================================================================ */

#define CSOC_IRQ_CRC_DONE      (1U << 0)   /* CRC computation complete     */
#define CSOC_IRQ_DMA_DONE      (1U << 1)   /* DMA transfer complete        */
#define CSOC_IRQ_PWM_CYCLE     (1U << 2)   /* PWM cycle complete           */
#define CSOC_IRQ_ERROR         (1U << 3)   /* Error condition              */

/* ================================================================
 *  DMA_CTRL register bit definitions (offset 0x40)
 * ================================================================ */

#define CSOC_DMA_CTRL_START    (1U << 0)   /* Start DMA transfer           */
#define CSOC_DMA_CTRL_MEM2MEM  (0U << 1)   /* Memory-to-memory mode        */
#define CSOC_DMA_CTRL_CRC_MODE (1U << 1)   /* Feed data through CRC engine */

/* ================================================================
 *  DMA_STATUS register bit definitions (offset 0x44)
 * ================================================================ */

#define CSOC_DMA_STATUS_IDLE    (0U)
#define CSOC_DMA_STATUS_RUNNING (1U)
#define CSOC_DMA_STATUS_DONE    (2U)
#define CSOC_DMA_STATUS_ERROR   (3U)

/* ================================================================
 *  VERSION register value (offset 0x24)
 * ================================================================ */

#define CSOC_VERSION_MAJOR      1
#define CSOC_VERSION_MINOR      0
#define CSOC_VERSION_PATCH      0
#define CSOC_VERSION_VALUE      ((CSOC_VERSION_MAJOR << 16) | \
                                 (CSOC_VERSION_MINOR <<  8) | \
                                 (CSOC_VERSION_PATCH))

#endif /* _CUSTOM_SOC_REGS_H_ */
