#include "Aarch64Emu/Device.h"
#include "Aarch64Emu/Log.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/*
 * Apple UART 模拟
 *
 * 提供早期启动日志输出（串口控制台）。
 * macOS 内核使用此设备输出启动日志。
 *
 * MMIO 基址: 0x235200000 (Apple S5L UART)
 */

#define UART_BASE    0x235200000ULL
#define UART_SIZE    0x1000

/* UART 寄存器偏移 (Apple S5L 风格) */
#define UART_TXDATA  0x00  /* 发送数据 */
#define UART_RXDATA  0x04  /* 接收数据 */
#define UART_STATUS  0x10  /* 状态寄存器 */
#define UART_CTRL    0x14  /* 控制寄存器 */

#define UART_STATUS_TX_EMPTY  BIT(0)
#define UART_STATUS_RX_READY  BIT(4)

static uint64_t uart_mmio_read(void *opaque, phys_addr_t offset, unsigned size)
{
    uart_state_t *uart = (uart_state_t *)opaque;
    (void)size;

    switch (offset) {
    case UART_RXDATA:
        if (uart->rx_head != uart->rx_tail) {
            uint8_t ch = uart->rx_fifo[uart->rx_tail];
            uart->rx_tail = (uart->rx_tail + 1) % UART_FIFO_SIZE;
            return ch;
        }
        return 0;
    case UART_STATUS: {
        uint32_t status = UART_STATUS_TX_EMPTY;
        if (uart->rx_head != uart->rx_tail)
            status |= UART_STATUS_RX_READY;
        return status;
    }
    case UART_CTRL:
        return uart->control;
    default:
        return 0;
    }
}

static void uart_mmio_write(void *opaque, phys_addr_t offset,
                            uint64_t val, unsigned size)
{
    uart_state_t *uart = (uart_state_t *)opaque;
    (void)size;

    switch (offset) {
    case UART_TXDATA:
        /* 输出到宿主机标准输出 */
        putchar((int)(val & 0xFF));
        fflush(stdout);
        break;
    case UART_CTRL:
        uart->control = (uint32_t)val;
        break;
    default:
        break;
    }
}

static rosetta_status_t uart_init_dev(void *dev) { (void)dev; return ROSETTA_OK; }
static void uart_reset(void *state) { memset(state, 0, sizeof(uart_state_t)); }
static void uart_destroy_dev(void *state) { free(state); }

static const device_ops_t uart_ops = {
    .name    = "Apple UART",
    .init    = uart_init_dev,
    .reset   = uart_reset,
    .destroy = uart_destroy_dev,
    .tick    = NULL,
};

rosetta_status_t uart_create(device_t *dev, guest_memory_t *mem)
{
    uart_state_t *state = calloc(1, sizeof(uart_state_t));
    if (!state) return ROSETTA_ERR_NOMEM;

    dev->ops = &uart_ops;
    dev->base_addr = UART_BASE;
    dev->size = UART_SIZE;
    dev->state = state;

    return guest_memory_add_mmio(mem, UART_BASE, UART_SIZE,
                                 uart_mmio_read, uart_mmio_write, state,
                                 "Apple UART");
}
