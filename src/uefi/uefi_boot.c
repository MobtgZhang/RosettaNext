#include "rosetta/uefi_boot.h"
#include "rosetta/log.h"
#include <string.h>

/*
 * UEFI 固件模拟
 *
 * 为 guest OS 提供最小的 UEFI 环境。
 * 宿主机通过 UEFI 启动 (x86-64/aarch64/loong64/riscv64)，
 * 本模块向 guest macOS 提供必要的 UEFI 结构和服务。
 */

#define UEFI_SYSTEM_TABLE_SIGNATURE  0x5453595320494249ULL  /* "IBI SYST" */
#define UEFI_2_90_REVISION          ((2 << 16) | 90)

rosetta_status_t uefi_firmware_init(uefi_firmware_t *fw, guest_memory_t *mem)
{
    memset(fw, 0, sizeof(*fw));
    fw->mem = mem;
    fw->boot_services_active = true;

    fw->sys_table.signature = UEFI_SYSTEM_TABLE_SIGNATURE;
    fw->sys_table.revision = UEFI_2_90_REVISION;

    LOG_INFO("UEFI firmware initialized (revision %u.%u)",
             fw->sys_table.revision >> 16,
             fw->sys_table.revision & 0xFFFF);
    return ROSETTA_OK;
}

void uefi_firmware_destroy(uefi_firmware_t *fw)
{
    (void)fw;
}

rosetta_status_t uefi_setup_memory_map(uefi_firmware_t *fw,
                                       phys_addr_t ram_base,
                                       size_t ram_size)
{
    size_t idx = 0;
    uefi_mem_descriptor_t *map = fw->sys_table.mem_map;

    /* UEFI 固件区域 (前 1MB 保留) */
    map[idx].type = UEFI_MEM_RESERVED;
    map[idx].phys_start = 0;
    map[idx].num_pages = 256;  /* 1MB / 4KB */
    map[idx].attributes = 0;
    idx++;

    /* Boot Services Code */
    map[idx].type = UEFI_MEM_BS_CODE;
    map[idx].phys_start = 0x100000;
    map[idx].num_pages = 256;
    idx++;

    /* Boot Services Data */
    map[idx].type = UEFI_MEM_BS_DATA;
    map[idx].phys_start = 0x200000;
    map[idx].num_pages = 256;
    idx++;

    /* Runtime Services Code */
    map[idx].type = UEFI_MEM_RS_CODE;
    map[idx].phys_start = 0x300000;
    map[idx].num_pages = 64;
    idx++;

    /* Runtime Services Data */
    map[idx].type = UEFI_MEM_RS_DATA;
    map[idx].phys_start = 0x340000;
    map[idx].num_pages = 64;
    idx++;

    /* 可用 RAM */
    map[idx].type = UEFI_MEM_CONVENTIONAL;
    map[idx].phys_start = ram_base;
    map[idx].num_pages = ram_size / ROSETTA_PAGE_SIZE;
    idx++;

    /* 设备 MMIO 区域 */
    map[idx].type = UEFI_MEM_MMIO;
    map[idx].phys_start = 0x200000000ULL;
    map[idx].num_pages = 0x100000;
    idx++;

    fw->sys_table.mem_map_count = idx;

    LOG_INFO("UEFI memory map: %zu entries, RAM: 0x%lx (%zuMB)",
             idx, ram_base, ram_size / (1024 * 1024));
    return ROSETTA_OK;
}

rosetta_status_t uefi_install_system_table(uefi_firmware_t *fw,
                                           phys_addr_t table_addr)
{
    /* 将 UEFI 系统表写入 guest 物理内存 */
    guest_phys_write64(fw->mem, table_addr + 0, fw->sys_table.signature);
    guest_phys_write32(fw->mem, table_addr + 8, fw->sys_table.revision);

    /* 写入内存映射 */
    phys_addr_t map_addr = table_addr + 0x100;
    for (size_t i = 0; i < fw->sys_table.mem_map_count; i++) {
        const uefi_mem_descriptor_t *desc = &fw->sys_table.mem_map[i];
        phys_addr_t entry = map_addr + i * 48;

        guest_phys_write32(fw->mem, entry + 0, (uint32_t)desc->type);
        guest_phys_write64(fw->mem, entry + 8, desc->phys_start);
        guest_phys_write64(fw->mem, entry + 16, desc->virt_start);
        guest_phys_write64(fw->mem, entry + 24, desc->num_pages);
        guest_phys_write64(fw->mem, entry + 32, desc->attributes);
    }

    LOG_INFO("UEFI system table installed at 0x%lx", table_addr);
    return ROSETTA_OK;
}

rosetta_status_t uefi_handle_runtime_call(uefi_firmware_t *fw,
                                          uint64_t func_id,
                                          uint64_t *args,
                                          uint64_t *ret)
{
    (void)args;

    switch (func_id) {
    case 0:  /* GetTime */
        LOG_DEBUG("UEFI: GetTime called");
        *ret = 0;
        return ROSETTA_OK;

    case 1:  /* SetTime */
        LOG_DEBUG("UEFI: SetTime called");
        *ret = 0;
        return ROSETTA_OK;

    case 2:  /* GetVariable */
        LOG_DEBUG("UEFI: GetVariable called");
        *ret = 0x8000000000000005ULL;  /* EFI_NOT_FOUND */
        return ROSETTA_OK;

    case 3:  /* SetVariable */
        LOG_DEBUG("UEFI: SetVariable called");
        *ret = 0;
        return ROSETTA_OK;

    case 4:  /* ResetSystem */
        LOG_INFO("UEFI: ResetSystem called");
        fw->boot_services_active = false;
        *ret = 0;
        return ROSETTA_OK;

    default:
        LOG_WARN("UEFI: unknown runtime service %lu", func_id);
        *ret = 0x8000000000000003ULL;  /* EFI_UNSUPPORTED */
        return ROSETTA_OK;
    }
}
