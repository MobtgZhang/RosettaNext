#include "Aarch64Emu/Mmu.h"
#include "Aarch64Emu/Log.h"
#include <string.h>

rosetta_status_t mmu_init(mmu_t *mmu, cpu_state_t *cpu)
{
    memset(mmu, 0, sizeof(*mmu));
    mmu->cpu = cpu;
    mmu->enabled = false;
    return ROSETTA_OK;
}

void mmu_destroy(mmu_t *mmu)
{
    (void)mmu;
}

/*
 * AArch64 4级页表遍历
 *
 * VA 格式 (4KB granule, 48-bit):
 *   [63:48] = 全1(内核) 或 全0(用户)
 *   [47:39] = L0 索引 (9 bits)
 *   [38:30] = L1 索引 (9 bits)
 *   [29:21] = L2 索引 (9 bits)
 *   [20:12] = L3 索引 (9 bits)
 *   [11:0]  = 页内偏移 (12 bits)
 */
mmu_result_t mmu_translate(mmu_t *mmu, guest_addr_t va,
                           mmu_access_t access, exception_level_t el)
{
    mmu_result_t result = { .phys_addr = 0, .fault = MMU_FAULT_NONE, .fault_level = 0 };

    if (!mmu->enabled) {
        result.phys_addr = va;
        return result;
    }

    cpu_state_t *cpu = mmu->cpu;

    /* 选择页表基址 */
    uint64_t ttbr;
    if (va >> 63) {
        ttbr = cpu->ttbr1_el1;
    } else {
        ttbr = cpu->ttbr0_el1;
    }

    uint64_t table_addr = ttbr & PTE_ADDR_MASK;

    /* 4 级页表遍历 */
    for (int level = 0; level <= 3; level++) {
        unsigned shift;
        switch (level) {
        case 0: shift = 39; break;
        case 1: shift = 30; break;
        case 2: shift = 21; break;
        case 3: shift = 12; break;
        default: shift = 12; break;
        }

        uint64_t idx = (va >> shift) & 0x1FF;
        uint64_t pte_addr = table_addr + idx * 8;

        /*
         * 读取页表项 - 这里需要从 guest 物理内存读取
         * 暂时使用直接映射（后续需要通过 guest_memory 接口）
         */
        uint64_t pte = 0;
        (void)pte_addr;

        /* 检查有效位 */
        if (!(pte & PTE_VALID)) {
            result.fault = MMU_FAULT_TRANSLATION;
            result.fault_level = (uint8_t)level;
            LOG_DEBUG("MMU: Translation fault at VA=0x%lx, level=%d", va, level);
            return result;
        }

        if (level < 3 && (pte & PTE_TABLE)) {
            /* 表描述符，指向下一级 */
            table_addr = pte & PTE_ADDR_MASK;
            continue;
        }

        /* 块/页描述符 */
        uint64_t pa_base = pte & PTE_ADDR_MASK;
        uint64_t page_offset = va & ((1ULL << shift) - 1);

        /* 权限检查 */
        uint64_t ap = (pte >> 6) & 3;
        if (access == MMU_ACCESS_WRITE) {
            if (ap == 2 || ap == 3) {
                result.fault = MMU_FAULT_PERMISSION;
                result.fault_level = (uint8_t)level;
                return result;
            }
        }
        if (access == MMU_ACCESS_EXEC) {
            if ((el == EL0 && (pte & PTE_UXN)) ||
                (el == EL1 && (pte & PTE_PXN))) {
                result.fault = MMU_FAULT_PERMISSION;
                result.fault_level = (uint8_t)level;
                return result;
            }
        }

        result.phys_addr = pa_base | page_offset;
        return result;
    }

    result.fault = MMU_FAULT_TRANSLATION;
    return result;
}
