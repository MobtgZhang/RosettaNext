#include "Aarch64Emu/Protocol/AArch64EmuLoader.h"
#include "Aarch64Emu/Protocol/AArch64EmuCpu.h"
#include "Aarch64Emu/Protocol/AArch64EmuDevice.h"
#include "Aarch64Emu/UefiBoot.h"
#include "Aarch64Emu/Device.h"
#include "Aarch64Emu/CpuState.h"
#include "Aarch64Emu/Decoder.h"
#include "Aarch64Emu/Ir.h"
#include "Aarch64Emu/Translator.h"
#include "Aarch64Emu/Memory.h"
#include "Aarch64Emu/Exec.h"
#include "Aarch64Emu/Log.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int run_self_test(void)
{
    printf("=== RosettaNext Self-Test (Three-Module Architecture) ===\n\n");

    printf("[1] CPU state... ");
    cpu_state_t *cpu = cpu_state_create();
    if (!cpu) { printf("FAIL\n"); return 1; }
    cpu->x[0] = 0x1234;
    cpu->x[1] = 0x5678;
    if (cpu_read_gpr(cpu, 0) != 0x1234 || cpu_read_gpr(cpu, 31) != 0) {
        printf("FAIL\n"); return 1;
    }
    printf("OK\n");

    printf("[2] Decoder... ");
    aarch64_insn_t insn;
    if (aarch64_decode(0x8B020020, &insn) != ROSETTA_OK ||
        insn.opcode != OP_ADD || insn.rd != 0 || insn.rn != 1 || insn.rm != 2) {
        printf("FAIL (ADD X0,X1,X2)\n"); return 1;
    }
    if (aarch64_decode(0xD2800540, &insn) != ROSETTA_OK ||
        insn.opcode != OP_MOVZ || insn.imm != 42) {
        printf("FAIL (MOVZ X0, #42)\n"); return 1;
    }
    if (aarch64_decode(0xD1004083, &insn) != ROSETTA_OK ||
        insn.opcode != OP_SUB || insn.rd != 3 || insn.rn != 4) {
        printf("FAIL (SUB X3, X4, #16)\n"); return 1;
    }
    if (aarch64_decode(0xD65F03C0, &insn) != ROSETTA_OK ||
        insn.opcode != OP_RET) {
        printf("FAIL (RET)\n"); return 1;
    }
    if (aarch64_decode(0xD503201F, &insn) != ROSETTA_OK ||
        insn.opcode != OP_NOP) {
        printf("FAIL (NOP)\n"); return 1;
    }
    printf("OK\n");

    printf("[3] IR builder... ");
    ir_block_t blk;
    ir_block_init(&blk, 0x1000);
    ir_operand_t t0 = ir_temp_new(&blk);
    ir_operand_t t1 = ir_temp_new(&blk);
    ir_operand_t t2 = ir_temp_new(&blk);
    ir_operand_t none = { .type = IR_OPERAND_NONE };
    ir_emit(&blk, IR_MOVI, t0, ir_imm(100), none, 64);
    ir_emit(&blk, IR_MOVI, t1, ir_imm(200), none, 64);
    ir_emit(&blk, IR_ADD, t2, t0, t1, 64);
    if (blk.num_ops != 3) { printf("FAIL\n"); return 1; }
    printf("OK\n");

    printf("[4] Translator... ");
    guest_memory_t mem;
    guest_memory_init(&mem, cpu);
    guest_memory_add_ram(&mem, 0, 0x2000, "test-ram");

    guest_phys_write32(&mem, 0x1000, 0xD2800540);
    guest_phys_write32(&mem, 0x1004, 0xD2800741);
    guest_phys_write32(&mem, 0x1008, 0x8B010002);
    guest_phys_write32(&mem, 0x100C, 0xD65F03C0);

    ir_block_t test_blk;
    translator_t trans;
    translator_init(&trans, cpu, &test_blk);
    printf("OK (setup)\n");

    printf("[5] Memory... ");
    guest_phys_write64(&mem, 0, 0xDEADBEEFCAFEBABEULL);
    if (guest_phys_read64(&mem, 0) != 0xDEADBEEFCAFEBABEULL) {
        printf("FAIL\n"); return 1;
    }
    guest_phys_write8(&mem, 100, 0x42);
    if (guest_phys_read8(&mem, 100) != 0x42) {
        printf("FAIL\n"); return 1;
    }
    printf("OK\n");

    printf("[6] Device tree... ");
    dt_node_t *dt = devtree_create_apple_silicon();
    if (!dt || dt->num_children == 0) { printf("FAIL\n"); return 1; }
    printf("OK (%zu children)\n", dt->num_children);
    devtree_dump(dt, 0);
    devtree_destroy(dt);

    printf("[7] Protocol interfaces... ");
    EMU_CPU_PROTOCOL cpu_proto;
    EMU_DEVICE_PROTOCOL dev_proto;
    if (AArch64EmuCpuModuleInit(&cpu_proto) != ROSETTA_OK) {
        printf("FAIL (cpu module)\n"); return 1;
    }
    if (AArch64EmuDeviceModuleInit(&dev_proto) != ROSETTA_OK) {
        printf("FAIL (dev module)\n"); return 1;
    }
    cpu_proto.Destroy(&cpu_proto);
    dev_proto.Destroy(&dev_proto);
    printf("OK\n");

    guest_memory_destroy(&mem);
    cpu_state_destroy(cpu);

    (void)t2;
    (void)trans;

    printf("\n=== All tests passed ===\n");
    return 0;
}

int emu_loader_run_self_test(void)
{
    return run_self_test();
}

rosetta_status_t emu_loader_run(emu_loader_context_t *ctx)
{
    emu_module_config_t *cfg = &ctx->config;
    EMU_CPU_PROTOCOL *cpu_proto = &ctx->cpu_protocol;
    EMU_DEVICE_PROTOCOL *dev_proto = &ctx->dev_protocol;

    cpu_state_t *cpu = cpu_proto->GetCpuState(cpu_proto);

    rosetta_status_t st = dev_proto->Init(dev_proto, cpu);
    if (st != ROSETTA_OK) { LOG_FATAL("Failed to init device module"); }

    st = dev_proto->AddRam(dev_proto, cfg->ram_base, cfg->ram_size, "main-ram");
    if (st != ROSETTA_OK) { LOG_FATAL("Failed to allocate RAM"); }

    st = dev_proto->AddRam(dev_proto, UEFI_FIRMWARE_BASE, UEFI_FIRMWARE_SIZE, "uefi-firmware");
    if (st != ROSETTA_OK) { LOG_FATAL("Failed to allocate UEFI firmware region"); }

    if (cfg->image_file) {
        st = dev_proto->LoadImage(dev_proto, cfg->entry_point, cfg->image_file);
        if (st != ROSETTA_OK) { LOG_FATAL("Failed to load image: %s", cfg->image_file); }
    }

    st = dev_proto->InitDevices(dev_proto);
    if (st != ROSETTA_OK) { LOG_FATAL("Failed to initialize devices"); }

    st = dev_proto->InitUefi(dev_proto, cfg->ram_base, cfg->ram_size);
    if (st != ROSETTA_OK) { LOG_FATAL("Failed to install UEFI tables"); }

    dt_node_t *devtree = dev_proto->CreateDeviceTree(dev_proto);
    if (cfg->log_level <= LOG_DEBUG && devtree)
        devtree_dump(devtree, 0);

    cpu->pc = cfg->entry_point;
    cpu->sp = cfg->ram_base + cfg->ram_size - 0x1000;
    cpu->x[0] = 0;
    cpu->x[1] = UEFI_SYSTEM_TABLE_ADDR;

    LOG_INFO("Entry point: 0x%lx (UEFI ST @ 0x%lx)", cpu->pc, (uint64_t)UEFI_SYSTEM_TABLE_ADDR);
    LOG_INFO("Stack:       0x%lx", cpu->sp);
    LOG_INFO("RAM:         0x%lx - 0x%lx (%luMB)",
             cfg->ram_base, cfg->ram_base + cfg->ram_size - 1,
             cfg->ram_size / (1024 * 1024));

    exec_engine_t engine;
    guest_memory_t *mem = dev_proto->GetMemory(dev_proto);
    device_manager_t *devices = dev_proto->GetDeviceManager(dev_proto);

    st = exec_engine_init(&engine, cpu, mem, devices);
    if (st != ROSETTA_OK) { LOG_FATAL("Failed to init execution engine"); }

    engine.single_step = cfg->single_step;
    engine.max_insns = cfg->max_insns;

    uefi_firmware_t *uefi = dev_proto->GetUefi(dev_proto);
    exec_set_uefi_context(uefi);

    LOG_INFO("Starting emulation (UEFI boot, three-module arch)...");
    st = exec_engine_run(&engine);

    cpu_proto->DumpCpuState(cpu_proto);

    exec_engine_destroy(&engine);
    if (devtree) devtree_destroy(devtree);

    return st;
}

int main(int argc, char *argv[])
{
    emu_loader_context_t loader;
    emu_loader_init(&loader);

    rosetta_status_t st = emu_loader_parse_config(&loader, argc, argv);
    if (st == (rosetta_status_t)-1) {
        log_init(LOG_INFO, NULL);
        int ret = emu_loader_run_self_test();
        log_shutdown();
        return ret;
    }
    if (st == (rosetta_status_t)-2) {
        return 0;
    }
    if (st != ROSETTA_OK) {
        return 1;
    }

    log_init((log_level_t)loader.config.log_level, NULL);

    const char *host_arch_name = "unknown";
#if defined(ROSETTA_HOST_X86_64)
    host_arch_name = "x86-64";
#elif defined(ROSETTA_HOST_AARCH64)
    host_arch_name = "AArch64";
#elif defined(ROSETTA_HOST_LOONG64)
    host_arch_name = "LoongArch64";
#elif defined(ROSETTA_HOST_RISCV64)
    host_arch_name = "RISC-V 64";
#endif
    (void)host_arch_name;
    LOG_INFO("RosettaNext v0.3.0 - AArch64 System Emulator (Three-Module Architecture)");
    LOG_INFO("Host architecture: %s", host_arch_name);

    st = emu_loader_load_modules(&loader);
    if (st != ROSETTA_OK) {
        LOG_FATAL("Module loading failed");
    }

    if (!loader.config.image_file) {
        LOG_ERROR("No image file specified. Use -h for help, or -t for self-test.");
        emu_loader_destroy(&loader);
        log_shutdown();
        return 1;
    }

    st = emu_loader_run(&loader);

    emu_loader_destroy(&loader);
    log_shutdown();

    return (st == ROSETTA_OK) ? 0 : 1;
}
