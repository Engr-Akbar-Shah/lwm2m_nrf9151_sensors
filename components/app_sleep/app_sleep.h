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

#ifndef APP_SLEEP_H
#define APP_SLEEP_H


void enter_device_deep_sleep(void);
int read_latch_register(void);
void init_user_buttons(void);

#endif // APP_SLEEP_H