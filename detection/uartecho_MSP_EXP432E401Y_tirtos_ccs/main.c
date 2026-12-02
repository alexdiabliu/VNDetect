#include <stdint.h>
#include <stdbool.h>
#include <unistd.h>

// #include "drivers/rgb_sensor.h"
// #include "drivers/ble_link.h"
// #include "app/sensor_data.h"
// #include "app/state_machine.h"

#include "rgb_sensor.h"
#include "ble_link.h"
#include "sensor_data.h"
#include "state_machine.h"

// TEMPORARY FOR DEMO
#include <ti/drivers/GPIO.h>
#include <ti/drivers/UART.h>
#include "ti_drivers_config.h"
#define RED_BLOOD_THRESHOLD 160U    // TEMPORARY TEST VALUE
// END

#define LOOP_PERIOD_MS   50U     // TEMPORARY VALUE (20 Hz loop)
#define BLE_HEARTBEAT_MS 1000U   // 1 Hz heartbeat & LED blink to XIAO ESP32

void *mainThread(void *arg0) {
    uint32_t now_ms = 0;
    uint32_t last_hb_ms = 0;
    System_state current_state = STATE_NORMAL;
    System_state prev_state = STATE_NORMAL;

    // TEMPORARY FOR DEMO
    bool test_alarm_latched = false;
    GPIO_init();
    UART_init();
    GPIO_setConfig(CONFIG_GPIO_LED_0, GPIO_CFG_OUT_STD | GPIO_CFG_OUT_LOW);
    GPIO_setConfig(CONFIG_GPIO_BUTTON_0, GPIO_CFG_IN_PU | GPIO_CFG_IN_INT_NONE);
    // END

    rgb_sensor_init();
    ble_link_init();
    state_machine_reset();

    usleep(10000);
    while (1) {
        // 1. Poll hardware drivers
        usleep(510000);
        rgb_sensor_poll();
        ble_link_poll(now_ms); // Saves sensor_x.last_update_ms

        // 2. Process raw data into disturbance_count & health
        RgbReading rgb = rgb_sensor_get_latest();
        SensorXReading sx = ble_link_get_sensor_x();
        SensorData sensors = process_sensor_data(rgb, sx, now_ms);

        // 3. Run state machine (or button alarm override for demo)
        if (rgb.r >= RED_BLOOD_THRESHOLD) {
            test_alarm_latched = true;
            current_state = STATE_ALARM;
        }
        else if (GPIO_read(CONFIG_GPIO_BUTTON_0) == 0) {
            test_alarm_latched = true;
            current_state = STATE_ALARM;
        } else if (!test_alarm_latched) {
            current_state = update_state_machine(current_state, sensors, now_ms);
        }

        // current_state = update_state_machine(current_state, sensors, now_ms);

        // 4. Act on immediate state transitions
        if (current_state != prev_state) {
            if (current_state == STATE_ALARM) {
                ble_link_send_alarm();
            } 
            // else if (current_state == STATE_FAULT) {
            //     ble_link_send_fault();
            // }
            prev_state = current_state;
        }

        // 5. Periodic 1 Hz LED blink & heartbeat
        if ((now_ms - last_hb_ms) >= BLE_HEARTBEAT_MS) {
            GPIO_toggle(CONFIG_GPIO_LED_0);
            if (current_state == STATE_NORMAL || current_state == STATE_SUSPECT) {
                ble_link_send_heartbeat();
            }
            last_hb_ms = now_ms;
        }

        usleep(LOOP_PERIOD_MS * 1000U);
        now_ms += LOOP_PERIOD_MS;
    }
}

// int main(void) {
//     mainThread(NULL);
//     return 0;
// }