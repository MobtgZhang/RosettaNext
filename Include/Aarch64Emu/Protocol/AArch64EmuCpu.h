#ifndef AARCH64_EMU_CPU_PROTOCOL_H
#define AARCH64_EMU_CPU_PROTOCOL_H

#include "Aarch64Emu/Types.h"
#include "Aarch64Emu/CpuState.h"
#include "Aarch64Emu/Ir.h"

/*
 * AArch64 CPU Emulation Protocol
 *
 * Defines the interface exposed by the aarch64emu-cpu module.
 * The Loader uses this protocol to drive translation and execution.
 * Modeled after UEFI Protocol patterns (cf. OpenCorePkg).
 */

#define AARCH64_EMU_CPU_PROTOCOL_GUID \
    { 0xA1B2C3D4, 0xE5F6, 0x7890, { 0xAB, 0xCD, 0xEF, 0x01, 0x23, 0x45, 0x67, 0x89 } }

typedef struct emu_cpu_protocol EMU_CPU_PROTOCOL;

typedef rosetta_status_t (*EMU_CPU_INIT)(EMU_CPU_PROTOCOL *self);
typedef void (*EMU_CPU_DESTROY)(EMU_CPU_PROTOCOL *self);
typedef rosetta_status_t (*EMU_CPU_RESET)(EMU_CPU_PROTOCOL *self);

typedef rosetta_status_t (*EMU_CPU_TRANSLATE_BLOCK)(
    EMU_CPU_PROTOCOL *self,
    guest_addr_t guest_pc,
    uint32_t (*read_fn)(guest_addr_t addr, void *opaque),
    void *opaque
);

typedef rosetta_status_t (*EMU_CPU_COMPILE_BLOCK)(
    EMU_CPU_PROTOCOL *self,
    void *helper_fn
);

typedef rosetta_status_t (*EMU_CPU_EXEC_STEP)(EMU_CPU_PROTOCOL *self);
typedef rosetta_status_t (*EMU_CPU_EXEC_RUN)(EMU_CPU_PROTOCOL *self);
typedef void (*EMU_CPU_HALT)(EMU_CPU_PROTOCOL *self);

typedef cpu_state_t *(*EMU_CPU_GET_STATE)(EMU_CPU_PROTOCOL *self);
typedef void (*EMU_CPU_DUMP_STATE)(EMU_CPU_PROTOCOL *self);

typedef void (*EMU_CPU_FLUSH_CACHE)(EMU_CPU_PROTOCOL *self);

struct emu_cpu_protocol {
    uint32_t             revision;

    EMU_CPU_INIT             Init;
    EMU_CPU_DESTROY          Destroy;
    EMU_CPU_RESET            Reset;

    EMU_CPU_TRANSLATE_BLOCK  TranslateBlock;
    EMU_CPU_COMPILE_BLOCK    CompileBlock;

    EMU_CPU_EXEC_STEP        ExecStep;
    EMU_CPU_EXEC_RUN         ExecRun;
    EMU_CPU_HALT             Halt;

    EMU_CPU_GET_STATE        GetCpuState;
    EMU_CPU_DUMP_STATE       DumpCpuState;

    EMU_CPU_FLUSH_CACHE      FlushTranslationCache;

    /* Internal state - opaque to caller */
    void *private_data;
};

/* Module entry point: returns populated protocol */
rosetta_status_t AArch64EmuCpuModuleInit(EMU_CPU_PROTOCOL *protocol);

#endif /* AARCH64_EMU_CPU_PROTOCOL_H */
