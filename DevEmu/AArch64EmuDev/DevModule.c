#include "Aarch64Emu/Protocol/AArch64EmuDevice.h"
#include "Aarch64Emu/Memory.h"
#include "Aarch64Emu/Device.h"
#include "Aarch64Emu/UefiBoot.h"
#include "Aarch64Emu/Log.h"
#include <stdlib.h>
#include <string.h>

typedef struct dev_module_private {
    guest_memory_t   mem;
    device_manager_t devices;
    uefi_firmware_t  uefi;
    device_t         aic_dev;
    device_t         timer_dev;
    device_t         uart_dev;
    device_t         nvme_dev;
    dt_node_t       *devtree;
    bool             mem_initialized;
    bool             devices_initialized;
    bool             uefi_initialized;
} dev_module_private_t;

static rosetta_status_t dev_init(EMU_DEVICE_PROTOCOL *self, cpu_state_t *cpu)
{
    dev_module_private_t *priv = (dev_module_private_t *)self->private_data;
    rosetta_status_t st = guest_memory_init(&priv->mem, cpu);
    if (st != ROSETTA_OK) return st;
    priv->mem_initialized = true;
    return ROSETTA_OK;
}

static void dev_destroy(EMU_DEVICE_PROTOCOL *self)
{
    dev_module_private_t *priv = (dev_module_private_t *)self->private_data;
    if (priv) {
        if (priv->devtree) { devtree_destroy(priv->devtree); priv->devtree = NULL; }
        if (priv->uefi_initialized) uefi_firmware_destroy(&priv->uefi);
        if (priv->devices_initialized) device_manager_destroy(&priv->devices);
        if (priv->mem_initialized) guest_memory_destroy(&priv->mem);
        free(priv);
        self->private_data = NULL;
    }
}

static rosetta_status_t dev_add_ram(EMU_DEVICE_PROTOCOL *self,
    phys_addr_t base, size_t size, const char *name)
{
    dev_module_private_t *priv = (dev_module_private_t *)self->private_data;
    return guest_memory_add_ram(&priv->mem, base, size, name);
}

static rosetta_status_t dev_load_image(EMU_DEVICE_PROTOCOL *self,
    phys_addr_t addr, const char *filename)
{
    dev_module_private_t *priv = (dev_module_private_t *)self->private_data;
    return guest_memory_load_image(&priv->mem, addr, filename);
}

static uint32_t dev_phys_read32(EMU_DEVICE_PROTOCOL *self, phys_addr_t addr)
{
    dev_module_private_t *priv = (dev_module_private_t *)self->private_data;
    return guest_phys_read32(&priv->mem, addr);
}

static void dev_phys_write32(EMU_DEVICE_PROTOCOL *self, phys_addr_t addr, uint32_t val)
{
    dev_module_private_t *priv = (dev_module_private_t *)self->private_data;
    guest_phys_write32(&priv->mem, addr, val);
}

static rosetta_status_t dev_init_devices(EMU_DEVICE_PROTOCOL *self)
{
    dev_module_private_t *priv = (dev_module_private_t *)self->private_data;

    device_manager_init(&priv->devices, &priv->mem);

    aic_create(&priv->aic_dev, &priv->mem);
    apple_timer_create(&priv->timer_dev, &priv->mem);
    uart_create(&priv->uart_dev, &priv->mem);
    nvme_create(&priv->nvme_dev, &priv->mem);

    device_manager_register(&priv->devices, &priv->aic_dev);
    device_manager_register(&priv->devices, &priv->timer_dev);
    device_manager_register(&priv->devices, &priv->uart_dev);
    device_manager_register(&priv->devices, &priv->nvme_dev);

    priv->devices_initialized = true;
    return ROSETTA_OK;
}

static void dev_tick(EMU_DEVICE_PROTOCOL *self, uint64_t cycles)
{
    dev_module_private_t *priv = (dev_module_private_t *)self->private_data;
    device_manager_tick(&priv->devices, cycles);
}

static rosetta_status_t dev_init_uefi(EMU_DEVICE_PROTOCOL *self,
    phys_addr_t ram_base, size_t ram_size)
{
    dev_module_private_t *priv = (dev_module_private_t *)self->private_data;
    uefi_firmware_init(&priv->uefi, &priv->mem);
    uefi_setup_memory_map(&priv->uefi, ram_base, ram_size);
    rosetta_status_t st = uefi_install_all(&priv->uefi);
    if (st == ROSETTA_OK) priv->uefi_initialized = true;
    return st;
}

static void dev_handle_smc(EMU_DEVICE_PROTOCOL *self, uint64_t service_id,
    uint64_t *x0, uint64_t *x1, uint64_t *x2, uint64_t *x3,
    uint64_t *x4, uint64_t *x5, uint64_t *x6, uint64_t *x7)
{
    dev_module_private_t *priv = (dev_module_private_t *)self->private_data;
    uefi_handle_smc(&priv->uefi, service_id, x0, x1, x2, x3, x4, x5, x6, x7);
}

static dt_node_t *dev_create_devtree(EMU_DEVICE_PROTOCOL *self)
{
    dev_module_private_t *priv = (dev_module_private_t *)self->private_data;
    priv->devtree = devtree_create_apple_silicon();
    return priv->devtree;
}

static guest_memory_t *dev_get_memory(EMU_DEVICE_PROTOCOL *self)
{
    dev_module_private_t *priv = (dev_module_private_t *)self->private_data;
    return &priv->mem;
}

static device_manager_t *dev_get_devices(EMU_DEVICE_PROTOCOL *self)
{
    dev_module_private_t *priv = (dev_module_private_t *)self->private_data;
    return &priv->devices;
}

static uefi_firmware_t *dev_get_uefi(EMU_DEVICE_PROTOCOL *self)
{
    dev_module_private_t *priv = (dev_module_private_t *)self->private_data;
    return &priv->uefi;
}

rosetta_status_t AArch64EmuDeviceModuleInit(EMU_DEVICE_PROTOCOL *protocol)
{
    memset(protocol, 0, sizeof(*protocol));
    protocol->revision = 1;

    dev_module_private_t *priv = calloc(1, sizeof(dev_module_private_t));
    if (!priv) return ROSETTA_ERR_NOMEM;
    protocol->private_data = priv;

    protocol->Init = dev_init;
    protocol->Destroy = dev_destroy;
    protocol->AddRam = dev_add_ram;
    protocol->LoadImage = dev_load_image;
    protocol->PhysRead32 = dev_phys_read32;
    protocol->PhysWrite32 = dev_phys_write32;
    protocol->InitDevices = dev_init_devices;
    protocol->Tick = dev_tick;
    protocol->InitUefi = dev_init_uefi;
    protocol->HandleSmc = dev_handle_smc;
    protocol->CreateDeviceTree = dev_create_devtree;
    protocol->GetMemory = dev_get_memory;
    protocol->GetDeviceManager = dev_get_devices;
    protocol->GetUefi = dev_get_uefi;

    LOG_INFO("Device module initialized (protocol revision %u)", protocol->revision);
    return ROSETTA_OK;
}
