#ifndef AARCH64_EMU_UEFI_BOOT_H
#define AARCH64_EMU_UEFI_BOOT_H

#include "Aarch64Emu/Types.h"
#include "Aarch64Emu/Memory.h"

/*
 * UEFI 启动支持 (Generic UEFI，与 OpenCore 等兼容)
 *
 * 宿主机 (x86-64/aarch64/loong64/riscv64) 通过通用 UEFI 启动；
 * 本模块向 guest 提供 UEFI 系统表、Boot/Runtime Services，
 * 通过 SMC 陷入宿主机派发服务调用。
 */

/* UEFI 固件区：放在 guest 物理地址低端，与主 RAM 分离 */
#define UEFI_FIRMWARE_BASE    0x80000000ULL
#define UEFI_FIRMWARE_SIZE   (256 * 1024)   /* 256KB */

/* 固件区内布局 (与 UEFI 2.9 / OpenCore 期望一致) */
#define UEFI_SYSTEM_TABLE_OFFSET     0
#define UEFI_BOOT_SERVICES_OFFSET    0x200
#define UEFI_RUNTIME_SERVICES_OFFSET 0x400
#define UEFI_TRAMPOLINE_OFFSET       0x800   /* AArch64 桩代码：MOV x0,#id; SMC #0; RET */

#define UEFI_SYSTEM_TABLE_ADDR  (UEFI_FIRMWARE_BASE + UEFI_SYSTEM_TABLE_OFFSET)
#define UEFI_BOOT_SERVICES_ADDR (UEFI_FIRMWARE_BASE + UEFI_BOOT_SERVICES_OFFSET)
#define UEFI_RUNTIME_SERVICES_ADDR (UEFI_FIRMWARE_BASE + UEFI_RUNTIME_SERVICES_OFFSET)
#define UEFI_TRAMPOLINE_BASE    (UEFI_FIRMWARE_BASE + UEFI_TRAMPOLINE_OFFSET)

/* SMC 派发：Boot Services 用 0x0000-0x00FF，Runtime 用 0x0100-0x01FF */
#define UEFI_SMC_BOOT_BASE     0
#define UEFI_SMC_RUNTIME_BASE  0x100

/* UEFI 内存类型 */
typedef enum {
    UEFI_MEM_RESERVED,
    UEFI_MEM_LOADER_CODE,
    UEFI_MEM_LOADER_DATA,
    UEFI_MEM_BS_CODE,
    UEFI_MEM_BS_DATA,
    UEFI_MEM_RS_CODE,
    UEFI_MEM_RS_DATA,
    UEFI_MEM_CONVENTIONAL,
    UEFI_MEM_UNUSABLE,
    UEFI_MEM_ACPI_RECLAIM,
    UEFI_MEM_ACPI_NVS,
    UEFI_MEM_MMIO,
} uefi_mem_type_t;

typedef struct uefi_mem_descriptor {
    uefi_mem_type_t type;
    phys_addr_t     phys_start;
    guest_addr_t    virt_start;
    uint64_t        num_pages;
    uint64_t        attributes;
} uefi_mem_descriptor_t;

#define UEFI_MAX_MEM_DESCRIPTORS  128

/* UEFI 系统表 (内部用，与 guest 内存布局一致) */
typedef struct uefi_system_table {
    uint64_t               signature;
    uint32_t               revision;
    phys_addr_t            runtime_services;
    phys_addr_t            boot_services;
    uefi_mem_descriptor_t  mem_map[UEFI_MAX_MEM_DESCRIPTORS];
    size_t                 mem_map_count;
} uefi_system_table_t;

typedef struct uefi_firmware {
    uefi_system_table_t  sys_table;
    guest_memory_t      *mem;
    bool                 boot_services_active;
} uefi_firmware_t;

rosetta_status_t uefi_firmware_init(uefi_firmware_t *fw, guest_memory_t *mem);
void             uefi_firmware_destroy(uefi_firmware_t *fw);

rosetta_status_t uefi_setup_memory_map(uefi_firmware_t *fw,
                                       phys_addr_t ram_base,
                                       size_t ram_size);

/* 将 UEFI 系统表 + Boot/Runtime 表 + SMC 桩写入固件区 (UEFI_FIRMWARE_BASE) */
rosetta_status_t uefi_install_system_table(uefi_firmware_t *fw,
                                           phys_addr_t table_addr);

/* 完整安装：表 + 桩代码，table_addr 通常为 UEFI_SYSTEM_TABLE_ADDR */
rosetta_status_t uefi_install_all(uefi_firmware_t *fw);

/* SMC 陷入时由 exec 调用：根据 service_id 派发 Boot 或 Runtime，结果写回 cpu->x[0] */
void uefi_handle_smc(uefi_firmware_t *fw, uint64_t service_id,
                     uint64_t *x0, uint64_t *x1, uint64_t *x2, uint64_t *x3,
                     uint64_t *x4, uint64_t *x5, uint64_t *x6, uint64_t *x7);

rosetta_status_t uefi_handle_runtime_call(uefi_firmware_t *fw,
                                          uint64_t func_id,
                                          uint64_t *args,
                                          uint64_t *ret);

#endif /* AARCH64_EMU_UEFI_BOOT_H */
