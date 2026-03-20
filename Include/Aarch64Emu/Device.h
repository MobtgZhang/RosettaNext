#ifndef AARCH64_EMU_DEVICE_H
#define AARCH64_EMU_DEVICE_H

#include "Aarch64Emu/Types.h"
#include "Aarch64Emu/Memory.h"

/*
 * 设备模拟框架
 *
 * Apple Silicon 最小设备集：
 *   - AIC (Apple Interrupt Controller)
 *   - Apple Timer (基于 CNTPCT_EL0)
 *   - Apple UART (用于早期启动日志)
 *   - Device Tree
 */

#define MAX_DEVICES  32
#define MAX_IRQS     256

/* 设备虚函数表 */
typedef struct device_ops {
    const char *name;
    rosetta_status_t (*init)(void *dev);
    void (*reset)(void *dev);
    void (*destroy)(void *dev);
    void (*tick)(void *dev, uint64_t cycles);  /* 周期性更新 */
} device_ops_t;

/* 设备基类 */
typedef struct device {
    const device_ops_t *ops;
    phys_addr_t         base_addr;
    size_t              size;
    void               *state;
} device_t;

/* ===== Apple Interrupt Controller (AIC) ===== */

typedef struct aic_state {
    uint32_t irq_pending[MAX_IRQS / 32];
    uint32_t irq_mask[MAX_IRQS / 32];
    uint32_t current_irq;
    bool     irq_active;
} aic_state_t;

rosetta_status_t aic_create(device_t *dev, guest_memory_t *mem);
void aic_raise_irq(device_t *dev, uint32_t irq_num);
void aic_lower_irq(device_t *dev, uint32_t irq_num);
uint32_t aic_acknowledge(device_t *dev);

/* ===== Apple Timer ===== */

typedef struct timer_state {
    uint64_t frequency;    /* 时钟频率 (24MHz for Apple) */
    uint64_t compare_val;
    uint64_t base_count;
    bool     enabled;
    bool     irq_pending;
} timer_state_t;

rosetta_status_t apple_timer_create(device_t *dev, guest_memory_t *mem);
uint64_t apple_timer_get_count(device_t *dev);

/* ===== Apple UART ===== */

#define UART_FIFO_SIZE  256

typedef struct uart_state {
    uint8_t  rx_fifo[UART_FIFO_SIZE];
    uint8_t  tx_fifo[UART_FIFO_SIZE];
    uint16_t rx_head, rx_tail;
    uint16_t tx_head, tx_tail;
    uint32_t control;
    uint32_t status;
} uart_state_t;

rosetta_status_t uart_create(device_t *dev, guest_memory_t *mem);

/* ===== Device Tree ===== */

#define DT_MAX_PROPERTIES  32
#define DT_MAX_CHILDREN    16
#define DT_MAX_NAME        64
#define DT_MAX_VALUE       256

typedef struct dt_property {
    char     name[DT_MAX_NAME];
    uint8_t  value[DT_MAX_VALUE];
    size_t   value_len;
} dt_property_t;

typedef struct dt_node {
    char            name[DT_MAX_NAME];
    dt_property_t   properties[DT_MAX_PROPERTIES];
    size_t          num_properties;
    struct dt_node *children[DT_MAX_CHILDREN];
    size_t          num_children;
} dt_node_t;

dt_node_t *devtree_create_apple_silicon(void);
void       devtree_destroy(dt_node_t *root);
rosetta_status_t devtree_add_property(dt_node_t *node, const char *name,
                                      const void *value, size_t len);
dt_node_t *devtree_add_child(dt_node_t *parent, const char *name);
void       devtree_dump(const dt_node_t *root, int depth);

/* ===== Apple NVMe Controller ===== */

typedef struct nvme_state {
    uint64_t cap;
    uint32_t vs;
    uint32_t cc;
    uint32_t csts;
    uint32_t aqa;
    uint64_t asq;
    uint64_t acq;
    uint32_t intms;
    uint32_t intmc;
    bool     enabled;
    uint8_t *storage;
    size_t   storage_size;
} nvme_state_t;

rosetta_status_t nvme_create(device_t *dev, guest_memory_t *mem);

/* ===== 设备管理器 ===== */

typedef struct device_manager {
    device_t       devices[MAX_DEVICES];
    size_t         num_devices;
    guest_memory_t *mem;
} device_manager_t;

rosetta_status_t device_manager_init(device_manager_t *dm, guest_memory_t *mem);
void             device_manager_destroy(device_manager_t *dm);
void             device_manager_tick(device_manager_t *dm, uint64_t cycles);
rosetta_status_t device_manager_register(device_manager_t *dm, device_t *dev);

#endif /* AARCH64_EMU_DEVICE_H */
