#include <math.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/gpio.h>

#include "app_common.h"
#include "app_lis2dw12tr.h"

LOG_MODULE_REGISTER(APP_LIS2DW12TR, CONFIG_APP_LOG_LEVEL);

/* Registers */
#define I2C_DEVICE_ADDRESS 0x19
#define WHOM_AM_I_REG 0x0F
#define WHO_AM_I_VALUE 0x44

static const struct device *i2c_dev = DEVICE_DT_GET(DT_ALIAS(lis2dw12tr));

#define INTERRUPT_PIN_NODE DT_NODELABEL(lis2dw12tr_int_pin)
#define LIS2DW12TR_INTERRUPTPIN DT_GPIO_PIN(INTERRUPT_PIN_NODE, gpios)

static const struct gpio_dt_spec lis2dw12tr_int = GPIO_DT_SPEC_GET(INTERRUPT_PIN_NODE, gpios);

static struct gpio_callback lis2dw12tr_int_cb_data;

void lis2dw12tr_int_callback(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
    // Handle interrupt (e.g., set a flag, schedule work, etc.)
    LOG_INF("LIS2DW12 interrupt triggered");
}

static inline int app_lis2dw12tr_write_reg(const struct device *i2c, uint8_t addr, uint8_t reg, uint8_t val)
{
    uint8_t buf[2] = {reg, val};
    return i2c_write(i2c, buf, sizeof(buf), addr);
}

static inline int app_lis2dw12tr_read_regs(const struct device *i2c, uint8_t addr, uint8_t reg, uint8_t *buf, uint8_t len)
{
    return i2c_write_read(i2c, addr, &reg, 1, buf, len);
}

int app_lis2dw12tr_init(void)
{
    int ret;

    // I2C device ready check
    if (!device_is_ready(i2c_dev))
    {
        LOG_ERR("I2C device for LIS2DW12 is not ready");
        return -ENODEV;
    }

    // GPIO device ready check
    if (!device_is_ready(lis2dw12tr_int.port))
    {
        LOG_ERR("GPIO device for LIS2DW12 interrupt is not ready");
        return -ENODEV;
    }

    // Configure interrupt pin as input
    ret = gpio_pin_configure_dt(&lis2dw12tr_int, GPIO_INPUT);
    if (ret)
    {
        LOG_ERR("Failed to configure LIS2DW12 interrupt pin: %d", ret);
        return ret;
    }

    // Configure interrupt on edge to active (falling edge for active low)
    ret = gpio_pin_interrupt_configure_dt(&lis2dw12tr_int, GPIO_INT_EDGE_TO_ACTIVE);
    if (ret)
    {
        LOG_ERR("Failed to configure interrupt for LIS2DW12 pin: %d", ret);
        return ret;
    }

    // Initialize and add callback
    gpio_init_callback(&lis2dw12tr_int_cb_data, lis2dw12tr_int_callback, BIT(lis2dw12tr_int.pin));
    gpio_add_callback(lis2dw12tr_int.port, &lis2dw12tr_int_cb_data);

    // Optionally, check sensor WHO_AM_I register (0x0F, should return 0x44 for LIS2DW12)
    uint8_t who_am_i_reg = WHOM_AM_I_REG;
    uint8_t who_am_i_val = 0;
    ret = i2c_write_read(i2c_dev, I2C_DEVICE_ADDRESS, &who_am_i_reg, 1, &who_am_i_val, 1);
    if (ret)
    {
        LOG_ERR("Failed to read WHO_AM_I register: %d", ret);
        return ret;
    }
    if (who_am_i_val != WHO_AM_I_VALUE)
    {
        LOG_ERR("Unexpected WHO_AM_I value: 0x%02X", who_am_i_val);
        return -EIO;
    }

    LOG_INF("LIS2DW12 detected and ready (WHO_AM_I=0x%02X)", who_am_i_val);

    return 0;
}