/*
Name : app_sleep

Description :
    Power management helper module for the BLE HID application on Zephyr RTOS.
    Provides an idle timer and work handler to disconnect BLE and transition
    the system into deep sleep (system-off) after inactivity. Also exposes
    utility functions to start and reset the idle timer.

Date : 2025-11-22

Developer : Engineer Akbar Shah
*/
#include <time.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/poweroff.h>

#include "app_sleep.h"
#include "app_common.h"

LOG_MODULE_REGISTER(APP_SLEEP, CONFIG_APP_LOG_LEVEL);

#define USER_BUTTON_NODE DT_NODELABEL(button_0)
#define USER_BUTTON_PIN DT_GPIO_PIN(USER_BUTTON_NODE, gpios)

static volatile uint32_t BUTTON_PIN;
static volatile bool LATCH_RESET_BUTTON;

static struct gpio_callback button_cb;
static const struct gpio_dt_spec button = GPIO_DT_SPEC_GET(USER_BUTTON_NODE, gpios);

/*
Function : button_isr

Description :
    GPIO interrupt service routine for the button. Captures the pin bitmap,
    then reschedules a debounced work handler.

Parameter :
    dev  : GPIO device pointer (unused)
    cb   : Callback structure pointer (unused)
    pins : Bitmask of pins that triggered the interrupt

Return :
    void

Example Call :
    egistered via gpio_init_callback(...)
*/
static void button_isr(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
    ARG_UNUSED(dev);
    ARG_UNUSED(cb);
    if (pins & BIT(USER_BUTTON_PIN))
    {
        int val = gpio_pin_get_dt(&button);
        if (val == 1)
        {
            LOG_INF("wakeup Button pressed\n");
        }
    }
}

/*
Function : init_user_buttons_leds

Description :
    Configures the button GPIO as input with interrupts on both edges, installs
    the ISR callback, initializes the user LED, and starts the button consumer
    thread. Logs configuration details.

Parameter :
    None

Return :
    void

Example Call :
    init_user_buttons_leds();
*/
void init_user_buttons(void)
{
    int ret;

    if (!device_is_ready(button.port))
    {
        LOG_ERR("Error: button device not ready\n");
        return;
    }

    ret = gpio_pin_configure_dt(&button, GPIO_INPUT | GPIO_PULL_UP);
    if (ret)
    {
        LOG_ERR("Error %d: failed to configure button pin\n", ret);
        return;
    }

    ret = gpio_pin_interrupt_configure_dt(&button, GPIO_INT_EDGE_FALLING);
    if (ret)
    {
        LOG_ERR("Error %d: failed to configure interrupt\n", ret);
        return;
    }

    gpio_init_callback(&button_cb, button_isr, BIT(button.pin));
    gpio_add_callback(button.port, &button_cb);
}

/*
Function : read_latch_register

Description :
    Reads and logs the GPIO LATCH register to determine if the button caused
    the wakeup from system off. Sets LATCH_RESET_BUTTON if the button bit is
    found, and clears the corresponding latch flags.

Parameter :
    None

Return :
    int : 0 always

Example Call :
    read_latch_register();
*/
int read_latch_register(void)
{
    uint32_t lat = NRF_P0->LATCH; /* snapshot */
    if (lat)
    {
        if (lat & BIT(USER_BUTTON_PIN))
        {
            LATCH_RESET_BUTTON = true;
            LOG_INF("Button (P1.%u) was the wakeup source", USER_BUTTON_PIN);
        }
        /* Clear only the bits that were set */
        NRF_P0->LATCH = lat; /* write-1-to-clear */
    }
    /* If your board also uses P1, read/clear NRF_P1->LATCH similarly. */
    return 0;
}

/*
Function : enter_device_deep_sleep

Description :
    Transitions the system to deep sleep (system off). Intended to be called
    after higher-level teardown (e.g., stopping BLE/advertising).

Parameter :
    None

Return :
    void  (does not return)

Example Call :
    enter_device_deep_sleep();
*/
inline void enter_device_deep_sleep(void)
{
    LOG_INF("Entering deep sleep (system-off)");
    k_sleep(K_MSEC(2000)); /* grace period */
    sys_poweroff();        /* does not return */
}

/*
SYS_INIT(read_latch_register, PRE_KERNEL_1, 0);

Description :
    Registers the read_latch_register function to run automatically at system
    startup during the PRE_KERNEL_1 initialization stage with priority 0.
    This ensures the GPIO latch state is checked and cleared early in the
    boot process, before most kernel services are started.
*/
SYS_INIT(read_latch_register, PRE_KERNEL_1, 0);