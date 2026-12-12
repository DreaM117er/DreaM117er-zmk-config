#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>

#include <zmk/ble.h>
#include <zmk/endpoints.h>
#include <zmk/battery.h>
#include <zmk/usb.h>
#include <zmk/event_manager.h>
#include <zmk/events/ble_active_profile_changed.h>
#include <zmk/events/endpoint_changed.h>

#define LED_NODE DT_NODELABEL(blue_led)

#if DT_NODE_HAS_STATUS(LED_NODE, okay)

static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(LED_NODE, gpios);

enum led_state_mode {
    MODE_OFF,
    MODE_PROFILE_BLINK,
    MODE_CONN_CONFIRM,
    MODE_ADVERTISING,
    MODE_IDLE_MONITOR,
    MODE_LOW_BAT_BLINK,
};

static enum led_state_mode current_mode = MODE_OFF;
static uint8_t blink_count = 0;
static uint8_t last_profile_index = 255;
static bool led_is_on = false;
static bool was_ble_connected = false;

static void led_work_handler(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(led_work, led_work_handler);

static void led_set(bool on) {
    led_is_on = on;
    gpio_pin_set_dt(&led, on ? 1 : 0);
}

static bool is_ble_transport(void) {
    return zmk_endpoint_get_selected().transport == ZMK_TRANSPORT_BLE;
}

static bool is_low_battery(void) {
    uint8_t soc = zmk_battery_state_of_charge();
    return (!zmk_usb_is_powered() && soc > 0 && soc < 15);
}

static void evaluate_ble_state(void) {
    if (!is_ble_transport()) {
        led_set(false);
        current_mode = MODE_OFF;
        was_ble_connected = false;
        return;
    }

    if (zmk_ble_active_profile_is_connected()) {
        if (!was_ble_connected) {
            was_ble_connected = true;
            current_mode = MODE_CONN_CONFIRM;
            led_set(true);
            k_work_reschedule(&led_work, K_MSEC(400));
        } else {
            led_set(false);
            current_mode = MODE_IDLE_MONITOR;
            k_work_reschedule(&led_work, K_SECONDS(15));
        }
    } else {
        was_ble_connected = false;
        current_mode = MODE_ADVERTISING;
        led_set(true);
        k_work_reschedule(&led_work, K_MSEC(100));
    }
}

static void led_work_handler(struct k_work *work) {
    ARG_UNUSED(work);

    if (!is_ble_transport()) {
        led_set(false);
        current_mode = MODE_OFF;
        return;
    }

    switch (current_mode) {
    case MODE_PROFILE_BLINK:
        if (!led_is_on) {
            if (blink_count > 0) {
                led_set(true);
                k_work_reschedule(&led_work, K_MSEC(100));
            } else {
                evaluate_ble_state();
            }
        } else {
            led_set(false);
            if (blink_count > 0) {
                blink_count--;
            }
            k_work_reschedule(&led_work, K_MSEC(120));
        }
        break;

    case MODE_CONN_CONFIRM:
        led_set(false);
        current_mode = MODE_IDLE_MONITOR;
        k_work_reschedule(&led_work, K_SECONDS(15));
        break;

    case MODE_ADVERTISING:
        if (zmk_ble_active_profile_is_connected()) {
            evaluate_ble_state();
            break;
        }
        if (led_is_on) {
            led_set(false);
            k_work_reschedule(&led_work, K_MSEC(1900));
        } else {
            led_set(true);
            k_work_reschedule(&led_work, K_MSEC(100));
        }
        break;

    case MODE_IDLE_MONITOR:
        if (!zmk_ble_active_profile_is_connected()) {
            evaluate_ble_state();
            break;
        }
        if (is_low_battery()) {
            current_mode = MODE_LOW_BAT_BLINK;
            blink_count = 2;
            led_set(true);
            k_work_reschedule(&led_work, K_MSEC(80));
        } else {
            k_work_reschedule(&led_work, K_SECONDS(15));
        }
        break;

    case MODE_LOW_BAT_BLINK:
        if (led_is_on) {
            led_set(false);
            if (blink_count > 0) {
                blink_count--;
            }
            k_work_reschedule(&led_work, K_MSEC(100));
        } else {
            if (blink_count > 0) {
                led_set(true);
                k_work_reschedule(&led_work, K_MSEC(80));
            } else {
                current_mode = MODE_IDLE_MONITOR;
                k_work_reschedule(&led_work, K_SECONDS(15));
            }
        }
        break;

    case MODE_OFF:
    default:
        led_set(false);
        break;
    }
}

static int status_led_listener(const zmk_event_t *eh) {
    if (as_zmk_ble_active_profile_changed(eh) != NULL) {
        uint8_t idx = zmk_ble_active_profile_index();
        if (idx != last_profile_index) {
            last_profile_index = idx;
            if (is_ble_transport()) {
                was_ble_connected = false;
                blink_count = idx + 1;
                current_mode = MODE_PROFILE_BLINK;
                led_set(false);
                k_work_reschedule(&led_work, K_MSEC(50));
            }
        } else {
            evaluate_ble_state();
        }
        return ZMK_EV_EVENT_BUBBLE;
    }

    if (as_zmk_endpoint_changed(eh) != NULL) {
        evaluate_ble_state();
        return ZMK_EV_EVENT_BUBBLE;
    }

    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(light03_status_led, status_led_listener);
ZMK_SUBSCRIPTION(light03_status_led, zmk_ble_active_profile_changed);
ZMK_SUBSCRIPTION(light03_status_led, zmk_endpoint_changed);

static int status_led_init(void) {
    if (!gpio_is_ready_dt(&led)) {
        return -ENODEV;
    }
    gpio_pin_configure_dt(&led, GPIO_OUTPUT_INACTIVE);
    last_profile_index = zmk_ble_active_profile_index();
    current_mode = MODE_ADVERTISING;
    k_work_reschedule(&led_work, K_MSEC(200));
    return 0;
}

SYS_INIT(status_led_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);

#endif /* DT_NODE_HAS_STATUS(LED_NODE, okay) */
