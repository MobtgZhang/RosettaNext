/*
 * UEFI DXE driver entry point for aarch64emu-cpu.efi
 *
 * Initializes the CPU emulation module and installs
 * EMU_CPU_PROTOCOL onto a new handle.
 */

#include "Aarch64Emu/UefiCompat.h"
#include "Aarch64Emu/Protocol/AArch64EmuCpu.h"
#include "Aarch64Emu/Log.h"

#ifdef ROSETTA_UEFI_BUILD

static EMU_CPU_PROTOCOL  mCpuProtocol;
static EFI_HANDLE        mCpuHandle = NULL;

static EFI_GUID gAArch64EmuCpuProtocolGuid_Local =
    AARCH64_EMU_CPU_PROTOCOL_GUID;

EFI_STATUS
EFIAPI
AArch64EmuCpuDriverEntry(
    IN EFI_HANDLE        ImageHandle,
    IN EFI_SYSTEM_TABLE  *SystemTable
    )
{
    rosetta_status_t St;

    St = AArch64EmuCpuModuleInit(&mCpuProtocol);
    if (St != ROSETTA_OK) {
        DEBUG((DEBUG_ERROR, "AArch64EmuCpu: Module init failed: %d\n", St));
        return EFI_UNSUPPORTED;
    }

    EFI_STATUS Status = gBS->InstallMultipleProtocolInterfaces(
        &mCpuHandle,
        &gAArch64EmuCpuProtocolGuid_Local,
        &mCpuProtocol,
        NULL
        );
    if (EFI_ERROR(Status)) {
        DEBUG((DEBUG_ERROR, "AArch64EmuCpu: Failed to install protocol: %r\n", Status));
        mCpuProtocol.Destroy(&mCpuProtocol);
        return Status;
    }

    DEBUG((DEBUG_INFO, "AArch64EmuCpu: Protocol installed (rev %u)\n",
           mCpuProtocol.revision));
    return EFI_SUCCESS;
}

#endif /* ROSETTA_UEFI_BUILD */
