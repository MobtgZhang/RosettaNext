#ifndef AARCH64_EMU_CPU_STATE_H
#define AARCH64_EMU_CPU_STATE_H

#include "Aarch64Emu/Types.h"

#define AARCH64_NUM_GREGS   31
#define AARCH64_NUM_VREGS   32
#define AARCH64_NUM_SYSREGS 256

/* AArch64 异常级别 */
typedef enum {
    EL0 = 0,   /* 用户态 */
    EL1 = 1,   /* 内核 */
    EL2 = 2,   /* Hypervisor */
    EL3 = 3,   /* Secure Monitor */
} exception_level_t;

/* 128 位 SIMD/FP 寄存器 */
typedef union {
    uint8_t  b[16];
    uint16_t h[8];
    uint32_t s[4];
    uint64_t d[2];
} vreg128_t;

/* 处理器状态 (PSTATE) */
typedef struct {
    bool N;     /* Negative */
    bool Z;     /* Zero */
    bool C;     /* Carry */
    bool V;     /* Overflow */
    bool D;     /* Debug mask */
    bool A;     /* SError mask */
    bool I;     /* IRQ mask */
    bool F;     /* FIQ mask */
    exception_level_t el;
    bool sp_sel; /* SP_EL0 或 SP_ELx */
} pstate_t;

/* Apple Silicon 专有寄存器 */
typedef struct {
    uint64_t actlr_el1;        /* 辅助控制寄存器 */
    uint64_t amx_status;       /* AMX 状态 */
    uint64_t apple_ctrr_lock;  /* CTRR 锁定 */
    uint64_t imp_timebase;     /* Apple 时钟频率 */
    uint64_t apple_pmcr0;      /* 性能监控 */
} apple_sysregs_t;

/* 完整 CPU 状态 */
typedef struct cpu_state {
    /* 通用寄存器 x0~x30 */
    uint64_t x[AARCH64_NUM_GREGS];
    uint64_t sp;
    uint64_t pc;

    /* SIMD/FP 寄存器 v0~v31 */
    vreg128_t v[AARCH64_NUM_VREGS];
    uint32_t fpcr;
    uint32_t fpsr;

    /* 处理器状态 */
    pstate_t pstate;

    /* 系统寄存器 */
    uint64_t sctlr_el1;
    uint64_t ttbr0_el1;
    uint64_t ttbr1_el1;
    uint64_t tcr_el1;
    uint64_t mair_el1;
    uint64_t vbar_el1;     /* 异常向量表基址 */
    uint64_t esr_el1;      /* 异常综合信息 */
    uint64_t far_el1;      /* 故障地址寄存器 */
    uint64_t elr_el1;      /* 异常链接寄存器 */
    uint64_t spsr_el1;     /* 保存的程序状态 */
    uint64_t tpidr_el0;    /* 线程 ID 寄存器 */
    uint64_t tpidr_el1;
    uint64_t tpidrro_el0;
    uint64_t cntfrq_el0;   /* 计时器频率 */
    uint64_t cntvct_el0;   /* 虚拟计时器计数 */

    /* PAC 密钥 (Pointer Authentication) */
    struct {
        uint64_t ia_lo, ia_hi;  /* Instruction A key */
        uint64_t ib_lo, ib_hi;  /* Instruction B key */
        uint64_t da_lo, da_hi;  /* Data A key */
        uint64_t db_lo, db_hi;  /* Data B key */
        uint64_t ga_lo, ga_hi;  /* Generic key */
    } pac_keys;

    /* Apple 专有寄存器 */
    apple_sysregs_t apple;

    /* 异常/中断状态 */
    bool     halted;
    bool     irq_pending;
    bool     fiq_pending;
    uint32_t pending_exception;

    /* 执行统计 */
    uint64_t insn_count;
    uint64_t cycle_count;
} cpu_state_t;

cpu_state_t *cpu_state_create(void);
void         cpu_state_destroy(cpu_state_t *cpu);
void         cpu_state_reset(cpu_state_t *cpu);
void         cpu_state_dump(const cpu_state_t *cpu);

/* 读写 xN 寄存器，N=31 返回 zero register 或 SP（取决于上下文） */
uint64_t cpu_read_gpr(const cpu_state_t *cpu, unsigned reg);
void     cpu_write_gpr(cpu_state_t *cpu, unsigned reg, uint64_t val);
uint64_t cpu_read_gpr_or_sp(const cpu_state_t *cpu, unsigned reg);
void     cpu_write_gpr_or_sp(cpu_state_t *cpu, unsigned reg, uint64_t val);

#endif /* AARCH64_EMU_CPU_STATE_H */
