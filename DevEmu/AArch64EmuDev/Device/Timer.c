#include "Aarch64Emu/Device.h"
#include "Aarch64Emu/Log.h"
#include <stdlib.h>
#include <string.h>
#include <time.h>

static uint64_t timer_get_count_internal(timer_state_t *timer);

/*
 * Apple Timer 模拟
 *
 * macOS 使用 ARM 通用计时器 (CNTPCT_EL0) + Apple 专有时钟。
 * 基础频率: 24MHz (Apple Silicon 标准)
 *
 * MMIO 基址: 0x23B000000
 */

#define TIMER_BASE   0x23B000000ULL
#define TIMER_SIZE   0x1000
#define TIMER_FREQ   24000000ULL  /* 24MHz */

#define TIMER_REG_CNTPCT_LO  0x00
#define TIMER_REG_CNTPCT_HI  0x04
#define TIMER_REG_CNTFRQ     0x08
#define TIMER_REG_CVAL_LO    0x10
#define TIMER_REG_CVAL_HI    0x14
#define TIMER_REG_CTL        0x18

static uint64_t get_host_time_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

static uint64_t timer_mmio_read(void *opaque, phys_addr_t offset, unsigned size)
{
    timer_state_t *timer = (timer_state_t *)opaque;
    (void)size;

    uint64_t count = timer_get_count_internal(timer);

    switch (offset) {
    case TIMER_REG_CNTPCT_LO:
        return (uint32_t)(count & 0xFFFFFFFF);
    case TIMER_REG_CNTPCT_HI:
        return (uint32_t)(count >> 32);
    case TIMER_REG_CNTFRQ:
        return timer->frequency;
    case TIMER_REG_CVAL_LO:
        return (uint32_t)(timer->compare_val & 0xFFFFFFFF);
    case TIMER_REG_CVAL_HI:
        return (uint32_t)(timer->compare_val >> 32);
    case TIMER_REG_CTL:
        return timer->enabled ? 1 : 0;
    default:
        return 0;
    }
}

static void timer_mmio_write(void *opaque, phys_addr_t offset,
                             uint64_t val, unsigned size)
{
    timer_state_t *timer = (timer_state_t *)opaque;
    (void)size;

    switch (offset) {
    case TIMER_REG_CVAL_LO:
        timer->compare_val = (timer->compare_val & 0xFFFFFFFF00000000ULL) | (val & 0xFFFFFFFF);
        break;
    case TIMER_REG_CVAL_HI:
        timer->compare_val = (timer->compare_val & 0xFFFFFFFF) | (val << 32);
        break;
    case TIMER_REG_CTL:
        timer->enabled = (val & 1) != 0;
        timer->irq_pending = false;
        break;
    default:
        break;
    }
}

static uint64_t timer_get_count_internal(timer_state_t *timer)
{
    uint64_t host_ns = get_host_time_ns();
    return timer->base_count + (host_ns * timer->frequency / 1000000000ULL);
}

static rosetta_status_t timer_init_dev(void *dev) { (void)dev; return ROSETTA_OK; }
static void timer_reset(void *state)
{
    timer_state_t *t = (timer_state_t *)state;
    t->frequency = TIMER_FREQ;
    t->compare_val = 0;
    t->base_count = 0;
    t->enabled = false;
    t->irq_pending = false;
}
static void timer_destroy_dev(void *state) { free(state); }

static void timer_tick(void *state, uint64_t cycles)
{
    timer_state_t *timer = (timer_state_t *)state;
    (void)cycles;

    if (timer->enabled) {
        uint64_t count = timer_get_count_internal(timer);
        if (count >= timer->compare_val)
            timer->irq_pending = true;
    }
}

static const device_ops_t timer_ops = {
    .name    = "Apple Timer",
    .init    = timer_init_dev,
    .reset   = timer_reset,
    .destroy = timer_destroy_dev,
    .tick    = timer_tick,
};

rosetta_status_t apple_timer_create(device_t *dev, guest_memory_t *mem)
{
    timer_state_t *state = calloc(1, sizeof(timer_state_t));
    if (!state) return ROSETTA_ERR_NOMEM;

    state->frequency = TIMER_FREQ;

    dev->ops = &timer_ops;
    dev->base_addr = TIMER_BASE;
    dev->size = TIMER_SIZE;
    dev->state = state;

    return guest_memory_add_mmio(mem, TIMER_BASE, TIMER_SIZE,
                                 timer_mmio_read, timer_mmio_write, state,
                                 "Apple Timer");
}

uint64_t apple_timer_get_count(device_t *dev)
{
    return timer_get_count_internal((timer_state_t *)dev->state);
}
