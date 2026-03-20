#include "Aarch64Emu/Device.h"
#include "Aarch64Emu/Log.h"
#include <stdlib.h>
#include <string.h>

/*
 * Apple Interrupt Controller (AIC) 模拟
 *
 * AIC 是 Apple Silicon 专有的中断控制器，替代了标准 GIC。
 * macOS 内核通过 MMIO 访问 AIC 寄存器。
 *
 * 基地址: 0x23B100000 (典型 M1 地址)
 */

#define AIC_BASE          0x23B100000ULL
#define AIC_SIZE          0x10000

/* AIC 寄存器偏移 */
#define AIC_REG_INFO      0x0004
#define AIC_REG_WHOAMI    0x2000
#define AIC_REG_ACK       0x2004
#define AIC_REG_IPI_SET   0x2008
#define AIC_REG_IPI_CLR   0x200C
#define AIC_REG_MASK_SET  0x4000
#define AIC_REG_MASK_CLR  0x4080

static uint64_t aic_mmio_read(void *opaque, phys_addr_t offset, unsigned size)
{
    aic_state_t *aic = (aic_state_t *)opaque;
    (void)size;

    switch (offset) {
    case AIC_REG_INFO:
        return MAX_IRQS;
    case AIC_REG_WHOAMI:
        return 0;  /* CPU 0 */
    case AIC_REG_ACK:
        if (aic->irq_active) {
            uint32_t irq = aic->current_irq;
            aic->irq_active = false;
            return irq;
        }
        return 0xFFFF;  /* 无中断 */
    default:
        if (offset >= AIC_REG_MASK_SET && offset < AIC_REG_MASK_SET + 0x80) {
            uint32_t idx = (uint32_t)((offset - AIC_REG_MASK_SET) / 4);
            if (idx < MAX_IRQS / 32)
                return aic->irq_mask[idx];
        }
        LOG_DEBUG("AIC: read from offset 0x%lx", offset);
        return 0;
    }
}

static void aic_mmio_write(void *opaque, phys_addr_t offset,
                           uint64_t val, unsigned size)
{
    aic_state_t *aic = (aic_state_t *)opaque;
    (void)size;

    switch (offset) {
    case AIC_REG_ACK:
        aic->irq_active = false;
        break;
    case AIC_REG_IPI_SET:
        LOG_DEBUG("AIC: IPI set 0x%lx", val);
        break;
    case AIC_REG_IPI_CLR:
        LOG_DEBUG("AIC: IPI clear 0x%lx", val);
        break;
    default:
        if (offset >= AIC_REG_MASK_SET && offset < AIC_REG_MASK_SET + 0x80) {
            uint32_t idx = (uint32_t)((offset - AIC_REG_MASK_SET) / 4);
            if (idx < MAX_IRQS / 32)
                aic->irq_mask[idx] |= (uint32_t)val;
        } else if (offset >= AIC_REG_MASK_CLR && offset < AIC_REG_MASK_CLR + 0x80) {
            uint32_t idx = (uint32_t)((offset - AIC_REG_MASK_CLR) / 4);
            if (idx < MAX_IRQS / 32)
                aic->irq_mask[idx] &= ~(uint32_t)val;
        } else {
            LOG_DEBUG("AIC: write 0x%lx to offset 0x%lx", val, offset);
        }
    }
}

static rosetta_status_t aic_init_dev(void *dev) { (void)dev; return ROSETTA_OK; }
static void aic_reset(void *state) { memset(state, 0, sizeof(aic_state_t)); }
static void aic_destroy_dev(void *state) { free(state); }

static const device_ops_t aic_ops = {
    .name    = "Apple AIC",
    .init    = aic_init_dev,
    .reset   = aic_reset,
    .destroy = aic_destroy_dev,
    .tick    = NULL,
};

rosetta_status_t aic_create(device_t *dev, guest_memory_t *mem)
{
    aic_state_t *state = calloc(1, sizeof(aic_state_t));
    if (!state) return ROSETTA_ERR_NOMEM;

    dev->ops = &aic_ops;
    dev->base_addr = AIC_BASE;
    dev->size = AIC_SIZE;
    dev->state = state;

    return guest_memory_add_mmio(mem, AIC_BASE, AIC_SIZE,
                                 aic_mmio_read, aic_mmio_write, state,
                                 "Apple AIC");
}

void aic_raise_irq(device_t *dev, uint32_t irq_num)
{
    aic_state_t *aic = (aic_state_t *)dev->state;
    if (irq_num < MAX_IRQS) {
        aic->irq_pending[irq_num / 32] |= (1U << (irq_num % 32));
        if (!(aic->irq_mask[irq_num / 32] & (1U << (irq_num % 32)))) {
            aic->irq_active = true;
            aic->current_irq = irq_num;
        }
    }
}

void aic_lower_irq(device_t *dev, uint32_t irq_num)
{
    aic_state_t *aic = (aic_state_t *)dev->state;
    if (irq_num < MAX_IRQS)
        aic->irq_pending[irq_num / 32] &= ~(1U << (irq_num % 32));
}

uint32_t aic_acknowledge(device_t *dev)
{
    aic_state_t *aic = (aic_state_t *)dev->state;
    if (aic->irq_active) {
        aic->irq_active = false;
        return aic->current_irq;
    }
    return 0xFFFF;
}
