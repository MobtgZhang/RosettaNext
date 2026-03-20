#ifndef AARCH64_EMU_LOADER_PROTOCOL_H
#define AARCH64_EMU_LOADER_PROTOCOL_H

#include "Aarch64Emu/Types.h"
#include "Aarch64Emu/Protocol/AArch64EmuCpu.h"
#include "Aarch64Emu/Protocol/AArch64EmuDevice.h"

/*
 * AArch64 Emulator Loader Protocol
 *
 * The top-level coordinator: parses configuration, loads CPU and Device
 * sub-modules, wires protocols together, and drives the boot sequence.
 *
 * Architecture (from MacOS.md):
 *
 *   UEFI Firmware
 *       │ loads
 *   aarch64emu-loader.efi  (this module)
 *       ├── EFI Module Loader (config · load sub-modules · pass Protocols)
 *       │ loads            │ loads
 *   aarch64emu-cpu.efi  aarch64emu-dev.efi
 */

typedef struct emu_module_config {
    const char *image_file;
    uint64_t    ram_size;
    uint64_t    ram_base;
    uint64_t    entry_point;
    bool        dump_ir;
    bool        single_step;
    uint64_t    max_insns;
    int         log_level;
} emu_module_config_t;

typedef struct emu_loader_context {
    emu_module_config_t   config;
    EMU_CPU_PROTOCOL      cpu_protocol;
    EMU_DEVICE_PROTOCOL   dev_protocol;
    bool                  modules_loaded;
} emu_loader_context_t;

rosetta_status_t emu_loader_init(emu_loader_context_t *ctx);
void             emu_loader_destroy(emu_loader_context_t *ctx);

rosetta_status_t emu_loader_parse_config(emu_loader_context_t *ctx,
                                         int argc, char *argv[]);

rosetta_status_t emu_loader_load_modules(emu_loader_context_t *ctx);

rosetta_status_t emu_loader_run(emu_loader_context_t *ctx);

int emu_loader_run_self_test(void);

#endif /* AARCH64_EMU_LOADER_PROTOCOL_H */
