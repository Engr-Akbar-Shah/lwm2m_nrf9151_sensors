#include <math.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/drivers/i2c.h>

#include "app_common.h"
#include "app_mcp9800.h"

LOG_MODULE_REGISTER(APP_MCP9800, CONFIG_APP_LOG_LEVEL);

/* Registers */
#define I2C_DEVICE_ADDRESS 0x48
#define MCP9800_REG_TEMP 0x00 // Temperature register

static const struct device *i2c_dev = DEVICE_DT_GET(DT_ALIAS(mcp9800));

static inline int app_mcp9800_write_reg(const struct device *i2c, uint8_t addr, uint8_t reg, uint8_t val)
{
    uint8_t buf[2] = {reg, val};
    return i2c_write(i2c, buf, sizeof(buf), addr);
}

static inline int app_mcp9800_read_regs(const struct device *i2c, uint8_t addr, uint8_t reg, uint8_t *buf, uint8_t len)
{
    return i2c_write_read(i2c, addr, &reg, 1, buf, len);
}

int app_mcp9800_init(void)
{
    if (!device_is_ready(i2c_dev))
    {
        LOG_ERR("I2C device for MCP9800 is not ready");
        return -ENODEV;
    }

    // Try to read the temperature register to verify communication
    uint8_t temp_reg = MCP9800_REG_TEMP;
    uint8_t temp_data[2] = {0};
    int ret = i2c_write_read(i2c_dev, I2C_DEVICE_ADDRESS, &temp_reg, 1, temp_data, 2);
    if (ret)
    {
        LOG_ERR("Failed to read MCP9800 temperature register: %d", ret);
        return ret;
    }

    LOG_INF("MCP9800 detected and ready (raw temp: 0x%02X%02X)", temp_data[0], temp_data[1]);
    return 0;
}
