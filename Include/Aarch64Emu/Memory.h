#ifndef AARCH64_EMU_MEMORY_H
#define AARCH64_EMU_MEMORY_H

#include "Aarch64Emu/Types.h"
#include "Aarch64Emu/Mmu.h"
#include "Aarch64Emu/Tlb.h"

/*
 * Guest 物理内存管理
 *
 * 管理 guest 物理地址空间，包括：
 *   - RAM 区域
 *   - MMIO 区域（设备寄存器）
 *   - ROM 区域
 */

#define MEM_MAX_REGIONS  64

typedef enum {
    MEM_REGION_RAM,
    MEM_REGION_ROM,
    MEM_REGION_MMIO,
} mem_region_type_t;

/* MMIO 回调 */
typedef uint64_t (*mmio_read_fn)(void *opaque, phys_addr_t addr, unsigned size);
typedef void (*mmio_write_fn)(void *opaque, phys_addr_t addr,
                              uint64_t val, unsigned size);

typedef struct mem_region {
    phys_addr_t       base;
    size_t            size;
    mem_region_type_t type;
    union {
        uint8_t *ram_ptr;       /* RAM/ROM: 宿主机内存指针 */
        struct {
            mmio_read_fn  read;
            mmio_write_fn write;
            void         *opaque;
        } mmio;
    };
    const char *name;
} mem_region_t;

typedef struct guest_memory {
    mem_region_t regions[MEM_MAX_REGIONS];
    size_t       num_regions;
    mmu_t        mmu;
    tlb_t        tlb;
} guest_memory_t;

rosetta_status_t guest_memory_init(guest_memory_t *mem, cpu_state_t *cpu);
void             guest_memory_destroy(guest_memory_t *mem);

/* 注册内存区域 */
rosetta_status_t guest_memory_add_ram(guest_memory_t *mem, phys_addr_t base,
                                      size_t size, const char *name);
rosetta_status_t guest_memory_add_rom(guest_memory_t *mem, phys_addr_t base,
                                      const uint8_t *data, size_t size,
                                      const char *name);
rosetta_status_t guest_memory_add_mmio(guest_memory_t *mem, phys_addr_t base,
                                       size_t size, mmio_read_fn read,
                                       mmio_write_fn write, void *opaque,
                                       const char *name);

/* 物理地址访问 */
uint8_t  guest_phys_read8(guest_memory_t *mem, phys_addr_t addr);
uint16_t guest_phys_read16(guest_memory_t *mem, phys_addr_t addr);
uint32_t guest_phys_read32(guest_memory_t *mem, phys_addr_t addr);
uint64_t guest_phys_read64(guest_memory_t *mem, phys_addr_t addr);
void     guest_phys_write8(guest_memory_t *mem, phys_addr_t addr, uint8_t val);
void     guest_phys_write16(guest_memory_t *mem, phys_addr_t addr, uint16_t val);
void     guest_phys_write32(guest_memory_t *mem, phys_addr_t addr, uint32_t val);
void     guest_phys_write64(guest_memory_t *mem, phys_addr_t addr, uint64_t val);

/* 虚拟地址访问（经过 MMU 翻译）*/
rosetta_status_t guest_virt_read(guest_memory_t *mem, cpu_state_t *cpu,
                                 guest_addr_t va, void *buf, size_t len);
rosetta_status_t guest_virt_write(guest_memory_t *mem, cpu_state_t *cpu,
                                  guest_addr_t va, const void *buf, size_t len);

/* 加载固件/映像到物理内存 */
rosetta_status_t guest_memory_load_image(guest_memory_t *mem,
                                         phys_addr_t addr,
                                         const char *filename);

#endif /* AARCH64_EMU_MEMORY_H */
