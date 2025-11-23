#ifndef APP_UI_H
#define APP_UI_H

#include <zephyr/kernel.h>

/**
 * @brief Initialize the dk_buttons_and_leds library
 *        with a callback function that submits a ui input event
 *        when a input device's state changes.
 *        The DK buttons library interpret switch state changes as button state changes,
 *        and can thus be used for both.
 *
 * @return int 0 if successful, negative error code if not.
 */
int ui_input_init(void);

/**
 * @brief Turn the sense LEDs on or off.
 *
 * @param[in] new_state The LEDs' new state.
 * @return int 0 if successful, negative error code if not.
 */
int ui_sense_led_on_off(bool new_state);

/**
 * @brief Initialize the sense LEDs.
 *
 * @return int 0 if successful, negative error code if not.
 */
int ui_sense_led_init(void);

#endif // APP_UI_H
