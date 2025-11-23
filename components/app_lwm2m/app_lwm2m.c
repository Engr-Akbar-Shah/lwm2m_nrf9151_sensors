#include <stdio.h>
#include <zephyr/kernel.h>
#include <app_event_manager.h>
#include <zephyr/logging/log.h>
#include <net/lwm2m_client_utils_location.h>

#include "app_lwm2m_obj.h"
#include "app_ui.h"
#include "app_events.h"
#include "app_gnss.h"
#include "app_lwm2m.h"

LOG_MODULE_REGISTER(APP_LWM2M, CONFIG_APP_LOG_LEVEL);

#if !defined(CONFIG_LTE_LINK_CONTROL)
#error "Missing CONFIG_LTE_LINK_CONTROL"
#endif

#define LWM2M_SECURITY_PRE_SHARED_KEY 0
#define LWM2M_SECURITY_RAW_PUBLIC_KEY 1
#define LWM2M_SECURITY_CERTIFICATE 2
#define LWM2M_SECURITY_NO_SEC 3

uint8_t endpoint_name[ENDPOINT_NAME_LEN + 1];

static struct lwm2m_ctx client = {0};
bool reconnect = false;

uint32_t bootstrap_flags = 0;

/* Enable session lifetime check for initial boot */
bool update_session_lifetime = true;

void client_acknowledge(void)
{
    lwm2m_acknowledge(&client);
}

#if defined(CONFIG_LWM2M_CLIENT_UTILS_LOCATION_ASSISTANCE)
static bool button_callback(const struct app_event_header *aeh)
{
    if (is_ui_input_event(aeh))
    {
        struct ui_input_event *event = cast_ui_input_event(aeh);

        if (event->type != PUSH_BUTTON || event->state == 0)
        {
            return false;
        }

        switch (event->device_number)
        {
        case 1:
#if defined(CONFIG_LWM2M_CLIENT_UTILS_LOCATION_ASSIST_AGNSS) || \
    defined(CONFIG_LWM2M_CLIENT_UTILS_LOCATION_ASSIST_PGPS)
            LOG_INF("Starting GNSS");
            start_gnss();
#else
            LOG_INF("A-GNSS not enabled");
#endif
            break;
        }
    }
    return false;
}

APP_EVENT_LISTENER(app_lwm2m_client, button_callback);
APP_EVENT_SUBSCRIBE(app_lwm2m_client, ui_input_event);
#endif

void state_trigger_and_unlock(enum client_state new_state)
{
    if (new_state != client_state)
    {
        client_state = new_state;
        k_sem_give(&state_mutex);
    }
    k_mutex_unlock(&lte_mutex);
}

int lwm2m_setup(void)
{
    /* Save power by not updating timestamp on device object */
    lwm2m_update_device_service_period(0);

    /* Manufacturer dependent */
    /* use IMEI as serial number */
    lwm2m_app_init_device(imei_buf);
    lwm2m_init_security(&client, endpoint_name, NULL);

    if (sizeof(CONFIG_APP_LWM2M_PSK) > 1)
    {
        /* Write hard-coded PSK key to engine */
        /* First security instance is the right one, because in bootstrap mode, */
        /* it is the bootstrap PSK. In normal mode, it is the server key */
        lwm2m_security_set_psk(0, CONFIG_APP_LWM2M_PSK, sizeof(CONFIG_APP_LWM2M_PSK), true,
                               endpoint_name);
    }

#if defined(CONFIG_LWM2M_CLIENT_UTILS_LOCATION_ASSISTANCE)
    location_event_handler_init(&client);
    location_assistance_retry_init(true);
#endif
    if (IS_ENABLED(CONFIG_LTE_LC_TAU_PRE_WARNING_NOTIFICATIONS) ||
        IS_ENABLED(CONFIG_LWM2M_CLIENT_UTILS_NEIGHBOUR_CELL_LISTENER))
    {
        lwm2m_ncell_handler_register();
    }

    return 0;
}

void date_time_event_handler(const struct date_time_evt *evt)
{
    switch (evt->type)
    {
    case DATE_TIME_OBTAINED_MODEM:
    {
        int64_t time = 0;

        LOG_INF("Obtained date-time from modem");
        date_time_now(&time);
        lwm2m_set_s32(&LWM2M_OBJ(LWM2M_OBJECT_DEVICE_ID, 0, CURRENT_TIME_RID),
                      (int32_t)(time / 1000));
        break;
    }

    case DATE_TIME_OBTAINED_NTP:
    {
        int64_t time = 0;

        LOG_INF("Obtained date-time from NTP server");
        date_time_now(&time);
        lwm2m_set_s32(&LWM2M_OBJ(LWM2M_OBJECT_DEVICE_ID, 0, CURRENT_TIME_RID),
                      (int32_t)(time / 1000));
        break;
    }

    case DATE_TIME_NOT_OBTAINED:
        LOG_INF("Could not obtain date-time update");
        break;

    default:
        break;
    }
}

void rd_client_update_lifetime(int srv_obj_inst)
{
    uint32_t current_lifetime = 0;

    uint32_t lifetime = CONFIG_LWM2M_ENGINE_DEFAULT_LIFETIME;

    struct lwm2m_obj_path path = LWM2M_OBJ(1, srv_obj_inst, 1);

    lwm2m_get_u32(&path, &current_lifetime);

    if (current_lifetime != lifetime)
    {
        /* SET Configured value */
        lwm2m_set_u32(&path, lifetime);
        LOG_DBG("Update session lifetime from %d to %d", current_lifetime, lifetime);
    }
    update_session_lifetime = false;
}

void state_set_and_unlock(enum client_state new_state)
{
    client_state = new_state;
    k_mutex_unlock(&lte_mutex);
}

void rd_client_event(struct lwm2m_ctx *client, enum lwm2m_rd_client_event client_event)
{
    k_mutex_lock(&lte_mutex, K_FOREVER);

    if (client_state == LTE_OFFLINE && client_event != LWM2M_RD_CLIENT_EVENT_ENGINE_SUSPENDED)
    {
        LOG_DBG("Drop network event %d at LTE offline state", client_event);
        k_mutex_unlock(&lte_mutex);
        return;
    }

    lwm2m_utils_connection_manage(client, &client_event);

    switch (client_event)
    {
    case LWM2M_RD_CLIENT_EVENT_SERVER_DISABLED:
    case LWM2M_RD_CLIENT_EVENT_DEREGISTER:
    case LWM2M_RD_CLIENT_EVENT_NONE:
        /* do nothing */
        k_mutex_unlock(&lte_mutex);
        break;

    case LWM2M_RD_CLIENT_EVENT_BOOTSTRAP_REG_FAILURE:
        LOG_DBG("Bootstrap registration failure!");
        state_trigger_and_unlock(NETWORK_ERROR);
        break;

    case LWM2M_RD_CLIENT_EVENT_BOOTSTRAP_REG_COMPLETE:
        LOG_DBG("Bootstrap registration complete");
        update_session_lifetime = true;
        state_trigger_and_unlock(BOOTSTRAP);
        break;

    case LWM2M_RD_CLIENT_EVENT_BOOTSTRAP_TRANSFER_COMPLETE:
        LOG_DBG("Bootstrap transfer complete");
        k_mutex_unlock(&lte_mutex);
        break;

    case LWM2M_RD_CLIENT_EVENT_REGISTRATION_FAILURE:
        LOG_WRN("Registration failure!");
        state_trigger_and_unlock(CONNECTING);
        break;

    case LWM2M_RD_CLIENT_EVENT_REGISTRATION_COMPLETE:
        LOG_DBG("Registration complete");
        state_trigger_and_unlock(CONNECTED);
        break;

    case LWM2M_RD_CLIENT_EVENT_REG_TIMEOUT:
        LOG_DBG("Registration update failure!");
        state_trigger_and_unlock(CONNECTING);
        break;

    case LWM2M_RD_CLIENT_EVENT_REG_UPDATE:
        LOG_DBG("Registration update started");
        k_mutex_unlock(&lte_mutex);
        break;

    case LWM2M_RD_CLIENT_EVENT_REG_UPDATE_COMPLETE:
        LOG_DBG("Registration update complete");
        state_trigger_and_unlock(CONNECTED);
        break;

    case LWM2M_RD_CLIENT_EVENT_DEREGISTER_FAILURE:
        LOG_DBG("Deregister failure!");

        k_mutex_unlock(&lte_mutex);
        break;

    case LWM2M_RD_CLIENT_EVENT_DISCONNECT:
        LOG_DBG("Disconnected");
        if (client_state != RECONNECT_AFTER_UPDATE)
        {
            state_set_and_unlock(START);
        }
        else
        {
            k_mutex_unlock(&lte_mutex);
        }
        break;

    case LWM2M_RD_CLIENT_EVENT_QUEUE_MODE_RX_OFF:
        LOG_DBG("Queue mode RX window closed");
        k_mutex_unlock(&lte_mutex);
        break;

    case LWM2M_RD_CLIENT_EVENT_ENGINE_SUSPENDED:
        LOG_DBG("LwM2M engine suspended");
        k_mutex_unlock(&lte_mutex);
        break;

    case LWM2M_RD_CLIENT_EVENT_NETWORK_ERROR:
        LOG_ERR("LwM2M engine reported a network error.");
        reconnect = true;
        state_trigger_and_unlock(NETWORK_ERROR);
        break;
    }
}

void suspend_lwm2m_engine(void)
{
    int ret;

    state_trigger_and_unlock(LTE_OFFLINE);
    ret = lwm2m_engine_pause();
    if (ret)
    {
        LOG_ERR("LwM2M engine pause fail %d", ret);
        reconnect = true;
        k_mutex_lock(&lte_mutex, K_FOREVER);
        state_trigger_and_unlock(NETWORK_ERROR);
    }
}

int lwm2m_client_start(void)
{
    int ret;
    ret = lwm2m_rd_client_start(&client, endpoint_name, bootstrap_flags,
                                rd_client_event, NULL);
    if (ret)
    {
        state_trigger_and_unlock(NETWORK_ERROR);
    }
    else
    {
        state_trigger_and_unlock(CONNECTING);
    }
    return ret;
}

void app_lwm2m_stop(void)
{
    int ret;

    /* Step 1: Stop and deregister the LwM2M RD client */
    ret = lwm2m_rd_client_stop(&client, rd_client_event, true); // true = deregister
    if (ret < 0) {
        LOG_ERR("Failed to stop LwM2M RD client (%d)", ret);
    } else {
        LOG_INF("LwM2M RD client stop requested.");
    }

    /* Step 2: Wait for disconnect event (optional, but recommended for clean shutdown) */
    // You may want to wait for LWM2M_RD_CLIENT_EVENT_DISCONNECT in your event handler
    // before proceeding to deep sleep.

    /* Step 3: (Optional) Stop the LwM2M engine directly if you want to be extra sure */
    // ret = lwm2m_engine_stop(&client);
    // if (ret < 0) {
    //     LOG_ERR("Failed to stop LwM2M engine (%d)", ret);
    // } else {
    //     LOG_INF("LwM2M engine stopped.");
    // }
}

inline void app_rd_client_update_lifetime(void)
{
    /* Read a current server  lifetime value */
					rd_client_update_lifetime(client.srv_obj_inst);
}

inline void app_lwm2m_rd_client_stop(void)
{
    lwm2m_rd_client_stop(&client, rd_client_event, false);
}