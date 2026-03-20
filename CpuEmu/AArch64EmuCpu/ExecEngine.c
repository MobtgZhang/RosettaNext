#include "Aarch64Emu/Exec.h"
#include "Aarch64Emu/Translator.h"
#include "Aarch64Emu/Ir.h"
#include "Aarch64Emu/Decoder.h"
#include "Aarch64Emu/UefiBoot.h"
#include "Aarch64Emu/Log.h"
#include <string.h>

static uefi_firmware_t *g_uefi;

void exec_set_uefi_context(void *uefi)
{
    g_uefi = (uefi_firmware_t *)uefi;
}

void rosetta_helper_dispatch(cpu_state_t *cpu, uint64_t opcode,
                             uint64_t arg1, uint64_t arg2)
{
    (void)arg2;
    if (opcode == OP_SMC || opcode == OP_HVC) {
        if (g_uefi) {
            uefi_handle_smc(g_uefi, arg1,
                           &cpu->x[0], &cpu->x[1], &cpu->x[2], &cpu->x[3],
                           &cpu->x[4], &cpu->x[5], &cpu->x[6], &cpu->x[7]);
        }
        return;
    }
    /* MSR/MRS 等其它 helper 可在此扩展 */
}

/* 从 guest 内存读取 32 位指令的回调 */
typedef struct {
    guest_memory_t *mem;
    cpu_state_t    *cpu;
} read_ctx_t;

static uint32_t guest_read32_cb(guest_addr_t addr, void *opaque)
{
    read_ctx_t *ctx = (read_ctx_t *)opaque;
    return guest_phys_read32(ctx->mem, (phys_addr_t)addr);
}

rosetta_status_t exec_engine_init(exec_engine_t *eng, cpu_state_t *cpu,
                                  guest_memory_t *mem,
                                  device_manager_t *devices)
{
    memset(eng, 0, sizeof(*eng));
    eng->cpu = cpu;
    eng->mem = mem;
    eng->devices = devices;
    eng->helper_fn = rosetta_helper_dispatch;
    eng->state = EXEC_HALTED;

    rosetta_status_t st = tcache_init(&eng->tcache, TCACHE_DEFAULT_SIZE);
    if (st != ROSETTA_OK)
        return st;

    st = backend_create(&eng->backend);
    if (st != ROSETTA_OK) {
        tcache_destroy(&eng->tcache);
        return st;
    }

    LOG_INFO("Execution engine initialized");
    return ROSETTA_OK;
}

void exec_engine_destroy(exec_engine_t *eng)
{
    tcache_destroy(&eng->tcache);
    backend_destroy(&eng->backend);
}

rosetta_status_t exec_engine_step(exec_engine_t *eng)
{
    cpu_state_t *cpu = eng->cpu;

    /* 查找翻译缓存 */
    tc_entry_t *entry = tcache_lookup(&eng->tcache, cpu->pc);

    if (!entry) {
        /* 翻译新块 */
        ir_block_t blk;
        translator_t trans;
        translator_init(&trans, cpu, &blk);

        read_ctx_t rctx = { .mem = eng->mem, .cpu = cpu };
        rosetta_status_t st = translator_translate_block(
            &trans, cpu->pc, guest_read32_cb, &rctx);

        if (st != ROSETTA_OK) {
            LOG_ERROR("Translation failed at PC=0x%lx", cpu->pc);
            return st;
        }

        /* 编译为宿主机代码 */
        size_t est_size = blk.num_ops * 16;
        void *code_buf = tcache_alloc_code(&eng->tcache, est_size);
        code_buffer_t cb;
        code_buffer_init(&cb, code_buf, est_size);

        void *helper_ptr;
        *(rosetta_helper_fn *)&helper_ptr = eng->helper_fn;
        st = backend_compile(&eng->backend, &blk, &cb, helper_ptr);
        if (st != ROSETTA_OK) {
            LOG_ERROR("Backend compilation failed at PC=0x%lx", cpu->pc);
            return st;
        }

        tcache_insert(&eng->tcache, cpu->pc, code_buf,
                      code_buffer_size(&cb), blk.guest_insn_count);
        entry = tcache_lookup(&eng->tcache, cpu->pc);
    }

    if (entry && entry->host_code) {
        /* 执行已翻译的代码 */
        typedef void (*jit_fn)(cpu_state_t *);
        jit_fn fn;
        memcpy(&fn, &entry->host_code, sizeof(fn));
        fn(cpu);
        entry->exec_count++;
        cpu->insn_count += entry->guest_insn_count;
        cpu->cycle_count += entry->guest_insn_count;
    }

    return ROSETTA_OK;
}

rosetta_status_t exec_engine_run(exec_engine_t *eng)
{
    eng->state = EXEC_RUNNING;

    LOG_INFO("Starting execution at PC=0x%lx", eng->cpu->pc);

    while (eng->state == EXEC_RUNNING) {
        if (eng->cpu->halted) {
            eng->state = EXEC_HALTED;
            break;
        }

        rosetta_status_t st = exec_engine_step(eng);
        if (st != ROSETTA_OK) {
            eng->state = EXEC_EXCEPTION;
            return st;
        }

        /* 检查中断 */
        if (eng->cpu->irq_pending && !eng->cpu->pstate.I) {
            exec_engine_handle_exception(eng, 0x80);
        }

        /* 周期性更新设备 */
        if (eng->devices && (eng->cpu->cycle_count % 1000) == 0) {
            device_manager_tick(eng->devices, eng->cpu->cycle_count);
        }

        if (eng->max_insns > 0 && eng->cpu->insn_count >= eng->max_insns) {
            eng->state = EXEC_EXIT;
            break;
        }

        if (eng->single_step) {
            eng->state = EXEC_BREAKPOINT;
            break;
        }
    }

    LOG_INFO("Execution stopped: state=%d, insns=%lu",
             eng->state, eng->cpu->insn_count);
    return ROSETTA_OK;
}

void exec_engine_halt(exec_engine_t *eng)
{
    eng->state = EXEC_HALTED;
    eng->cpu->halted = true;
}

rosetta_status_t exec_engine_handle_exception(exec_engine_t *eng,
                                              uint32_t exception_type)
{
    cpu_state_t *cpu = eng->cpu;

    /* 保存当前状态 */
    cpu->elr_el1 = cpu->pc;
    cpu->spsr_el1 = 0;
    if (cpu->pstate.N) cpu->spsr_el1 |= (1ULL << 31);
    if (cpu->pstate.Z) cpu->spsr_el1 |= (1ULL << 30);
    if (cpu->pstate.C) cpu->spsr_el1 |= (1ULL << 29);
    if (cpu->pstate.V) cpu->spsr_el1 |= (1ULL << 28);

    cpu->esr_el1 = exception_type << 26;

    /* 跳转到异常向量表 */
    uint64_t vbar = cpu->vbar_el1;
    uint64_t offset;

    if (cpu->pstate.el == EL1) {
        /* 同级异常, 使用 SP_ELx */
        offset = cpu->pstate.sp_sel ? 0x200 : 0x000;
    } else {
        /* 从低级别（EL0）到 EL1 */
        offset = 0x400;
    }

    cpu->pc = vbar + offset;
    cpu->pstate.el = EL1;
    cpu->pstate.I = true;
    cpu->pstate.D = true;

    /* 使翻译缓存失效（PC 可能已变化） */
    LOG_DEBUG("Exception 0x%x: PC -> 0x%lx", exception_type, cpu->pc);

    return ROSETTA_OK;
}
