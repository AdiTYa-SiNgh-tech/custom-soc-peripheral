/*
 * test_app.c - Test Application for Custom SoC Peripheral Driver
 *
 * Exercises all driver features: register access, CRC32, PWM, DMA.
 * Run after loading the kernel module with: sudo insmod custom_soc_drv.ko
 *
 * Usage: ./test_app [test_name]
 *   (no args)   - run all tests
 *   scratch     - scratch register loopback
 *   crc         - CRC32 computation
 *   pwm         - PWM configuration
 *   dma         - DMA memory copy
 *   bench       - CRC32 benchmark
 *
 * SPDX-License-Identifier: GPL-2.0
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <errno.h>

#include "libcustom_soc.h"

#define TEST_PASS  "\033[32m[PASS]\033[0m"
#define TEST_FAIL  "\033[31m[FAIL]\033[0m"
#define TEST_INFO  "\033[36m[INFO]\033[0m"

static int tests_run    = 0;
static int tests_passed = 0;

#define ASSERT_EQ(msg, got, expect) do {                        \
    tests_run++;                                                \
    if ((got) == (expect)) {                                    \
        printf("  %s %s (0x%x)\n", TEST_PASS, msg, (unsigned)(got)); \
        tests_passed++;                                         \
    } else {                                                    \
        printf("  %s %s (got=0x%x expect=0x%x)\n",             \
               TEST_FAIL, msg, (unsigned)(got), (unsigned)(expect)); \
    }                                                           \
} while (0)

#define ASSERT_OK(msg, ret) do {                                \
    tests_run++;                                                \
    if ((ret) == 0) {                                           \
        printf("  %s %s\n", TEST_PASS, msg);                   \
        tests_passed++;                                         \
    } else {                                                    \
        printf("  %s %s (err=%d)\n", TEST_FAIL, msg, (ret));   \
    }                                                           \
} while (0)

/* ================================================================
 *  Test: Scratch register loopback
 * ================================================================ */
static void test_scratch(csoc_handle_t *h)
{
    uint32_t val;
    int ret;

    printf("\n--- Test: Scratch Register Loopback ---\n");

    /* Write and read back several patterns */
    uint32_t patterns[] = {0xDEADBEEF, 0x12345678, 0xA5A5A5A5, 0x00000000, 0xFFFFFFFF};
    int i;

    for (i = 0; i < 5; i++) {
        ret = csoc_scratch_write(h, patterns[i]);
        ASSERT_OK("scratch write", ret);

        ret = csoc_scratch_read(h, &val);
        ASSERT_OK("scratch read", ret);
        ASSERT_EQ("scratch loopback", val, patterns[i]);
    }
}

/* ================================================================
 *  Test: CRC32 computation
 * ================================================================ */
static void test_crc32(csoc_handle_t *h)
{
    uint32_t crc;
    int ret;

    printf("\n--- Test: CRC32 Engine ---\n");

    /* Known test vector: CRC32("123456789") = 0xCBF43926 */
    const char *test_str = "123456789";
    ret = csoc_crc32(h, test_str, 9, 0xFFFFFFFF, &crc);
    ASSERT_OK("crc32 compute", ret);
    ASSERT_EQ("crc32(\"123456789\")", crc, 0xCBF43926);

    /* Empty-ish: single byte */
    uint8_t byte = 0x00;
    ret = csoc_crc32(h, &byte, 1, 0xFFFFFFFF, &crc);
    ASSERT_OK("crc32 single byte", ret);
    ASSERT_EQ("crc32(0x00)", crc, 0xD202EF8D);

    /* Reset CRC engine */
    ret = csoc_crc32_reset(h);
    ASSERT_OK("crc32 reset", ret);
}

/* ================================================================
 *  Test: PWM configuration
 * ================================================================ */
static void test_pwm(csoc_handle_t *h)
{
    uint32_t period, duty;
    bool enable, invert;
    int ret;

    printf("\n--- Test: PWM Configuration ---\n");

    /* Configure 1kHz PWM with 50%% duty */
    ret = csoc_pwm_set(h, 1000000, 500000, true, false);
    ASSERT_OK("pwm set 1kHz/50%%", ret);

    /* Read back */
    ret = csoc_pwm_get(h, &period, &duty, &enable, &invert);
    ASSERT_OK("pwm get", ret);
    ASSERT_EQ("pwm period", period, 1000000);
    ASSERT_EQ("pwm duty", duty, 500000);

    /* Disable */
    ret = csoc_pwm_set(h, 0, 0, false, false);
    ASSERT_OK("pwm disable", ret);
}

/* ================================================================
 *  Test: DMA transfer
 * ================================================================ */
static void test_dma(csoc_handle_t *h)
{
    int ret;

    printf("\n--- Test: DMA Transfer ---\n");

    /* Small transfer */
    char src[256], dst[256];
    int i;

    for (i = 0; i < 256; i++)
        src[i] = (char)(i & 0xFF);
    memset(dst, 0, 256);

    ret = csoc_dma_copy(h, dst, src, 256);
    ASSERT_OK("dma copy 256 bytes", ret);

    int match = (memcmp(src, dst, 256) == 0);
    tests_run++;
    if (match) {
        printf("  %s dma data verify\n", TEST_PASS);
        tests_passed++;
    } else {
        printf("  %s dma data mismatch\n", TEST_FAIL);
    }

    /* DMA with CRC */
    uint32_t crc;
    memset(dst, 0, 256);
    ret = csoc_dma_copy_crc(h, dst, src, 256, &crc);
    ASSERT_OK("dma copy+crc", ret);
    printf("  %s DMA CRC32 = 0x%08x\n", TEST_INFO, crc);
}

/* ================================================================
 *  Test: CRC32 benchmark
 * ================================================================ */
static void test_benchmark(csoc_handle_t *h)
{
    printf("\n--- Benchmark: CRC32 Throughput ---\n");

    size_t sizes[] = {1024, 4096, 65536, 262144};
    int s;

    for (s = 0; s < 4; s++) {
        size_t sz = sizes[s];
        uint8_t *buf = malloc(sz);
        if (!buf) {
            printf("  %s malloc(%zu) failed\n", TEST_FAIL, sz);
            continue;
        }
        memset(buf, 0xAB, sz);

        struct timespec t1, t2;
        uint32_t crc;
        int iters = 100;
        int i;

        clock_gettime(CLOCK_MONOTONIC, &t1);
        for (i = 0; i < iters; i++)
            csoc_crc32(h, buf, (uint32_t)sz, 0xFFFFFFFF, &crc);
        clock_gettime(CLOCK_MONOTONIC, &t2);

        double elapsed = (t2.tv_sec - t1.tv_sec) +
                         (t2.tv_nsec - t1.tv_nsec) / 1e9;
        double mbps = ((double)sz * iters) / (elapsed * 1024 * 1024);

        printf("  %s %6zuB x %d iters: %.2f MB/s (crc=0x%08x)\n",
               TEST_INFO, sz, iters, mbps, crc);
        free(buf);
    }
}

/* ================================================================
 *  Test: Device info
 * ================================================================ */
static void test_info(csoc_handle_t *h)
{
    uint32_t ver, irqs, cops, dops, up;
    int ret;

    printf("\n--- Test: Device Info ---\n");

    ret = csoc_get_version(h, &ver);
    ASSERT_OK("get version", ret);
    printf("  %s Version: %d.%d.%d\n", TEST_INFO,
           (ver >> 16) & 0xFF, (ver >> 8) & 0xFF, ver & 0xFF);

    ret = csoc_get_stats(h, &irqs, &cops, &dops, &up);
    ASSERT_OK("get stats", ret);
    printf("  %s IRQs=%u CRC_ops=%u DMA_ops=%u uptime=%us\n",
           TEST_INFO, irqs, cops, dops, up);
}

/* ================================================================
 *  Main
 * ================================================================ */
int main(int argc, char *argv[])
{
    csoc_handle_t h;
    int ret;
    const char *test = (argc > 1) ? argv[1] : "all";

    printf("===========================================\n");
    printf("  Custom SoC Peripheral - Test Suite\n");
    printf("===========================================\n");

    ret = csoc_open(&h);
    if (ret != 0) {
        fprintf(stderr, "Failed to open device. Is the driver loaded?\n");
        fprintf(stderr, "  Try: sudo insmod custom_soc_drv.ko\n");
        return 1;
    }

    /* Reset device before tests */
    csoc_soft_reset(&h);

    if (strcmp(test, "all") == 0 || strcmp(test, "info") == 0)
        test_info(&h);
    if (strcmp(test, "all") == 0 || strcmp(test, "scratch") == 0)
        test_scratch(&h);
    if (strcmp(test, "all") == 0 || strcmp(test, "crc") == 0)
        test_crc32(&h);
    if (strcmp(test, "all") == 0 || strcmp(test, "pwm") == 0)
        test_pwm(&h);
    if (strcmp(test, "all") == 0 || strcmp(test, "dma") == 0)
        test_dma(&h);
    if (strcmp(test, "all") == 0 || strcmp(test, "bench") == 0)
        test_benchmark(&h);

    printf("\n===========================================\n");
    printf("  Results: %d / %d tests passed\n", tests_passed, tests_run);
    printf("===========================================\n");

    csoc_close(&h);
    return (tests_passed == tests_run) ? 0 : 1;
}
