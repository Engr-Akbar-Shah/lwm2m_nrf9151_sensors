#ifndef APP_GNSS_H
#define APP_GNSS_H

#include <zephyr/kernel.h>
#include <zephyr/drivers/sensor.h>

/**
 * @brief Initialise GNSS interface.
 *
 * @return int 0 if successful, negative error code if not.
 */
int initialise_gnss(void);

/**
 * @brief Start GNSS.
 *
 * @return int 0 if successful, negative error code if not.
 */
int start_gnss(void);

/**@brief Struct containing current orientation and 3 axis acceleration data. */
struct accelerometer_sensor_data {
	struct sensor_value x; /**< x-axis acceleration [m/s^2]. */
	struct sensor_value y; /**< y-axis acceleration [m/s^2]. */
	struct sensor_value z; /**< z-axis acceleration [m/s^2]. */
};

int accelerometer_read(struct accelerometer_sensor_data *data);

int accelerometer_init(void);


#endif // APP_GNSS_H
