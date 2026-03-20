/*
 * UEFI DXE driver entry point for aarch64emu-dev.efi
 *
 * Initializes the device/MMU emulation module and installs
 * EMU_DEVICE_PROTOCOL onto a new handle.
 */

#include "Aarch64Emu/UefiCompat.h"
#include "Aarch64Emu/Protocol/AArch64EmuDevice.h"
#include "Aarch64Emu/Log.h"

#ifdef ROSETTA_UEFI_BUILD

static EMU_DEVICE_PROTOCOL  mDevProtocol;
static EFI_HANDLE           mDevHandle = NULL;

static EFI_GUID gAArch64EmuDeviceProtocolGuid_Local =
    AARCH64_EMU_DEVICE_PROTOCOL_GUID;

EFI_STATUS
EFIAPI
AArch64EmuDevDriverEntry(
    IN EFI_HANDLE        ImageHandle,
    IN EFI_SYSTEM_TABLE  *SystemTable
    )
{
    rosetta_status_t St;

    St = AArch64EmuDeviceModuleInit(&mDevProtocol);
    if (St != ROSETTA_OK) {
        DEBUG((DEBUG_ERROR, "AArch64EmuDev: Module init failed: %d\n", St));
        return EFI_UNSUPPORTED;
    }

    EFI_STATUS Status = gBS->InstallMultipleProtocolInterfaces(
        &mDevHandle,
        &gAArch64EmuDeviceProtocolGuid_Local,
        &mDevProtocol,
        NULL
        );
    if (EFI_ERROR(Status)) {
        DEBUG((DEBUG_ERROR, "AArch64EmuDev: Failed to install protocol: %r\n", Status));
        mDevProtocol.Destroy(&mDevProtocol);
        return Status;
    }

    DEBUG((DEBUG_INFO, "AArch64EmuDev: Protocol installed (rev %u)\n",
           mDevProtocol.revision));
    return EFI_SUCCESS;
}

#endif /* ROSETTA_UEFI_BUILD */
