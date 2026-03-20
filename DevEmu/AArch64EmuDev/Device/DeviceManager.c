#include "Aarch64Emu/Device.h"
#include "Aarch64Emu/Log.h"
#include <string.h>

rosetta_status_t device_manager_init(device_manager_t *dm, guest_memory_t *mem)
{
    memset(dm, 0, sizeof(*dm));
    dm->mem = mem;
    return ROSETTA_OK;
}

void device_manager_destroy(device_manager_t *dm)
{
    for (size_t i = 0; i < dm->num_devices; i++) {
        device_t *dev = &dm->devices[i];
        if (dev->ops && dev->ops->destroy)
            dev->ops->destroy(dev->state);
    }
}

void device_manager_tick(device_manager_t *dm, uint64_t cycles)
{
    for (size_t i = 0; i < dm->num_devices; i++) {
        device_t *dev = &dm->devices[i];
        if (dev->ops && dev->ops->tick)
            dev->ops->tick(dev->state, cycles);
    }
}

rosetta_status_t device_manager_register(device_manager_t *dm, device_t *dev)
{
    if (dm->num_devices >= MAX_DEVICES)
        return ROSETTA_ERR_NOMEM;

    dm->devices[dm->num_devices++] = *dev;
    LOG_INFO("Device registered: %s at 0x%lx (size=0x%zx)",
             dev->ops->name, dev->base_addr, dev->size);
    return ROSETTA_OK;
}
