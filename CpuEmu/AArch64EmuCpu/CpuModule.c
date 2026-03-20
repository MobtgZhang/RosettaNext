#include "Aarch64Emu/Protocol/AArch64EmuCpu.h"
#include "Aarch64Emu/CpuState.h"
#include "Aarch64Emu/Exec.h"
#include "Aarch64Emu/Log.h"
#include <stdlib.h>
#include <string.h>

typedef struct cpu_module_private {
    cpu_state_t *cpu;
} cpu_module_private_t;

static rosetta_status_t cpu_init(EMU_CPU_PROTOCOL *self)
{
    cpu_module_private_t *priv = calloc(1, sizeof(cpu_module_private_t));
    if (!priv) return ROSETTA_ERR_NOMEM;
    priv->cpu = cpu_state_create();
    if (!priv->cpu) { free(priv); return ROSETTA_ERR_NOMEM; }
    self->private_data = priv;
    return ROSETTA_OK;
}

static void cpu_destroy(EMU_CPU_PROTOCOL *self)
{
    cpu_module_private_t *priv = (cpu_module_private_t *)self->private_data;
    if (priv) {
        if (priv->cpu) cpu_state_destroy(priv->cpu);
        free(priv);
        self->private_data = NULL;
    }
}

static rosetta_status_t cpu_reset(EMU_CPU_PROTOCOL *self)
{
    cpu_module_private_t *priv = (cpu_module_private_t *)self->private_data;
    if (priv && priv->cpu) cpu_state_reset(priv->cpu);
    return ROSETTA_OK;
}

static rosetta_status_t cpu_exec_step(EMU_CPU_PROTOCOL *self)
{
    (void)self;
    return ROSETTA_ERR_UNIMPL;
}

static rosetta_status_t cpu_exec_run(EMU_CPU_PROTOCOL *self)
{
    (void)self;
    return ROSETTA_ERR_UNIMPL;
}

static void cpu_halt(EMU_CPU_PROTOCOL *self)
{
    cpu_module_private_t *priv = (cpu_module_private_t *)self->private_data;
    if (priv && priv->cpu) priv->cpu->halted = true;
}

static cpu_state_t *cpu_get_state(EMU_CPU_PROTOCOL *self)
{
    cpu_module_private_t *priv = (cpu_module_private_t *)self->private_data;
    return priv ? priv->cpu : NULL;
}

static void cpu_dump_state(EMU_CPU_PROTOCOL *self)
{
    cpu_module_private_t *priv = (cpu_module_private_t *)self->private_data;
    if (priv && priv->cpu) cpu_state_dump(priv->cpu);
}

static rosetta_status_t cpu_translate_block(EMU_CPU_PROTOCOL *self,
    guest_addr_t guest_pc,
    uint32_t (*read_fn)(guest_addr_t addr, void *opaque), void *opaque)
{
    (void)self; (void)guest_pc; (void)read_fn; (void)opaque;
    return ROSETTA_ERR_UNIMPL;
}

static rosetta_status_t cpu_compile_block(EMU_CPU_PROTOCOL *self, void *helper_fn)
{
    (void)self; (void)helper_fn;
    return ROSETTA_ERR_UNIMPL;
}

static void cpu_flush_cache(EMU_CPU_PROTOCOL *self)
{
    (void)self;
}

rosetta_status_t AArch64EmuCpuModuleInit(EMU_CPU_PROTOCOL *protocol)
{
    memset(protocol, 0, sizeof(*protocol));
    protocol->revision = 1;
    protocol->Init = cpu_init;
    protocol->Destroy = cpu_destroy;
    protocol->Reset = cpu_reset;
    protocol->TranslateBlock = cpu_translate_block;
    protocol->CompileBlock = cpu_compile_block;
    protocol->ExecStep = cpu_exec_step;
    protocol->ExecRun = cpu_exec_run;
    protocol->Halt = cpu_halt;
    protocol->GetCpuState = cpu_get_state;
    protocol->DumpCpuState = cpu_dump_state;
    protocol->FlushTranslationCache = cpu_flush_cache;

    rosetta_status_t st = protocol->Init(protocol);
    if (st != ROSETTA_OK) return st;

    LOG_INFO("CPU module initialized (protocol revision %u)", protocol->revision);
    return ROSETTA_OK;
}
