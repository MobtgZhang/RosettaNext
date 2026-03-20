#include "Aarch64Emu/Device.h"
#include "Aarch64Emu/Memory.h"
#include "Aarch64Emu/Log.h"
#include <stdlib.h>
#include <string.h>

/*
 * NVMe Controller Emulation (minimal)
 *
 * Provides a basic NVMe storage controller for macOS boot.
 * MMIO base: 0x23C000000
 *
 * Implements the minimal NVMe register set:
 *   - CAP (Controller Capabilities)
 *   - VS  (Version)
 *   - CC  (Controller Configuration)
 *   - CSTS (Controller Status)
 *   - AQA (Admin Queue Attributes)
 *   - ASQ (Admin Submission Queue Base Address)
 *   - ACQ (Admin Completion Queue Base Address)
 */

#define NVME_BASE       0x23C000000ULL
#define NVME_SIZE       0x4000
#define NVME_MAX_QUEUES 16

#define NVME_REG_CAP_LO     0x00
#define NVME_REG_CAP_HI     0x04
#define NVME_REG_VS         0x08
#define NVME_REG_INTMS      0x0C
#define NVME_REG_INTMC      0x10
#define NVME_REG_CC         0x14
#define NVME_REG_CSTS       0x1C
#define NVME_REG_AQA        0x24
#define NVME_REG_ASQ_LO     0x28
#define NVME_REG_ASQ_HI     0x2C
#define NVME_REG_ACQ_LO     0x30
#define NVME_REG_ACQ_HI     0x34

#define NVME_CAP_MQES       0x0040
#define NVME_CAP_CQR        (1ULL << 16)
#define NVME_CAP_TO         (0x28ULL << 24)
#define NVME_CAP_CSS_NVM    (1ULL << 37)
#define NVME_CAP_MPSMIN     (0ULL << 48)
#define NVME_CAP_MPSMAX     (0ULL << 52)

#define NVME_CSTS_RDY       (1U << 0)

static uint64_t nvme_mmio_read(void *opaque, phys_addr_t offset, unsigned size)
{
    nvme_state_t *nvme = (nvme_state_t *)opaque;
    (void)size;

    switch (offset) {
    case NVME_REG_CAP_LO:  return (uint32_t)(nvme->cap & 0xFFFFFFFF);
    case NVME_REG_CAP_HI:  return (uint32_t)(nvme->cap >> 32);
    case NVME_REG_VS:      return nvme->vs;
    case NVME_REG_INTMS:   return nvme->intms;
    case NVME_REG_INTMC:   return nvme->intmc;
    case NVME_REG_CC:      return nvme->cc;
    case NVME_REG_CSTS:    return nvme->csts;
    case NVME_REG_AQA:     return nvme->aqa;
    case NVME_REG_ASQ_LO:  return (uint32_t)(nvme->asq & 0xFFFFFFFF);
    case NVME_REG_ASQ_HI:  return (uint32_t)(nvme->asq >> 32);
    case NVME_REG_ACQ_LO:  return (uint32_t)(nvme->acq & 0xFFFFFFFF);
    case NVME_REG_ACQ_HI:  return (uint32_t)(nvme->acq >> 32);
    default:
        LOG_DEBUG("NVMe: read from offset 0x%lx", offset);
        return 0;
    }
}

static void nvme_mmio_write(void *opaque, phys_addr_t offset,
                            uint64_t val, unsigned size)
{
    nvme_state_t *nvme = (nvme_state_t *)opaque;
    (void)size;

    switch (offset) {
    case NVME_REG_INTMS:
        nvme->intms |= (uint32_t)val;
        break;
    case NVME_REG_INTMC:
        nvme->intms &= ~(uint32_t)val;
        break;
    case NVME_REG_CC:
        nvme->cc = (uint32_t)val;
        if (val & 1) {
            nvme->enabled = true;
            nvme->csts |= NVME_CSTS_RDY;
            LOG_INFO("NVMe: controller enabled");
        } else {
            nvme->enabled = false;
            nvme->csts &= ~NVME_CSTS_RDY;
            LOG_INFO("NVMe: controller disabled");
        }
        break;
    case NVME_REG_AQA:
        nvme->aqa = (uint32_t)val;
        break;
    case NVME_REG_ASQ_LO:
        nvme->asq = (nvme->asq & 0xFFFFFFFF00000000ULL) | (val & 0xFFFFFFFF);
        break;
    case NVME_REG_ASQ_HI:
        nvme->asq = (nvme->asq & 0xFFFFFFFF) | (val << 32);
        break;
    case NVME_REG_ACQ_LO:
        nvme->acq = (nvme->acq & 0xFFFFFFFF00000000ULL) | (val & 0xFFFFFFFF);
        break;
    case NVME_REG_ACQ_HI:
        nvme->acq = (nvme->acq & 0xFFFFFFFF) | (val << 32);
        break;
    default:
        LOG_DEBUG("NVMe: write 0x%lx to offset 0x%lx", val, offset);
        break;
    }
}

static rosetta_status_t nvme_init_dev(void *dev) { (void)dev; return ROSETTA_OK; }
static void nvme_reset(void *state)
{
    nvme_state_t *nvme = (nvme_state_t *)state;
    uint8_t *storage = nvme->storage;
    size_t storage_size = nvme->storage_size;
    memset(nvme, 0, sizeof(nvme_state_t));
    nvme->storage = storage;
    nvme->storage_size = storage_size;
    nvme->cap = NVME_CAP_MQES | NVME_CAP_CQR | NVME_CAP_TO |
                NVME_CAP_CSS_NVM | NVME_CAP_MPSMIN | NVME_CAP_MPSMAX;
    nvme->vs = 0x00010400;
}
static void nvme_destroy_dev(void *state)
{
    nvme_state_t *nvme = (nvme_state_t *)state;
    if (nvme) {
        free(nvme->storage);
        free(nvme);
    }
}

static const device_ops_t nvme_ops = {
    .name    = "Apple NVMe",
    .init    = nvme_init_dev,
    .reset   = nvme_reset,
    .destroy = nvme_destroy_dev,
    .tick    = NULL,
};

rosetta_status_t nvme_create(device_t *dev, guest_memory_t *mem)
{
    nvme_state_t *state = calloc(1, sizeof(nvme_state_t));
    if (!state) return ROSETTA_ERR_NOMEM;

    state->cap = NVME_CAP_MQES | NVME_CAP_CQR | NVME_CAP_TO |
                 NVME_CAP_CSS_NVM | NVME_CAP_MPSMIN | NVME_CAP_MPSMAX;
    state->vs = 0x00010400;
    state->storage_size = 64 * 1024 * 1024;
    state->storage = calloc(1, state->storage_size);

    dev->ops = &nvme_ops;
    dev->base_addr = NVME_BASE;
    dev->size = NVME_SIZE;
    dev->state = state;

    return guest_memory_add_mmio(mem, NVME_BASE, NVME_SIZE,
                                 nvme_mmio_read, nvme_mmio_write, state,
                                 "Apple NVMe");
}
