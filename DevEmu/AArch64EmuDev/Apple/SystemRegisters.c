#include "Aarch64Emu/AppleSysreg.h"
#include "Aarch64Emu/Log.h"

/*
 * Apple Silicon 系统寄存器读写
 *
 * macOS 在启动过程中会大量读取系统寄存器来检测硬件能力。
 * 必须返回合理的值，否则内核会 panic。
 */

rosetta_status_t apple_sysreg_read(cpu_state_t *cpu, uint16_t reg_id,
                                   uint64_t *value)
{
    switch (reg_id) {
    /* 标准 ARMv8 系统寄存器 */
    case SYSREG_SCTLR_EL1:    *value = cpu->sctlr_el1;   return ROSETTA_OK;
    case SYSREG_TTBR0_EL1:    *value = cpu->ttbr0_el1;   return ROSETTA_OK;
    case SYSREG_TTBR1_EL1:    *value = cpu->ttbr1_el1;   return ROSETTA_OK;
    case SYSREG_TCR_EL1:      *value = cpu->tcr_el1;     return ROSETTA_OK;
    case SYSREG_ESR_EL1:      *value = cpu->esr_el1;     return ROSETTA_OK;
    case SYSREG_FAR_EL1:      *value = cpu->far_el1;     return ROSETTA_OK;
    case SYSREG_MAIR_EL1:     *value = cpu->mair_el1;    return ROSETTA_OK;
    case SYSREG_VBAR_EL1:     *value = cpu->vbar_el1;    return ROSETTA_OK;
    case SYSREG_TPIDR_EL0:    *value = cpu->tpidr_el0;   return ROSETTA_OK;
    case SYSREG_TPIDR_EL1:    *value = cpu->tpidr_el1;   return ROSETTA_OK;
    case SYSREG_TPIDRRO_EL0:  *value = cpu->tpidrro_el0; return ROSETTA_OK;
    case SYSREG_CNTFRQ_EL0:   *value = cpu->cntfrq_el0;  return ROSETTA_OK;
    case SYSREG_CNTVCT_EL0:   *value = cpu->cntvct_el0;  return ROSETTA_OK;

    /* PAC 密钥寄存器 */
    case SYSREG_APIAKEYLO_EL1: *value = cpu->pac_keys.ia_lo; return ROSETTA_OK;
    case SYSREG_APIAKEYHI_EL1: *value = cpu->pac_keys.ia_hi; return ROSETTA_OK;
    case SYSREG_APIBKEYLO_EL1: *value = cpu->pac_keys.ib_lo; return ROSETTA_OK;
    case SYSREG_APIBKEYHI_EL1: *value = cpu->pac_keys.ib_hi; return ROSETTA_OK;
    case SYSREG_APDAKEYLO_EL1: *value = cpu->pac_keys.da_lo; return ROSETTA_OK;
    case SYSREG_APDAKEYHI_EL1: *value = cpu->pac_keys.da_hi; return ROSETTA_OK;
    case SYSREG_APDBKEYLO_EL1: *value = cpu->pac_keys.db_lo; return ROSETTA_OK;
    case SYSREG_APDBKEYHI_EL1: *value = cpu->pac_keys.db_hi; return ROSETTA_OK;

    /* Apple 专有寄存器 - 返回预设值 */
    case SYSREG_APPLE_IMP0:
        *value = 0x1; /* 实现定义 */
        return ROSETTA_OK;
    case SYSREG_APPLE_IMP1:
        *value = 0x0;
        return ROSETTA_OK;
    case SYSREG_APPLE_CTRR:
        *value = cpu->apple.apple_ctrr_lock;
        return ROSETTA_OK;
    case SYSREG_APPLE_PMCR0:
        *value = cpu->apple.apple_pmcr0;
        return ROSETTA_OK;
    case SYSREG_APPLE_TIMEBASE:
        *value = 24000000; /* 24MHz */
        return ROSETTA_OK;

    default:
        LOG_WARN("MRS: unknown sysreg 0x%04x", reg_id);
        *value = 0;
        return ROSETTA_OK;
    }
}

rosetta_status_t apple_sysreg_write(cpu_state_t *cpu, uint16_t reg_id,
                                    uint64_t value)
{
    switch (reg_id) {
    case SYSREG_SCTLR_EL1:    cpu->sctlr_el1 = value;   return ROSETTA_OK;
    case SYSREG_TTBR0_EL1:    cpu->ttbr0_el1 = value;   return ROSETTA_OK;
    case SYSREG_TTBR1_EL1:    cpu->ttbr1_el1 = value;   return ROSETTA_OK;
    case SYSREG_TCR_EL1:      cpu->tcr_el1 = value;     return ROSETTA_OK;
    case SYSREG_ESR_EL1:      cpu->esr_el1 = value;     return ROSETTA_OK;
    case SYSREG_FAR_EL1:      cpu->far_el1 = value;     return ROSETTA_OK;
    case SYSREG_MAIR_EL1:     cpu->mair_el1 = value;    return ROSETTA_OK;
    case SYSREG_VBAR_EL1:     cpu->vbar_el1 = value;    return ROSETTA_OK;
    case SYSREG_TPIDR_EL0:    cpu->tpidr_el0 = value;   return ROSETTA_OK;
    case SYSREG_TPIDR_EL1:    cpu->tpidr_el1 = value;   return ROSETTA_OK;
    case SYSREG_TPIDRRO_EL0:  cpu->tpidrro_el0 = value; return ROSETTA_OK;

    case SYSREG_APIAKEYLO_EL1: cpu->pac_keys.ia_lo = value; return ROSETTA_OK;
    case SYSREG_APIAKEYHI_EL1: cpu->pac_keys.ia_hi = value; return ROSETTA_OK;
    case SYSREG_APIBKEYLO_EL1: cpu->pac_keys.ib_lo = value; return ROSETTA_OK;
    case SYSREG_APIBKEYHI_EL1: cpu->pac_keys.ib_hi = value; return ROSETTA_OK;
    case SYSREG_APDAKEYLO_EL1: cpu->pac_keys.da_lo = value; return ROSETTA_OK;
    case SYSREG_APDAKEYHI_EL1: cpu->pac_keys.da_hi = value; return ROSETTA_OK;
    case SYSREG_APDBKEYLO_EL1: cpu->pac_keys.db_lo = value; return ROSETTA_OK;
    case SYSREG_APDBKEYHI_EL1: cpu->pac_keys.db_hi = value; return ROSETTA_OK;

    case SYSREG_APPLE_CTRR:
        cpu->apple.apple_ctrr_lock = value;
        return ROSETTA_OK;
    case SYSREG_APPLE_PMCR0:
        cpu->apple.apple_pmcr0 = value;
        return ROSETTA_OK;

    default:
        LOG_WARN("MSR: unknown sysreg 0x%04x = 0x%lx", reg_id, value);
        return ROSETTA_OK;
    }
}
