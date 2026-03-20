## @file
#  RosettaNext Platform Description File
#
#  AArch64 (Apple Silicon) system-level emulator. Produces three EFI modules:
#    - aarch64emu-loader.efi  (UEFI Application - boot entry)
#    - aarch64emu-cpu.efi     (DXE Driver - DBT engine)
#    - aarch64emu-dev.efi     (DXE Driver - device/MMU emulation)
#
#  Copyright (c) 2024-2026, RosettaNext Contributors. All rights reserved.
#  SPDX-License-Identifier: BSD-3-Clause
##

[Defines]
  PLATFORM_NAME           = RosettaNextPkg
  PLATFORM_GUID           = 4A8B9C0D-1E2F-3A4B-5C6D-7E8F90A1B2C3
  PLATFORM_VERSION        = 0.3.0
  DSC_SPECIFICATION       = 0x00010005
  SUPPORTED_ARCHITECTURES = X64|AARCH64|RISCV64|LOONGARCH64
  BUILD_TARGETS           = DEBUG|RELEASE|NOOPT
  OUTPUT_DIRECTORY        = Build/RosettaNextPkg

  SKUID_IDENTIFIER        = DEFAULT

[LibraryClasses]
  UefiApplicationEntryPoint|MdePkg/Library/UefiApplicationEntryPoint/UefiApplicationEntryPoint.inf
  UefiDriverEntryPoint|MdePkg/Library/UefiDriverEntryPoint/UefiDriverEntryPoint.inf
  UefiBootServicesTableLib|MdePkg/Library/UefiBootServicesTableLib/UefiBootServicesTableLib.inf
  UefiRuntimeServicesTableLib|MdePkg/Library/UefiRuntimeServicesTableLib/UefiRuntimeServicesTableLib.inf
  UefiLib|MdePkg/Library/UefiLib/UefiLib.inf
  BaseLib|MdePkg/Library/BaseLib/BaseLib.inf
  BaseMemoryLib|MdePkg/Library/BaseMemoryLib/BaseMemoryLib.inf
  MemoryAllocationLib|MdePkg/Library/UefiMemoryAllocationLib/UefiMemoryAllocationLib.inf
  PrintLib|MdePkg/Library/BasePrintLib/BasePrintLib.inf
  DebugLib|MdePkg/Library/UefiDebugLibConOut/UefiDebugLibConOut.inf
  DebugPrintErrorLevelLib|MdePkg/Library/BaseDebugPrintErrorLevelLib/BaseDebugPrintErrorLevelLib.inf
  DevicePathLib|MdePkg/Library/UefiDevicePathLib/UefiDevicePathLib.inf
  PcdLib|MdePkg/Library/BasePcdLibNull/BasePcdLibNull.inf
  RegisterFilterLib|MdePkg/Library/RegisterFilterLibNull/RegisterFilterLibNull.inf
  AArch64EmuLib|RosettaNextPkg/Library/AArch64EmuLib/AArch64EmuLib.inf

[LibraryClasses.common.UEFI_APPLICATION]
  UefiApplicationEntryPoint|MdePkg/Library/UefiApplicationEntryPoint/UefiApplicationEntryPoint.inf

[LibraryClasses.common.DXE_DRIVER]
  UefiDriverEntryPoint|MdePkg/Library/UefiDriverEntryPoint/UefiDriverEntryPoint.inf

[Components]
  RosettaNextPkg/Library/AArch64EmuLib/AArch64EmuLib.inf
  RosettaNextPkg/Loader/AArch64EmuLoader/AArch64EmuLoader.inf
  RosettaNextPkg/CpuEmu/AArch64EmuCpu/AArch64EmuCpu.inf
  RosettaNextPkg/DevEmu/AArch64EmuDev/AArch64EmuDev.inf

[BuildOptions]
  GCC:*_*_*_CC_FLAGS = -DROSETTA_UEFI_BUILD=1
  MSFT:*_*_*_CC_FLAGS = /DROSETTA_UEFI_BUILD=1

  GCC:DEBUG_*_*_CC_FLAGS   = -DROSETTA_DEBUG=1
  GCC:RELEASE_*_*_CC_FLAGS = -DNDEBUG=1
