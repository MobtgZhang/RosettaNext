#ifndef AARCH64_EMU_MMU_H
#define AARCH64_EMU_MMU_H

#include "Aarch64Emu/Types.h"
#include "Aarch64Emu/CpuState.h"

/*
 * AArch64 MMU 模拟
 *
 * 实现 ARMv8-A 4级页表遍历 (4KB 粒度, 48-bit VA)。
 * macOS 使用 TTBR0_EL1 (用户态) 和 TTBR1_EL1 (内核态)。
 */

/* 页表项属性位 */
#define PTE_VALID       BIT(0)
#define PTE_TABLE       BIT(1)  /* L0-L2: 指向下一级表 */
#define PTE_PAGE        BIT(1)  /* L3: 指向页帧 */
#define PTE_AF          BIT(10) /* Access Flag */
#define PTE_AP_RW_EL1   (0ULL << 6)
#define PTE_AP_RW_ALL   (1ULL << 6)
#define PTE_AP_RO_EL1   (2ULL << 6)
#define PTE_AP_RO_ALL   (3ULL << 6)
#define PTE_UXN         BIT(54) /* User Execute Never */
#define PTE_PXN         BIT(53) /* Privileged Execute Never */
#define PTE_ADDR_MASK   0x0000FFFFFFFFF000ULL

typedef enum {
    MMU_ACCESS_READ  = 0,
    MMU_ACCESS_WRITE = 1,
    MMU_ACCESS_EXEC  = 2,
} mmu_access_t;

typedef enum {
    MMU_FAULT_NONE = 0,
    MMU_FAULT_TRANSLATION,    /* 页表项无效 */
    MMU_FAULT_PERMISSION,     /* 权限不足 */
    MMU_FAULT_ALIGNMENT,      /* 对齐错误 */
    MMU_FAULT_ADDRESS_SIZE,   /* 地址超出范围 */
} mmu_fault_t;

typedef struct mmu_result {
    phys_addr_t phys_addr;
    mmu_fault_t fault;
    uint8_t     fault_level;   /* 哪一级页表出错 (0~3) */
} mmu_result_t;

/* MMU 上下文 */
typedef struct mmu {
    bool enabled;
    cpu_state_t *cpu;
} mmu_t;

rosetta_status_t mmu_init(mmu_t *mmu, cpu_state_t *cpu);
void             mmu_destroy(mmu_t *mmu);

/* 地址翻译 */
mmu_result_t mmu_translate(mmu_t *mmu, guest_addr_t va,
                           mmu_access_t access, exception_level_t el);

#endif /* AARCH64_EMU_MMU_H */
