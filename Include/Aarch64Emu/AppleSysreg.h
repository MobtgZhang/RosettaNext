#ifndef AARCH64_EMU_APPLE_SYSREG_H
#define AARCH64_EMU_APPLE_SYSREG_H

#include "Aarch64Emu/Types.h"
#include "Aarch64Emu/CpuState.h"

/*
 * Apple Silicon 专有系统寄存器模拟
 *
 * macOS 会读取大量 Apple 私有的系统寄存器，
 * 需要返回合理的值才能正常启动。
 */

/* Apple 专有系统寄存器编码 (op0:op1:CRn:CRm:op2) */
#define SYSREG_ENCODE(op0, op1, crn, crm, op2) \
    (((op0) << 14) | ((op1) << 11) | ((crn) << 7) | ((crm) << 3) | (op2))

/* 标准 ARMv8 系统寄存器 */
#define SYSREG_SCTLR_EL1     SYSREG_ENCODE(3, 0, 1, 0, 0)
#define SYSREG_TTBR0_EL1     SYSREG_ENCODE(3, 0, 2, 0, 0)
#define SYSREG_TTBR1_EL1     SYSREG_ENCODE(3, 0, 2, 0, 1)
#define SYSREG_TCR_EL1       SYSREG_ENCODE(3, 0, 2, 0, 2)
#define SYSREG_ESR_EL1       SYSREG_ENCODE(3, 0, 5, 2, 0)
#define SYSREG_FAR_EL1       SYSREG_ENCODE(3, 0, 6, 0, 0)
#define SYSREG_MAIR_EL1      SYSREG_ENCODE(3, 0, 10, 2, 0)
#define SYSREG_VBAR_EL1      SYSREG_ENCODE(3, 0, 12, 0, 0)
#define SYSREG_TPIDR_EL0     SYSREG_ENCODE(3, 3, 13, 0, 2)
#define SYSREG_TPIDR_EL1     SYSREG_ENCODE(3, 0, 13, 0, 4)
#define SYSREG_TPIDRRO_EL0   SYSREG_ENCODE(3, 3, 13, 0, 3)
#define SYSREG_CNTFRQ_EL0    SYSREG_ENCODE(3, 3, 14, 0, 0)
#define SYSREG_CNTVCT_EL0    SYSREG_ENCODE(3, 3, 14, 0, 2)

/* Apple 专有寄存器 */
#define SYSREG_APPLE_IMP0     SYSREG_ENCODE(3, 0, 15, 0, 0)
#define SYSREG_APPLE_IMP1     SYSREG_ENCODE(3, 0, 15, 1, 0)
#define SYSREG_APPLE_CTRR     SYSREG_ENCODE(3, 0, 15, 2, 0)
#define SYSREG_APPLE_PMCR0    SYSREG_ENCODE(3, 1, 15, 0, 0)
#define SYSREG_APPLE_TIMEBASE SYSREG_ENCODE(3, 7, 15, 0, 0)

/* PAC 密钥寄存器 */
#define SYSREG_APIAKEYLO_EL1  SYSREG_ENCODE(3, 0, 2, 1, 0)
#define SYSREG_APIAKEYHI_EL1  SYSREG_ENCODE(3, 0, 2, 1, 1)
#define SYSREG_APIBKEYLO_EL1  SYSREG_ENCODE(3, 0, 2, 1, 2)
#define SYSREG_APIBKEYHI_EL1  SYSREG_ENCODE(3, 0, 2, 1, 3)
#define SYSREG_APDAKEYLO_EL1  SYSREG_ENCODE(3, 0, 2, 2, 0)
#define SYSREG_APDAKEYHI_EL1  SYSREG_ENCODE(3, 0, 2, 2, 1)
#define SYSREG_APDBKEYLO_EL1  SYSREG_ENCODE(3, 0, 2, 2, 2)
#define SYSREG_APDBKEYHI_EL1  SYSREG_ENCODE(3, 0, 2, 2, 3)

rosetta_status_t apple_sysreg_read(cpu_state_t *cpu, uint16_t reg_id,
                                   uint64_t *value);
rosetta_status_t apple_sysreg_write(cpu_state_t *cpu, uint16_t reg_id,
                                    uint64_t value);

#endif /* AARCH64_EMU_APPLE_SYSREG_H */
