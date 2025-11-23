#include "app_lwm2m_obj.h"

#include <zephyr/kernel.h>
#include <zephyr/logging/log_ctrl.h>
#include <zephyr/net/lwm2m.h>
#include <zephyr/net/lwm2m_path.h>
#include <ncs_version.h>

#include "lwm2m_engine.h"

#include <lwm2m_resource_ids.h>

#include "pm_config.h"

#include <nrf_modem_gnss.h>
#include <zephyr/sys/timeutil.h>

#include "app_events.h"
#include "app_ui.h"

#ifdef CONFIG_SOC_SERIES_NRF91X
#include <modem/modem_info.h>
#endif

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(APP_LWM2M_OBJ, CONFIG_APP_LOG_LEVEL);

#define CLIENT_MODEL_NUMBER CONFIG_BOARD
#define CLIENT_FLASH_SIZE PM_MCUBOOT_SECONDARY_SIZE

#define UTC_OFFSET_STR_LEN 7 /* '+00:00' + '\0' = 7 */
#define TIMEZONE_STR_LEN 33  /* Longest: 'America/Argentina/ComodRivadavia' + '\0' = 33 */

static uint8_t bat_idx = LWM2M_DEVICE_PWR_SRC_TYPE_BAT_INT;
static int bat_mv;
static int bat_ma;
static uint8_t usb_idx = LWM2M_DEVICE_PWR_SRC_TYPE_USB;
static int usb_mv;
static int usb_ma;
static uint8_t bat_status = LWM2M_DEVICE_BATTERY_STATUS_CHARGING;
static int mem_total = (CLIENT_FLASH_SIZE / 1024);
static char utc_offset[UTC_OFFSET_STR_LEN] = "";
static char timezone[TIMEZONE_STR_LEN] = "";
static uint8_t bat_level;

#define SWICTH1_OBJ_INST_ID 0
#define SWITCH1_APP_NAME "On/Off Switch 1"

#define SWITCH2_OBJ_INST_ID 1
#define SWITCH2_APP_NAME "On/Off Switch 2"

// static time_t lwm2m_timestamp[2];

static char host_device_id[40] = "Host Device ID #1";
static char manufacturer_id[40] = "Host Develce Manufacturer #1";
static char device_model[40] = "Host Device Model #1";
static char software_version_id[40] = "Host Device Software Version #1";

#define BUTTON1_OBJ_INST_ID 0
#define BUTTON1_APP_NAME "Push button 1"

/* Button 2 not supported on Thingy:91 */
#define BUTTON2_OBJ_INST_ID 1
#define BUTTON2_APP_NAME "Push button 2"

static const char *const button_names[] = {
    "Push button 1",
#if CONFIG_LWM2M_IPSO_PUSH_BUTTON_INSTANCE_COUNT > 1
    "Push button 2",
#endif
#if CONFIG_LWM2M_IPSO_PUSH_BUTTON_INSTANCE_COUNT > 2
    "Push button 3",
#endif
#if CONFIG_LWM2M_IPSO_PUSH_BUTTON_INSTANCE_COUNT > 3
    "Push button 4",
#endif
};

static time_t lwm2m_timestamp[ARRAY_SIZE(button_names)];

static int lwm2m_init_push_button(void)
{
    int ret;

    ret = ui_input_init();
    if (ret < 0)
    {
        return ret;
    }

    /* create button objects */
    for (int i = 0; i < ARRAY_SIZE(button_names); i++)
    {
        struct lwm2m_obj_path path = LWM2M_OBJ(IPSO_OBJECT_PUSH_BUTTON_ID, i);

        ret = lwm2m_create_object_inst(&path);
        if (ret < 0)
        {
            return ret;
        }

        path = LWM2M_OBJ(IPSO_OBJECT_PUSH_BUTTON_ID, i, APPLICATION_TYPE_RID);

        const uint16_t len = sizeof("Push button X");

        ret = lwm2m_set_res_buf(&path, (void *)button_names[i], len, len,
                                LWM2M_RES_DATA_FLAG_RO);
        if (ret < 0)
        {
            return ret;
        }

        if (IS_ENABLED(CONFIG_LWM2M_IPSO_PUSH_BUTTON_VERSION_1_1))
        {
            path = LWM2M_OBJ(IPSO_OBJECT_PUSH_BUTTON_ID, i, TIMESTAMP_RID);
            ret = lwm2m_set_res_buf(&path, &lwm2m_timestamp[i], sizeof(time_t),
                                    sizeof(time_t), 0);
            if (ret < 0)
            {
                return ret;
            }
        }
        path = LWM2M_OBJ(IPSO_OBJECT_PUSH_BUTTON_ID, i, DIGITAL_INPUT_STATE_RID);
        ret = lwm2m_set_bool(&path, false);
        if (ret < 0)
        {
            return ret;
        }

        path = LWM2M_OBJ(IPSO_OBJECT_PUSH_BUTTON_ID, i, DIGITAL_INPUT_COUNTER_RID);
        ret = lwm2m_set_s64(&path, 0);
        if (ret < 0)
        {
            return ret;
        }
    }

    return 0;
}
LWM2M_APP_INIT(lwm2m_init_push_button);

static bool app_event_handler_button(const struct app_event_header *aeh)
{
    if (is_ui_input_event(aeh))
    {
        struct ui_input_event *event = cast_ui_input_event(aeh);

        if (event->type != PUSH_BUTTON)
        {
            return false;
        }

        uint16_t id = event->device_number - 1;

        lwm2m_set_bool(&LWM2M_OBJ(IPSO_OBJECT_PUSH_BUTTON_ID, id,
                                  DIGITAL_INPUT_STATE_RID),
                       event->state);

        if (event->state)
        {
            if (IS_ENABLED(CONFIG_LWM2M_IPSO_PUSH_BUTTON_VERSION_1_1))
            {
                set_ipso_obj_timestamp(IPSO_OBJECT_PUSH_BUTTON_ID,
                                       id);
            }
        }

        LOG_DBG("Button %d changed state to %d.", event->device_number, event->state);
        return true;
    }

    return false;
}

APP_EVENT_LISTENER(button, app_event_handler_button);
APP_EVENT_SUBSCRIBE(button, ui_input_event);

static int lwm2m_init_portfolio_object(void)
{
    /* create switch1 object */
    lwm2m_create_object_inst(&LWM2M_OBJ(16, 0));
    lwm2m_create_res_inst(&LWM2M_OBJ(16, 0, 0, 0));
    lwm2m_set_res_buf(&LWM2M_OBJ(16, 0, 0, 0), host_device_id, 40, 40, 0);
    lwm2m_create_res_inst(&LWM2M_OBJ(16, 0, 0, 1));
    lwm2m_set_res_buf(&LWM2M_OBJ(16, 0, 0, 1), manufacturer_id, 40, 40, 0);
    lwm2m_create_res_inst(&LWM2M_OBJ(16, 0, 0, 2));
    lwm2m_set_res_buf(&LWM2M_OBJ(16, 0, 0, 2), device_model, 40, 40, 0);
    lwm2m_create_res_inst(&LWM2M_OBJ(16, 0, 0, 3));
    lwm2m_set_res_buf(&LWM2M_OBJ(16, 0, 0, 3), software_version_id, 40, 40, 0);

    return 0;
}

LWM2M_APP_INIT(lwm2m_init_portfolio_object);

static int lwm2m_init_onoff_switch(void)
{
    ui_input_init();

    /* create switch1 object */
    lwm2m_create_object_inst(&LWM2M_OBJ(IPSO_OBJECT_ONOFF_SWITCH_ID, SWICTH1_OBJ_INST_ID));
    lwm2m_set_res_buf(
        &LWM2M_OBJ(IPSO_OBJECT_ONOFF_SWITCH_ID, SWICTH1_OBJ_INST_ID, APPLICATION_TYPE_RID),
        SWITCH1_APP_NAME, sizeof(SWITCH1_APP_NAME), sizeof(SWITCH1_APP_NAME),
        LWM2M_RES_DATA_FLAG_RO);

    if (IS_ENABLED(CONFIG_LWM2M_IPSO_ONOFF_SWITCH_VERSION_1_1))
    {
        lwm2m_set_res_buf(
            &LWM2M_OBJ(IPSO_OBJECT_ONOFF_SWITCH_ID, SWICTH1_OBJ_INST_ID, TIMESTAMP_RID),
            &lwm2m_timestamp[SWICTH1_OBJ_INST_ID],
            sizeof(lwm2m_timestamp[SWICTH1_OBJ_INST_ID]),
            sizeof(lwm2m_timestamp[SWICTH1_OBJ_INST_ID]),
            LWM2M_RES_DATA_FLAG_RW);
    }

    /* create switch2 object */
    lwm2m_create_object_inst(&LWM2M_OBJ(IPSO_OBJECT_ONOFF_SWITCH_ID, SWITCH2_OBJ_INST_ID));
    lwm2m_set_res_buf(
        &LWM2M_OBJ(IPSO_OBJECT_ONOFF_SWITCH_ID, SWITCH2_OBJ_INST_ID, APPLICATION_TYPE_RID),
        SWITCH2_APP_NAME, sizeof(SWITCH2_APP_NAME), sizeof(SWITCH2_APP_NAME),
        LWM2M_RES_DATA_FLAG_RO);

    if (IS_ENABLED(CONFIG_LWM2M_IPSO_ONOFF_SWITCH_VERSION_1_1))
    {
        lwm2m_set_res_buf(
            &LWM2M_OBJ(IPSO_OBJECT_ONOFF_SWITCH_ID, SWITCH2_OBJ_INST_ID, TIMESTAMP_RID),
            &lwm2m_timestamp[SWITCH2_OBJ_INST_ID],
            sizeof(lwm2m_timestamp[SWITCH2_OBJ_INST_ID]),
            sizeof(lwm2m_timestamp[SWITCH2_OBJ_INST_ID]),
            LWM2M_RES_DATA_FLAG_RW);
    }

    return 0;
}
LWM2M_APP_INIT(lwm2m_init_onoff_switch);

static bool app_event_handler_switch(const struct app_event_header *aeh)
{
    if (is_ui_input_event(aeh))
    {
        struct ui_input_event *event = cast_ui_input_event(aeh);

        if (event->type != ON_OFF_SWITCH)
        {
            return false;
        }

        switch (event->device_number)
        {
        case 1:
            lwm2m_set_bool(&LWM2M_OBJ(IPSO_OBJECT_ONOFF_SWITCH_ID,
                                      SWICTH1_OBJ_INST_ID,
                                      DIGITAL_INPUT_STATE_RID),
                           event->state);
            if (IS_ENABLED(CONFIG_LWM2M_IPSO_ONOFF_SWITCH_VERSION_1_1))
            {
                set_ipso_obj_timestamp(IPSO_OBJECT_ONOFF_SWITCH_ID,
                                       SWICTH1_OBJ_INST_ID);
            }
            break;

        case 2:
            lwm2m_set_bool(&LWM2M_OBJ(IPSO_OBJECT_ONOFF_SWITCH_ID,
                                      SWITCH2_OBJ_INST_ID,
                                      DIGITAL_INPUT_STATE_RID),
                           event->state);
            if (IS_ENABLED(CONFIG_LWM2M_IPSO_ONOFF_SWITCH_VERSION_1_1))
            {
                set_ipso_obj_timestamp(IPSO_OBJECT_ONOFF_SWITCH_ID,
                                       SWITCH2_OBJ_INST_ID);
            }
            break;

        default:
            return false;
        }

        LOG_DBG("Switch %d changed state to %d.", event->device_number, event->state);
        return true;
    }

    return false;
}

APP_EVENT_LISTENER(onoff_switch, app_event_handler_switch);
APP_EVENT_SUBSCRIBE(onoff_switch, ui_input_event);

static int device_factory_default_cb(uint16_t obj_inst_id, uint8_t *args, uint16_t args_len)
{
    ARG_UNUSED(args);
    ARG_UNUSED(args_len);

    LOG_INF("DEVICE: FACTORY DEFAULT (TODO)");

    return 0;
}

int lwm2m_app_init_device(char *serial_num)
{
    const void *hw_str = CONFIG_SOC;
    uint16_t hw_str_len = sizeof(CONFIG_SOC);
    const char *client_sw_ver = (strlen(CONFIG_APP_CUSTOM_VERSION) > 0) ? CONFIG_APP_CUSTOM_VERSION : NCS_VERSION_STRING;

    if (IS_ENABLED(CONFIG_SOC_SERIES_NRF91X))
    {
        int err;
        static char hw_buf[sizeof("nRF91__ ____ ___ ")];

        err = modem_info_get_hw_version(hw_buf, sizeof(hw_buf));
        if (err == 0)
        {
            hw_str = hw_buf;
            hw_str_len = strlen(hw_buf) + 1;
        }
        else
        {
            LOG_ERR("modem_info_get_hw_version() failed, err %d", err);
        }
    }

    lwm2m_set_res_buf(&LWM2M_OBJ(LWM2M_OBJECT_DEVICE_ID, 0, MANUFACTURER_RID),
                      CONFIG_APP_MANUFACTURER, sizeof(CONFIG_APP_MANUFACTURER),
                      sizeof(CONFIG_APP_MANUFACTURER), LWM2M_RES_DATA_FLAG_RO);
    lwm2m_set_res_buf(&LWM2M_OBJ(LWM2M_OBJECT_DEVICE_ID, 0, MODEL_NUMBER_RID),
                      CLIENT_MODEL_NUMBER, sizeof(CLIENT_MODEL_NUMBER),
                      sizeof(CLIENT_MODEL_NUMBER), LWM2M_RES_DATA_FLAG_RO);
    lwm2m_set_res_buf(&LWM2M_OBJ(LWM2M_OBJECT_DEVICE_ID, 0, SERIAL_NUMBER_RID),
                      serial_num, strlen(serial_num), strlen(serial_num),
                      LWM2M_RES_DATA_FLAG_RO);
    lwm2m_register_exec_callback(&LWM2M_OBJ(LWM2M_OBJECT_DEVICE_ID, 0,
                                            FACTORY_RESET_RID),
                                 device_factory_default_cb);
    lwm2m_set_res_buf(&LWM2M_OBJ(LWM2M_OBJECT_DEVICE_ID, 0, UTC_OFFSET_RID),
                      utc_offset, sizeof(utc_offset), sizeof(utc_offset), 0);
    lwm2m_set_res_buf(&LWM2M_OBJ(LWM2M_OBJECT_DEVICE_ID, 0, TIMEZONE_RID),
                      timezone, sizeof(timezone), sizeof(timezone), 0);
    lwm2m_set_res_buf(&LWM2M_OBJ(LWM2M_OBJECT_DEVICE_ID, 0, DEVICE_TYPE_RID),
                      CONFIG_APP_DEVICE_TYPE, sizeof(CONFIG_APP_DEVICE_TYPE),
                      sizeof(CONFIG_APP_DEVICE_TYPE), LWM2M_RES_DATA_FLAG_RO);
    lwm2m_set_res_buf(&LWM2M_OBJ(LWM2M_OBJECT_DEVICE_ID, 0, HARDWARE_VERSION_RID),
                      (void *)hw_str, hw_str_len, hw_str_len, LWM2M_RES_DATA_FLAG_RO);
    lwm2m_set_res_buf(&LWM2M_OBJ(LWM2M_OBJECT_DEVICE_ID, 0, SOFTWARE_VERSION_RID),
                      (void *)client_sw_ver, strlen(client_sw_ver) + 1,
                      strlen(client_sw_ver) + 1, LWM2M_RES_DATA_FLAG_RO);
    lwm2m_set_res_buf(&LWM2M_OBJ(LWM2M_OBJECT_DEVICE_ID, 0, BATTERY_STATUS_RID), &bat_status,
                      sizeof(bat_status), sizeof(bat_status), 0);
    lwm2m_set_res_buf(&LWM2M_OBJ(LWM2M_OBJECT_DEVICE_ID, 0, MEMORY_TOTAL_RID),
                      &mem_total, sizeof(mem_total), sizeof(mem_total), 0);

    /* add power source resource instances */
    lwm2m_create_res_inst(&LWM2M_OBJ(LWM2M_OBJECT_DEVICE_ID, 0, POWER_SOURCE_RID, 0));
    lwm2m_set_res_buf(&LWM2M_OBJ(LWM2M_OBJECT_DEVICE_ID, 0, POWER_SOURCE_RID, 0),
                      &bat_idx, sizeof(bat_idx), sizeof(bat_idx), 0);
    lwm2m_create_res_inst(&LWM2M_OBJ(LWM2M_OBJECT_DEVICE_ID, 0, POWER_SOURCE_VOLTAGE_RID, 0));
    lwm2m_set_res_buf(&LWM2M_OBJ(LWM2M_OBJECT_DEVICE_ID, 0, POWER_SOURCE_VOLTAGE_RID, 0),
                      &bat_mv, sizeof(bat_mv), sizeof(bat_mv), 0);
    lwm2m_create_res_inst(&LWM2M_OBJ(LWM2M_OBJECT_DEVICE_ID, 0, POWER_SOURCE_CURRENT_RID, 0));
    lwm2m_set_res_buf(&LWM2M_OBJ(LWM2M_OBJECT_DEVICE_ID, 0, POWER_SOURCE_CURRENT_RID, 0),
                      &bat_ma, sizeof(bat_ma), sizeof(bat_ma), 0);
    lwm2m_create_res_inst(&LWM2M_OBJ(LWM2M_OBJECT_DEVICE_ID, 0, POWER_SOURCE_RID, 1));
    lwm2m_set_res_buf(&LWM2M_OBJ(LWM2M_OBJECT_DEVICE_ID, 0, POWER_SOURCE_RID, 1),
                      &usb_idx, sizeof(usb_idx), sizeof(usb_idx), 0);
    lwm2m_create_res_inst(&LWM2M_OBJ(LWM2M_OBJECT_DEVICE_ID, 0, POWER_SOURCE_VOLTAGE_RID, 1));
    lwm2m_set_res_buf(&LWM2M_OBJ(LWM2M_OBJECT_DEVICE_ID, 0, POWER_SOURCE_VOLTAGE_RID, 1),
                      &usb_mv, sizeof(usb_mv), sizeof(usb_mv), 0);
    lwm2m_create_res_inst(&LWM2M_OBJ(LWM2M_OBJECT_DEVICE_ID, 0, POWER_SOURCE_CURRENT_RID, 1));
    lwm2m_set_res_buf(&LWM2M_OBJ(LWM2M_OBJECT_DEVICE_ID, 0, POWER_SOURCE_CURRENT_RID, 1),
                      &usb_ma, sizeof(usb_ma), sizeof(usb_ma), 0);

    lwm2m_set_res_buf(&LWM2M_OBJ(LWM2M_OBJECT_DEVICE_ID, 0, BATTERY_LEVEL_RID),
                      &bat_level, sizeof(bat_level), sizeof(bat_level), 0);
    return 0;
}

void set_ipso_obj_timestamp(int ipso_obj_id, unsigned int obj_inst_id)
{
    int ret;

    ret = lwm2m_set_time(&LWM2M_OBJ(ipso_obj_id, obj_inst_id, TIMESTAMP_RID), time(NULL));
    if (ret)
    {
        LOG_ERR("Unable to set timestamp");
    }
}

static time_t gnss_mktime(struct nrf_modem_gnss_datetime *date)
{
    struct tm tm = {
        .tm_sec = date->seconds,
        .tm_min = date->minute,
        .tm_hour = date->hour,
        .tm_mday = date->day,
        .tm_mon = date->month - 1,
        .tm_year = date->year - 1900};
    return timeutil_timegm(&tm);
}

static bool app_event_handler_gnss(const struct app_event_header *aeh)
{
    if (is_gnss_pvt_event(aeh))
    {
        struct gnss_pvt_event *event = cast_gnss_pvt_event(aeh);

        double latitude = event->pvt.latitude;
        double longitude = event->pvt.longitude;
        double altitude = event->pvt.altitude;
        double speed = event->pvt.speed;
        double radius = event->pvt.accuracy;
        time_t timestamp = gnss_mktime(&event->pvt.datetime);

        lwm2m_set_f64(&LWM2M_OBJ(LWM2M_OBJECT_LOCATION_ID, 0, LATITUDE_RID), latitude);
        lwm2m_set_f64(&LWM2M_OBJ(LWM2M_OBJECT_LOCATION_ID, 0, LONGITUDE_RID), longitude);
        lwm2m_set_f64(&LWM2M_OBJ(LWM2M_OBJECT_LOCATION_ID, 0, ALTITUDE_RID), altitude);
        lwm2m_set_f64(&LWM2M_OBJ(LWM2M_OBJECT_LOCATION_ID, 0, LOCATION_RADIUS_RID), radius);
        lwm2m_set_f64(&LWM2M_OBJ(LWM2M_OBJECT_LOCATION_ID, 0, LOCATION_SPEED_RID), speed);
        lwm2m_set_time(&LWM2M_OBJ(LWM2M_OBJECT_LOCATION_ID, 0, LOCATION_TIMESTAMP_RID),
                       timestamp);

        return true;
    }

    return false;
}

APP_EVENT_LISTENER(location, app_event_handler_gnss);
APP_EVENT_SUBSCRIBE(location, gnss_pvt_event);
