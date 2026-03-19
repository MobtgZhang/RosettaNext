#ifndef ROSETTA_UEFI_BOOT_H
#define ROSETTA_UEFI_BOOT_H

#include "types.h"
#include "memory.h"

/*
 * UEFI 启动支持
 *
 * 宿主机通过 UEFI 启动，本模块提供：
 *   - UEFI 固件环境给 guest OS
 *   - UEFI 系统表和启动服务模拟
 *   - UEFI 内存映射
 */

/* UEFI 内存类型 */
typedef enum {
    UEFI_MEM_RESERVED,
    UEFI_MEM_LOADER_CODE,
    UEFI_MEM_LOADER_DATA,
    UEFI_MEM_BS_CODE,         /* Boot Services Code */
    UEFI_MEM_BS_DATA,         /* Boot Services Data */
    UEFI_MEM_RS_CODE,         /* Runtime Services Code */
    UEFI_MEM_RS_DATA,         /* Runtime Services Data */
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

/* UEFI 系统表 (简化) */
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

/* 设置 guest 内存的 UEFI 内存映射 */
rosetta_status_t uefi_setup_memory_map(uefi_firmware_t *fw,
                                       phys_addr_t ram_base,
                                       size_t ram_size);

/* 将 UEFI 系统表写入 guest 内存 */
rosetta_status_t uefi_install_system_table(uefi_firmware_t *fw,
                                           phys_addr_t table_addr);

/* 模拟 UEFI Runtime Services 调用 */
rosetta_status_t uefi_handle_runtime_call(uefi_firmware_t *fw,
                                          uint64_t func_id,
                                          uint64_t *args,
                                          uint64_t *ret);

#endif /* ROSETTA_UEFI_BOOT_H */
