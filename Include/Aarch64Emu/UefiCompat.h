#ifndef AARCH64_EMU_UEFI_COMPAT_H
#define AARCH64_EMU_UEFI_COMPAT_H

/*
 * UEFI compatibility layer
 *
 * When ROSETTA_UEFI_BUILD is defined, we compile against real EDK2 headers.
 * Otherwise, provide minimal UEFI type stubs for the native (POSIX) build,
 * so that UEFI entry points and protocol install code can coexist with the
 * CMake-based native binary.
 */

#ifdef ROSETTA_UEFI_BUILD

#include <Uefi.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/DebugLib.h>

#else /* Native (POSIX) build */

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

typedef uint64_t  UINTN;
typedef int64_t   INTN;
typedef uint64_t  EFI_STATUS;
typedef void     *EFI_HANDLE;
typedef uint16_t  CHAR16;
typedef uint8_t   BOOLEAN;
typedef void      VOID;
typedef uint32_t  UINT32;
typedef uint64_t  UINT64;

#define EFI_SUCCESS               0
#define EFI_INVALID_PARAMETER     ((EFI_STATUS)(0x8000000000000002ULL))
#define EFI_OUT_OF_RESOURCES      ((EFI_STATUS)(0x8000000000000009ULL))
#define EFI_UNSUPPORTED           ((EFI_STATUS)(0x8000000000000003ULL))

#define IN
#define OUT
#define OPTIONAL
#define EFIAPI

typedef struct {
    UINT32 Data1;
    uint16_t Data2;
    uint16_t Data3;
    uint8_t  Data4[8];
} EFI_GUID;

typedef struct _EFI_SYSTEM_TABLE {
    uint64_t placeholder;
} EFI_SYSTEM_TABLE;

typedef struct _EFI_BOOT_SERVICES {
    uint64_t placeholder;
} EFI_BOOT_SERVICES;

#define ASSERT(x) ((void)(x))

#endif /* ROSETTA_UEFI_BUILD */

#endif /* AARCH64_EMU_UEFI_COMPAT_H */
