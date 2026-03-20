#include "Aarch64Emu/UefiBoot.h"
#include "Aarch64Emu/Log.h"
#include <string.h>

/*
 * UEFI 固件模拟 (Generic UEFI，与 OpenCore 等兼容)
 *
 * 为 guest 提供 UEFI 系统表、Boot/Runtime Services；
 * Guest 通过 SMC 陷入宿主机，由本模块派发服务。
 */

#define UEFI_SYSTEM_TABLE_SIGNATURE  0x5453595320494249ULL  /* "IBI SYST" */
#define UEFI_2_90_REVISION          ((2 << 16) | 90)
#define EFI_SUCCESS  0
#define EFI_UNSUPPORTED  0x8000000000000003ULL
#define EFI_NOT_FOUND    0x8000000000000005ULL
#define EFI_BUFFER_TOO_SMALL 0x8000000000000008ULL

#define UEFI_BS_COUNT  32
#define UEFI_RS_COUNT  16
#define UEFI_TRAMPOLINE_STRIDE  16

/* AArch64: MOVZ x0, #imm16; SMC #0; RET; NOP (16 bytes) */
static void write_trampoline(guest_memory_t *mem, phys_addr_t addr, uint32_t service_id)
{
    uint32_t movz = 0xD2800000U | ((service_id & 0xFFFFU) << 5); /* MOVZ x0, #imm */
    guest_phys_write32(mem, addr + 0,  movz);
    guest_phys_write32(mem, addr + 4,  0xD4000003); /* SMC #0 */
    guest_phys_write32(mem, addr + 8,  0xD65F03C0); /* RET */
    guest_phys_write32(mem, addr + 12, 0xD503201F); /* NOP */
}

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

    map[idx].type = UEFI_MEM_RESERVED;
    map[idx].phys_start = UEFI_FIRMWARE_BASE;
    map[idx].num_pages = UEFI_FIRMWARE_SIZE / ROSETTA_PAGE_SIZE;
    map[idx].attributes = 0;
    idx++;

    map[idx].type = UEFI_MEM_CONVENTIONAL;
    map[idx].phys_start = ram_base;
    map[idx].num_pages = ram_size / ROSETTA_PAGE_SIZE;
    idx++;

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
    guest_phys_write64(fw->mem, table_addr + 0, fw->sys_table.signature);
    guest_phys_write32(fw->mem, table_addr + 8, fw->sys_table.revision);
    guest_phys_write64(fw->mem, table_addr + 16, UEFI_RUNTIME_SERVICES_ADDR);
    guest_phys_write64(fw->mem, table_addr + 24, UEFI_BOOT_SERVICES_ADDR);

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

rosetta_status_t uefi_install_all(uefi_firmware_t *fw)
{
    phys_addr_t base = UEFI_FIRMWARE_BASE;

    /* Boot Services 表：每项 8 字节，指向对应 SMC 桩 */
    for (size_t i = 0; i < UEFI_BS_COUNT; i++) {
        phys_addr_t fn_ptr = UEFI_TRAMPOLINE_BASE + (UEFI_SMC_BOOT_BASE + i) * UEFI_TRAMPOLINE_STRIDE;
        guest_phys_write64(fw->mem, UEFI_BOOT_SERVICES_ADDR + i * 8, fn_ptr);
    }

    /* Runtime Services 表 */
    for (size_t i = 0; i < UEFI_RS_COUNT; i++) {
        phys_addr_t fn_ptr = UEFI_TRAMPOLINE_BASE + (UEFI_SMC_RUNTIME_BASE + i) * UEFI_TRAMPOLINE_STRIDE;
        guest_phys_write64(fw->mem, UEFI_RUNTIME_SERVICES_ADDR + i * 8, fn_ptr);
    }

    /* SMC 桩代码：Boot 0..UEFI_BS_COUNT-1, Runtime 0..UEFI_RS_COUNT-1 */
    for (size_t i = 0; i < UEFI_BS_COUNT; i++)
        write_trampoline(fw->mem, UEFI_TRAMPOLINE_BASE + i * UEFI_TRAMPOLINE_STRIDE, (uint32_t)(UEFI_SMC_BOOT_BASE + i));
    for (size_t i = 0; i < UEFI_RS_COUNT; i++)
        write_trampoline(fw->mem, UEFI_TRAMPOLINE_BASE + (UEFI_BS_COUNT + i) * UEFI_TRAMPOLINE_STRIDE, (uint32_t)(UEFI_SMC_RUNTIME_BASE + i));

    uefi_install_system_table(fw, base + UEFI_SYSTEM_TABLE_OFFSET);
    LOG_INFO("UEFI install_all: Boot/Runtime tables + trampolines at 0x%lx", base);
    return ROSETTA_OK;
}

/* Boot Services 最小实现 (OpenCore 常用) */
static void handle_boot_service(uefi_firmware_t *fw, uint32_t idx,
    uint64_t *x0, uint64_t *x1, uint64_t *x2, uint64_t *x3,
    uint64_t *x4, uint64_t *x5, uint64_t *x6, uint64_t *x7)
{
    (void)fw; (void)x4; (void)x5; (void)x6; (void)x7;
    switch (idx) {
    case 4: /* GetMemoryMap: x1=MemoryMapSize, x2=MemoryMap, x3=MapKey, x4=DescriptorSize ptr, x5=DescriptorVersion ptr */
        if (x1 && *x1 < 48) {
            if (x0) *x0 = EFI_BUFFER_TOO_SMALL;
            if (x1) *x1 = 48;
            return;
        }
        if (x1) *x1 = 48;
        if (x2 && *x2) {
            guest_phys_write32(fw->mem, *x2 + 0, UEFI_MEM_CONVENTIONAL);
            guest_phys_write64(fw->mem, *x2 + 8, 0);
            guest_phys_write64(fw->mem, *x2 + 16, 0);
            guest_phys_write64(fw->mem, *x2 + 24, 0);
            guest_phys_write64(fw->mem, *x2 + 32, 0);
        }
        if (x4 && *x4) guest_phys_write64(fw->mem, *x4, 48);
        if (x0) *x0 = EFI_SUCCESS;
        return;
    case 5: /* AllocatePool */
        /* x1=PoolType, x2=Size, x3=Buffer - 简化：不真正分配，返回成功并写一个非空地址 */
        if (x3) guest_phys_write64(fw->mem, *x3, 0x80010000);
        if (x0) *x0 = EFI_SUCCESS;
        return;
    case 6: /* FreePool */
        if (x0) *x0 = EFI_SUCCESS;
        return;
    default:
        if (x0) *x0 = EFI_UNSUPPORTED;
        return;
    }
}

void uefi_handle_smc(uefi_firmware_t *fw, uint64_t service_id,
                     uint64_t *x0, uint64_t *x1, uint64_t *x2, uint64_t *x3,
                     uint64_t *x4, uint64_t *x5, uint64_t *x6, uint64_t *x7)
{
    if (service_id < UEFI_SMC_RUNTIME_BASE) {
        handle_boot_service(fw, (uint32_t)service_id, x0, x1, x2, x3, x4, x5, x6, x7);
        return;
    }
    uint64_t ret = 0;
    uefi_handle_runtime_call(fw, service_id - UEFI_SMC_RUNTIME_BASE, NULL, &ret);
    if (x0) *x0 = ret;
}

rosetta_status_t uefi_handle_runtime_call(uefi_firmware_t *fw,
                                          uint64_t func_id,
                                          uint64_t *args,
                                          uint64_t *ret)
{
    (void)args;
    if (!ret) return ROSETTA_OK;
    switch (func_id) {
    case 0:  *ret = 0; return ROSETTA_OK;
    case 1:  *ret = 0; return ROSETTA_OK;
    case 2:  *ret = EFI_NOT_FOUND; return ROSETTA_OK;
    case 3:  *ret = 0; return ROSETTA_OK;
    case 4:
        fw->boot_services_active = false;
        *ret = 0;
        return ROSETTA_OK;
    default:
        *ret = EFI_UNSUPPORTED;
        return ROSETTA_OK;
    }
}
