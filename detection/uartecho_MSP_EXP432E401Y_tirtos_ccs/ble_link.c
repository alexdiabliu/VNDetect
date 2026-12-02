#include "ble_link.h"

#include <ctype.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include <ti/drivers/UART.h>
#include "ti_drivers_config.h"

#define BLE_UART_INSTANCE   CONFIG_UART_1
#define BLE_BAUD_RATE       9600U
#define BLE_LINE_BUF_SIZE   32U

static UART_Handle uartBle = NULL;
static SensorXReading latest_sx = {
    0,
    0U,
    false
};

static char rx_line[BLE_LINE_BUF_SIZE];
static uint8_t rx_idx = 0U;

static void ble_send_str(const char *msg) {
    if (uartBle != NULL && msg != NULL) {
        UART_write(uartBle, msg, strlen(msg));
    }
}

static void parse_sensor_x_line(const char *line, uint32_t now_ms) {
    const char *p;
    char *endptr;
    long val;

    if (line == NULL || line[0] == '\0') {
        return;
    }

    p = line;
    while (*p != '\0' && isspace((unsigned char)*p)) {
        p++;
    }

    if (*p == '\0' || strcmp(p, "ACK") == 0 || strncmp(p, "OK", 2) == 0) {
        return;
    }

    if (strncmp(p, "SX:", 3) == 0) {
        p += 3;
        while (*p != '\0' && isspace((unsigned char)*p)) {
            p++;
        }
    }

    endptr = NULL;
    val = strtol(p, &endptr, 10);

    if (endptr != p) {
        latest_sx.value = (int)val;
        latest_sx.last_update_ms = now_ms;
        latest_sx.valid = true;
    }
}

void ble_link_init(void) {
    UART_Params params;
    UART_Params_init(&params);
    params.writeDataMode  = UART_DATA_BINARY;
    params.readDataMode   = UART_DATA_BINARY;
    params.readReturnMode = UART_RETURN_FULL;
    params.readTimeout    = 1U;
    params.baudRate       = BLE_BAUD_RATE;

    uartBle = UART_open(BLE_UART_INSTANCE, &params);
    if (uartBle == NULL) {
        while (1) {
        }
    }

    latest_sx.value = 0;
    latest_sx.last_update_ms = 0U;
    latest_sx.valid = false;
    rx_idx = 0U;
}

void ble_link_poll(uint32_t now_ms) {
    char chunk[16];
    int_fast32_t n;
    int_fast32_t i;
    char c;

    if (uartBle == NULL) {
        return;
    }

    n = UART_read(uartBle, chunk, sizeof(chunk));
    for (i = 0; i < n; i++) {
        c = chunk[i];

        if (c == '\n' || c == '\r') {
            if (rx_idx > 0U) {
                rx_line[rx_idx] = '\0';
                parse_sensor_x_line(rx_line, now_ms);
                rx_idx = 0U;
            }
        } else if (rx_idx < (BLE_LINE_BUF_SIZE - 1U)) {
            rx_line[rx_idx++] = c;
        } else {
            rx_idx = 0U;
        }
    }
}

SensorXReading ble_link_get_sensor_x(void) {
    return latest_sx;
}

void ble_link_send_heartbeat(void) {
    ble_send_str("HB\n");
}

void ble_link_send_alarm(void) {
    ble_send_str("ALARM\n");
}

void ble_link_send_fault(void) {
    ble_send_str("FAULT\n");
}

