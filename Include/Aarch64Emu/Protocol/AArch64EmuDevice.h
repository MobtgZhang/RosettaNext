#ifndef AARCH64_EMU_DEVICE_PROTOCOL_H
#define AARCH64_EMU_DEVICE_PROTOCOL_H

#include "Aarch64Emu/Types.h"
#include "Aarch64Emu/CpuState.h"

/*
 * AArch64 Device & MMU Emulation Protocol
 *
 * Defines the interface exposed by the aarch64emu-dev module.
 * Handles: guest memory, MMU, TLB, device emulation (AIC, Timer, UART, NVMe),
 * Apple system registers, PAC, device tree, and UEFI firmware.
 */

#define AARCH64_EMU_DEVICE_PROTOCOL_GUID \
    { 0xD4C3B2A1, 0xF6E5, 0x0987, { 0xBA, 0xDC, 0xFE, 0x10, 0x32, 0x54, 0x76, 0x98 } }

struct guest_memory;
typedef struct guest_memory guest_memory_t;

struct device_manager;
typedef struct device_manager device_manager_t;

struct uefi_firmware;
typedef struct uefi_firmware uefi_firmware_t;

struct dt_node;
typedef struct dt_node dt_node_t;

typedef struct emu_device_protocol EMU_DEVICE_PROTOCOL;

typedef rosetta_status_t (*EMU_DEV_INIT)(EMU_DEVICE_PROTOCOL *self, cpu_state_t *cpu);
typedef void (*EMU_DEV_DESTROY)(EMU_DEVICE_PROTOCOL *self);

/* Memory subsystem */
typedef rosetta_status_t (*EMU_DEV_ADD_RAM)(EMU_DEVICE_PROTOCOL *self,
    phys_addr_t base, size_t size, const char *name);
typedef rosetta_status_t (*EMU_DEV_LOAD_IMAGE)(EMU_DEVICE_PROTOCOL *self,
    phys_addr_t addr, const char *filename);
typedef uint32_t (*EMU_DEV_PHYS_READ32)(EMU_DEVICE_PROTOCOL *self, phys_addr_t addr);
typedef void (*EMU_DEV_PHYS_WRITE32)(EMU_DEVICE_PROTOCOL *self, phys_addr_t addr, uint32_t val);

/* Device subsystem */
typedef rosetta_status_t (*EMU_DEV_INIT_DEVICES)(EMU_DEVICE_PROTOCOL *self);
typedef void (*EMU_DEV_TICK)(EMU_DEVICE_PROTOCOL *self, uint64_t cycles);

/* UEFI subsystem */
typedef rosetta_status_t (*EMU_DEV_INIT_UEFI)(EMU_DEVICE_PROTOCOL *self,
    phys_addr_t ram_base, size_t ram_size);
typedef void (*EMU_DEV_HANDLE_SMC)(EMU_DEVICE_PROTOCOL *self, uint64_t service_id,
    uint64_t *x0, uint64_t *x1, uint64_t *x2, uint64_t *x3,
    uint64_t *x4, uint64_t *x5, uint64_t *x6, uint64_t *x7);

/* Device tree */
typedef dt_node_t *(*EMU_DEV_CREATE_DEVTREE)(EMU_DEVICE_PROTOCOL *self);

/* Accessors */
typedef guest_memory_t *(*EMU_DEV_GET_MEMORY)(EMU_DEVICE_PROTOCOL *self);
typedef device_manager_t *(*EMU_DEV_GET_DEVICES)(EMU_DEVICE_PROTOCOL *self);
typedef uefi_firmware_t *(*EMU_DEV_GET_UEFI)(EMU_DEVICE_PROTOCOL *self);

struct emu_device_protocol {
    uint32_t             revision;

    EMU_DEV_INIT             Init;
    EMU_DEV_DESTROY          Destroy;

    /* Memory */
    EMU_DEV_ADD_RAM          AddRam;
    EMU_DEV_LOAD_IMAGE       LoadImage;
    EMU_DEV_PHYS_READ32      PhysRead32;
    EMU_DEV_PHYS_WRITE32     PhysWrite32;

    /* Devices */
    EMU_DEV_INIT_DEVICES     InitDevices;
    EMU_DEV_TICK             Tick;

    /* UEFI */
    EMU_DEV_INIT_UEFI        InitUefi;
    EMU_DEV_HANDLE_SMC       HandleSmc;

    /* Device tree */
    EMU_DEV_CREATE_DEVTREE   CreateDeviceTree;

    /* Accessors */
    EMU_DEV_GET_MEMORY       GetMemory;
    EMU_DEV_GET_DEVICES      GetDeviceManager;
    EMU_DEV_GET_UEFI         GetUefi;

    void *private_data;
};

rosetta_status_t AArch64EmuDeviceModuleInit(EMU_DEVICE_PROTOCOL *protocol);

#endif /* AARCH64_EMU_DEVICE_PROTOCOL_H */
