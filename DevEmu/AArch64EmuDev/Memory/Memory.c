#include "Aarch64Emu/Memory.h"
#include "Aarch64Emu/Log.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

rosetta_status_t guest_memory_init(guest_memory_t *mem, cpu_state_t *cpu)
{
    memset(mem, 0, sizeof(*mem));
    mmu_init(&mem->mmu, cpu);
    tlb_init(&mem->tlb);
    return ROSETTA_OK;
}

void guest_memory_destroy(guest_memory_t *mem)
{
    for (size_t i = 0; i < mem->num_regions; i++) {
        if (mem->regions[i].type == MEM_REGION_RAM ||
            mem->regions[i].type == MEM_REGION_ROM) {
            free(mem->regions[i].ram_ptr);
        }
    }
    mmu_destroy(&mem->mmu);
}

static mem_region_t *find_region(guest_memory_t *mem, phys_addr_t addr)
{
    for (size_t i = 0; i < mem->num_regions; i++) {
        mem_region_t *r = &mem->regions[i];
        if (addr >= r->base && addr < r->base + r->size)
            return r;
    }
    return NULL;
}

rosetta_status_t guest_memory_add_ram(guest_memory_t *mem, phys_addr_t base,
                                      size_t size, const char *name)
{
    if (mem->num_regions >= MEM_MAX_REGIONS)
        return ROSETTA_ERR_NOMEM;

    uint8_t *ram = calloc(1, size);
    if (!ram) {
        LOG_ERROR("Failed to allocate %zuMB RAM for '%s'", size / (1024*1024), name);
        return ROSETTA_ERR_NOMEM;
    }

    mem_region_t *r = &mem->regions[mem->num_regions++];
    r->base = base;
    r->size = size;
    r->type = MEM_REGION_RAM;
    r->ram_ptr = ram;
    r->name = name;

    LOG_INFO("RAM: 0x%lx-0x%lx (%zuMB) '%s'",
             base, base + size - 1, size / (1024*1024), name);
    return ROSETTA_OK;
}

rosetta_status_t guest_memory_add_rom(guest_memory_t *mem, phys_addr_t base,
                                      const uint8_t *data, size_t size,
                                      const char *name)
{
    if (mem->num_regions >= MEM_MAX_REGIONS)
        return ROSETTA_ERR_NOMEM;

    uint8_t *rom = malloc(size);
    if (!rom) return ROSETTA_ERR_NOMEM;
    memcpy(rom, data, size);

    mem_region_t *r = &mem->regions[mem->num_regions++];
    r->base = base;
    r->size = size;
    r->type = MEM_REGION_ROM;
    r->ram_ptr = rom;
    r->name = name;

    LOG_INFO("ROM: 0x%lx-0x%lx (%zu bytes) '%s'",
             base, base + size - 1, size, name);
    return ROSETTA_OK;
}

rosetta_status_t guest_memory_add_mmio(guest_memory_t *mem, phys_addr_t base,
                                       size_t size, mmio_read_fn read,
                                       mmio_write_fn write, void *opaque,
                                       const char *name)
{
    if (mem->num_regions >= MEM_MAX_REGIONS)
        return ROSETTA_ERR_NOMEM;

    mem_region_t *r = &mem->regions[mem->num_regions++];
    r->base = base;
    r->size = size;
    r->type = MEM_REGION_MMIO;
    r->mmio.read = read;
    r->mmio.write = write;
    r->mmio.opaque = opaque;
    r->name = name;

    LOG_INFO("MMIO: 0x%lx-0x%lx '%s'", base, base + size - 1, name);
    return ROSETTA_OK;
}

/* 物理内存读取 */

static uint64_t phys_read(guest_memory_t *mem, phys_addr_t addr, unsigned size)
{
    mem_region_t *r = find_region(mem, addr);
    if (!r) {
        LOG_WARN("Read from unmapped address 0x%lx (size=%u)", addr, size);
        return 0;
    }

    if (r->type == MEM_REGION_MMIO) {
        return r->mmio.read(r->mmio.opaque, addr - r->base, size);
    }

    uint8_t *ptr = r->ram_ptr + (addr - r->base);
    switch (size) {
    case 1: return *ptr;
    case 2: return *(uint16_t *)ptr;
    case 4: return *(uint32_t *)ptr;
    case 8: return *(uint64_t *)ptr;
    default: return 0;
    }
}

static void phys_write(guest_memory_t *mem, phys_addr_t addr,
                       uint64_t val, unsigned size)
{
    mem_region_t *r = find_region(mem, addr);
    if (!r) {
        LOG_WARN("Write to unmapped address 0x%lx (size=%u, val=0x%lx)",
                 addr, size, val);
        return;
    }

    if (r->type == MEM_REGION_ROM) {
        LOG_WARN("Write to ROM at 0x%lx", addr);
        return;
    }

    if (r->type == MEM_REGION_MMIO) {
        r->mmio.write(r->mmio.opaque, addr - r->base, val, size);
        return;
    }

    uint8_t *ptr = r->ram_ptr + (addr - r->base);
    switch (size) {
    case 1: *ptr = (uint8_t)val; break;
    case 2: *(uint16_t *)ptr = (uint16_t)val; break;
    case 4: *(uint32_t *)ptr = (uint32_t)val; break;
    case 8: *(uint64_t *)ptr = val; break;
    }
}

uint8_t  guest_phys_read8(guest_memory_t *mem, phys_addr_t addr)  { return (uint8_t)phys_read(mem, addr, 1); }
uint16_t guest_phys_read16(guest_memory_t *mem, phys_addr_t addr) { return (uint16_t)phys_read(mem, addr, 2); }
uint32_t guest_phys_read32(guest_memory_t *mem, phys_addr_t addr) { return (uint32_t)phys_read(mem, addr, 4); }
uint64_t guest_phys_read64(guest_memory_t *mem, phys_addr_t addr) { return phys_read(mem, addr, 8); }

void guest_phys_write8(guest_memory_t *mem, phys_addr_t addr, uint8_t val)   { phys_write(mem, addr, val, 1); }
void guest_phys_write16(guest_memory_t *mem, phys_addr_t addr, uint16_t val) { phys_write(mem, addr, val, 2); }
void guest_phys_write32(guest_memory_t *mem, phys_addr_t addr, uint32_t val) { phys_write(mem, addr, val, 4); }
void guest_phys_write64(guest_memory_t *mem, phys_addr_t addr, uint64_t val) { phys_write(mem, addr, val, 8); }

rosetta_status_t guest_virt_read(guest_memory_t *mem, cpu_state_t *cpu,
                                 guest_addr_t va, void *buf, size_t len)
{
    uint8_t *dst = (uint8_t *)buf;

    for (size_t i = 0; i < len; i++) {
        mmu_result_t r = mmu_translate(&mem->mmu, va + i, MMU_ACCESS_READ,
                                       cpu->pstate.el);
        if (r.fault != MMU_FAULT_NONE)
            return ROSETTA_ERR_MMU_FAULT;
        dst[i] = (uint8_t)phys_read(mem, r.phys_addr, 1);
    }
    return ROSETTA_OK;
}

rosetta_status_t guest_virt_write(guest_memory_t *mem, cpu_state_t *cpu,
                                  guest_addr_t va, const void *buf, size_t len)
{
    const uint8_t *src = (const uint8_t *)buf;

    for (size_t i = 0; i < len; i++) {
        mmu_result_t r = mmu_translate(&mem->mmu, va + i, MMU_ACCESS_WRITE,
                                       cpu->pstate.el);
        if (r.fault != MMU_FAULT_NONE)
            return ROSETTA_ERR_MMU_FAULT;
        phys_write(mem, r.phys_addr, src[i], 1);
    }
    return ROSETTA_OK;
}

rosetta_status_t guest_memory_load_image(guest_memory_t *mem,
                                         phys_addr_t addr,
                                         const char *filename)
{
    FILE *f = fopen(filename, "rb");
    if (!f) {
        LOG_ERROR("Cannot open image: %s", filename);
        return ROSETTA_ERR_IO;
    }

    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);

    mem_region_t *r = find_region(mem, addr);
    if (!r || r->type == MEM_REGION_MMIO) {
        LOG_ERROR("No RAM at 0x%lx for image load", addr);
        fclose(f);
        return ROSETTA_ERR_INVALID;
    }

    size_t offset = (size_t)(addr - r->base);
    if (offset + (size_t)size > r->size) {
        LOG_ERROR("Image too large: %ld bytes, available: %zu",
                  size, r->size - offset);
        fclose(f);
        return ROSETTA_ERR_INVALID;
    }

    size_t bytes_read = fread(r->ram_ptr + offset, 1, (size_t)size, f);
    fclose(f);

    LOG_INFO("Loaded image '%s': %zu bytes at 0x%lx", filename, bytes_read, addr);
    (void)bytes_read;
    return ROSETTA_OK;
}
