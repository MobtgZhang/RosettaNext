/*
 * UEFI entry point for aarch64emu-loader.efi
 *
 * When built with EDK2, this is the EFI_APPLICATION entry point.
 * It locates the CPU and Device protocol drivers, wires them together,
 * and runs the emulation boot sequence.
 */

#include "Aarch64Emu/UefiCompat.h"
#include "Aarch64Emu/Protocol/AArch64EmuLoader.h"
#include "Aarch64Emu/Protocol/AArch64EmuCpu.h"
#include "Aarch64Emu/Protocol/AArch64EmuDevice.h"
#include "Aarch64Emu/Log.h"

#ifdef ROSETTA_UEFI_BUILD

static EFI_GUID gAArch64EmuCpuProtocolGuid_Local =
    AARCH64_EMU_CPU_PROTOCOL_GUID;
static EFI_GUID gAArch64EmuDeviceProtocolGuid_Local =
    AARCH64_EMU_DEVICE_PROTOCOL_GUID;

EFI_STATUS
EFIAPI
UefiLoaderEntry(
    IN EFI_HANDLE        ImageHandle,
    IN EFI_SYSTEM_TABLE  *SystemTable
    )
{
    EFI_STATUS          Status;
    EMU_CPU_PROTOCOL    *CpuProtocol    = NULL;
    EMU_DEVICE_PROTOCOL *DeviceProtocol = NULL;

    DEBUG((DEBUG_INFO, "RosettaNext Loader: Starting...\n"));

    Status = gBS->LocateProtocol(
        &gAArch64EmuCpuProtocolGuid_Local,
        NULL,
        (VOID **)&CpuProtocol
        );
    if (EFI_ERROR(Status)) {
        DEBUG((DEBUG_ERROR, "RosettaNext: Failed to locate CPU protocol: %r\n", Status));
        return Status;
    }

    Status = gBS->LocateProtocol(
        &gAArch64EmuDeviceProtocolGuid_Local,
        NULL,
        (VOID **)&DeviceProtocol
        );
    if (EFI_ERROR(Status)) {
        DEBUG((DEBUG_ERROR, "RosettaNext: Failed to locate Device protocol: %r\n", Status));
        return Status;
    }

    DEBUG((DEBUG_INFO, "RosettaNext Loader: CPU and Device protocols located.\n"));

    cpu_state_t *Cpu = CpuProtocol->GetCpuState(CpuProtocol);
    if (Cpu == NULL) {
        return EFI_OUT_OF_RESOURCES;
    }

    rosetta_status_t St = DeviceProtocol->Init(DeviceProtocol, Cpu);
    if (St != ROSETTA_OK) {
        DEBUG((DEBUG_ERROR, "RosettaNext: Device init failed: %d\n", St));
        return EFI_UNSUPPORTED;
    }

    DEBUG((DEBUG_INFO, "RosettaNext Loader: Emulation environment ready.\n"));
    return EFI_SUCCESS;
}

#endif /* ROSETTA_UEFI_BUILD */
