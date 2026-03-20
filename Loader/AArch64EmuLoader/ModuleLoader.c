#include "Aarch64Emu/Protocol/AArch64EmuLoader.h"
#include "Aarch64Emu/Protocol/AArch64EmuCpu.h"
#include "Aarch64Emu/Protocol/AArch64EmuDevice.h"
#include "Aarch64Emu/Log.h"
#include <string.h>

rosetta_status_t emu_loader_init(emu_loader_context_t *ctx)
{
    memset(ctx, 0, sizeof(*ctx));
    return ROSETTA_OK;
}

void emu_loader_destroy(emu_loader_context_t *ctx)
{
    if (ctx->modules_loaded) {
        ctx->cpu_protocol.Destroy(&ctx->cpu_protocol);
        ctx->dev_protocol.Destroy(&ctx->dev_protocol);
        ctx->modules_loaded = false;
    }
}

rosetta_status_t emu_loader_load_modules(emu_loader_context_t *ctx)
{
    rosetta_status_t st;

    LOG_INFO("Loading modules...");

    st = AArch64EmuCpuModuleInit(&ctx->cpu_protocol);
    if (st != ROSETTA_OK) {
        LOG_ERROR("Failed to initialize CPU module");
        return st;
    }
    LOG_INFO("  [OK] aarch64emu-cpu module loaded");

    st = AArch64EmuDeviceModuleInit(&ctx->dev_protocol);
    if (st != ROSETTA_OK) {
        LOG_ERROR("Failed to initialize Device module");
        return st;
    }
    LOG_INFO("  [OK] aarch64emu-dev module loaded");

    ctx->modules_loaded = true;
    return ROSETTA_OK;
}
