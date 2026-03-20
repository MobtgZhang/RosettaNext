#include "Aarch64Emu/CpuState.h"
#include "Aarch64Emu/Log.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

cpu_state_t *cpu_state_create(void)
{
    cpu_state_t *cpu = calloc(1, sizeof(cpu_state_t));
    if (!cpu)
        return NULL;
    cpu_state_reset(cpu);
    return cpu;
}

void cpu_state_destroy(cpu_state_t *cpu)
{
    free(cpu);
}

void cpu_state_reset(cpu_state_t *cpu)
{
    memset(cpu, 0, sizeof(*cpu));

    /* EL1, 中断禁用 */
    cpu->pstate.el = EL1;
    cpu->pstate.D = true;
    cpu->pstate.A = true;
    cpu->pstate.I = true;
    cpu->pstate.F = true;

    /* Apple Silicon 默认时钟频率: 24MHz */
    cpu->cntfrq_el0 = 24000000;

    /* SCTLR_EL1 默认值 (little-endian, MMU off) */
    cpu->sctlr_el1 = 0x00C50838;
}

void cpu_state_dump(const cpu_state_t *cpu)
{
    printf("=== AArch64 CPU State ===\n");
    printf("PC  = 0x%016lx  SP  = 0x%016lx\n", cpu->pc, cpu->sp);
    printf("PSTATE: N=%d Z=%d C=%d V=%d  EL=%d\n",
           cpu->pstate.N, cpu->pstate.Z, cpu->pstate.C, cpu->pstate.V,
           cpu->pstate.el);

    for (int i = 0; i < 31; i += 4) {
        printf("x%-2d = 0x%016lx  ", i, cpu->x[i]);
        if (i + 1 < 31) printf("x%-2d = 0x%016lx  ", i + 1, cpu->x[i + 1]);
        if (i + 2 < 31) printf("x%-2d = 0x%016lx  ", i + 2, cpu->x[i + 2]);
        if (i + 3 < 31) printf("x%-2d = 0x%016lx", i + 3, cpu->x[i + 3]);
        printf("\n");
    }

    printf("SCTLR_EL1 = 0x%016lx\n", cpu->sctlr_el1);
    printf("TTBR0_EL1 = 0x%016lx  TTBR1_EL1 = 0x%016lx\n",
           cpu->ttbr0_el1, cpu->ttbr1_el1);
    printf("VBAR_EL1  = 0x%016lx\n", cpu->vbar_el1);
    printf("Instructions: %lu  Cycles: %lu\n",
           cpu->insn_count, cpu->cycle_count);
}

uint64_t cpu_read_gpr(const cpu_state_t *cpu, unsigned reg)
{
    if (reg == 31)
        return 0;  /* XZR */
    return cpu->x[reg];
}

void cpu_write_gpr(cpu_state_t *cpu, unsigned reg, uint64_t val)
{
    if (reg == 31)
        return;  /* 写 XZR 无效 */
    cpu->x[reg] = val;
}

uint64_t cpu_read_gpr_or_sp(const cpu_state_t *cpu, unsigned reg)
{
    if (reg == 31)
        return cpu->sp;
    return cpu->x[reg];
}

void cpu_write_gpr_or_sp(cpu_state_t *cpu, unsigned reg, uint64_t val)
{
    if (reg == 31)
        cpu->sp = val;
    else
        cpu->x[reg] = val;
}
