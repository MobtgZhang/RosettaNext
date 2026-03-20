#include "Aarch64Emu/Device.h"
#include "Aarch64Emu/Log.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static dt_node_t *dt_node_create(const char *name)
{
    dt_node_t *node = calloc(1, sizeof(dt_node_t));
    if (!node) return NULL;
    strncpy(node->name, name, DT_MAX_NAME - 1);
    return node;
}

rosetta_status_t devtree_add_property(dt_node_t *node, const char *name,
                                      const void *value, size_t len)
{
    if (node->num_properties >= DT_MAX_PROPERTIES)
        return ROSETTA_ERR_NOMEM;

    dt_property_t *prop = &node->properties[node->num_properties++];
    strncpy(prop->name, name, DT_MAX_NAME - 1);
    if (value && len > 0) {
        size_t copy_len = len < DT_MAX_VALUE ? len : DT_MAX_VALUE;
        memcpy(prop->value, value, copy_len);
        prop->value_len = copy_len;
    }
    return ROSETTA_OK;
}

static rosetta_status_t devtree_add_property_u32(dt_node_t *node,
                                                  const char *name,
                                                  uint32_t val)
{
    return devtree_add_property(node, name, &val, sizeof(val));
}

static rosetta_status_t devtree_add_property_u64(dt_node_t *node,
                                                  const char *name,
                                                  uint64_t val)
{
    return devtree_add_property(node, name, &val, sizeof(val));
}

static rosetta_status_t devtree_add_property_str(dt_node_t *node,
                                                  const char *name,
                                                  const char *val)
{
    return devtree_add_property(node, name, val, strlen(val) + 1);
}

dt_node_t *devtree_add_child(dt_node_t *parent, const char *name)
{
    if (parent->num_children >= DT_MAX_CHILDREN)
        return NULL;

    dt_node_t *child = dt_node_create(name);
    if (!child) return NULL;

    parent->children[parent->num_children++] = child;
    return child;
}

/*
 * 构建模拟 Apple Silicon 设备树
 */
dt_node_t *devtree_create_apple_silicon(void)
{
    dt_node_t *root = dt_node_create("device-tree");
    if (!root) return NULL;

    devtree_add_property_str(root, "model", "Apple Virtual Machine");
    devtree_add_property_str(root, "compatible", "apple,arm-platform");
    devtree_add_property_u32(root, "#address-cells", 2);
    devtree_add_property_u32(root, "#size-cells", 2);

    /* CPU 节点 */
    dt_node_t *cpus = devtree_add_child(root, "cpus");
    if (cpus) {
        devtree_add_property_u32(cpus, "#address-cells", 2);
        devtree_add_property_u32(cpus, "#size-cells", 0);

        dt_node_t *cpu0 = devtree_add_child(cpus, "cpu@0");
        if (cpu0) {
            devtree_add_property_str(cpu0, "compatible", "apple,icestorm");
            devtree_add_property_str(cpu0, "device_type", "cpu");
            devtree_add_property_u32(cpu0, "reg", 0);
            devtree_add_property_u32(cpu0, "clock-frequency", 0x8F0D1800);
            devtree_add_property_u32(cpu0, "amx-version", 2);
            devtree_add_property_str(cpu0, "enable-method", "spin-table");
        }
    }

    /* 内存节点 */
    dt_node_t *memory = devtree_add_child(root, "memory@800000000");
    if (memory) {
        devtree_add_property_str(memory, "device_type", "memory");
        uint64_t reg[2] = { 0x800000000ULL, 0x100000000ULL };  /* 4GB */
        devtree_add_property(memory, "reg", reg, sizeof(reg));
    }

    /* AIC 节点 */
    dt_node_t *aic = devtree_add_child(root, "aic@23b100000");
    if (aic) {
        devtree_add_property_str(aic, "compatible", "apple,aic");
        devtree_add_property_u64(aic, "reg", 0x23B100000ULL);
        devtree_add_property_u32(aic, "#interrupt-cells", 3);
        devtree_add_property(aic, "interrupt-controller", NULL, 0);
    }

    /* Timer 节点 */
    dt_node_t *timer = devtree_add_child(root, "timer");
    if (timer) {
        devtree_add_property_str(timer, "compatible", "arm,armv8-timer");
        devtree_add_property_u32(timer, "clock-frequency", 24000000);
    }

    /* UART 节点 */
    dt_node_t *uart = devtree_add_child(root, "serial@235200000");
    if (uart) {
        devtree_add_property_str(uart, "compatible", "apple,s5l-uart");
        devtree_add_property_u64(uart, "reg", 0x235200000ULL);
    }

    /* Chosen 节点 */
    dt_node_t *chosen = devtree_add_child(root, "chosen");
    if (chosen) {
        devtree_add_property_str(chosen, "bootargs", "debug=0x8 kextlog=0xfff");
        devtree_add_property_str(chosen, "firmware-version", "RosettaNext 0.1");
    }

    LOG_INFO("Apple Silicon device tree created");
    return root;
}

void devtree_destroy(dt_node_t *root)
{
    if (!root) return;
    for (size_t i = 0; i < root->num_children; i++)
        devtree_destroy(root->children[i]);
    free(root);
}

void devtree_dump(const dt_node_t *root, int depth)
{
    for (int i = 0; i < depth; i++) printf("  ");
    printf("+ %s\n", root->name);

    for (size_t i = 0; i < root->num_properties; i++) {
        const dt_property_t *p = &root->properties[i];
        for (int j = 0; j < depth + 1; j++) printf("  ");
        printf("- %s", p->name);
        if (p->value_len > 0) {
            if (p->value_len <= 8) {
                printf(" = ");
                for (size_t k = 0; k < p->value_len; k++)
                    printf("%02x", p->value[k]);
            } else {
                printf(" = \"%.*s\"", (int)p->value_len, p->value);
            }
        }
        printf("\n");
    }

    for (size_t i = 0; i < root->num_children; i++)
        devtree_dump(root->children[i], depth + 1);
}
