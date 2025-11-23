#include <stdio.h>
#include <net/lwm2m_client_utils_location.h>

#include "app_events.h"
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(APP_EVENTS);

static struct lwm2m_ctx *client_ctx;

#define REQUEST_WAIT_INTERVAL K_SECONDS(5)

static const char *ui_input_type_to_string(enum ui_input_type type)
{
    switch (type)
    {
    case PUSH_BUTTON:
        return "Button";

    case ON_OFF_SWITCH:
        return "Switch";

    default:
        return "";
    }
}

static void log_ui_input_event(const struct app_event_header *aeh)
{
    struct ui_input_event *event = cast_ui_input_event(aeh);

    APP_EVENT_MANAGER_LOG(aeh, "%s event: device number = %d, state = %d",
                          ui_input_type_to_string(event->type), event->device_number, event->type);
}

APP_EVENT_TYPE_DEFINE(ui_input_event,
                      log_ui_input_event,
                      NULL,
                      APP_EVENT_FLAGS_CREATE());

#if defined(CONFIG_LWM2M_CLIENT_UTILS_LOCATION_ASSIST_AGNSS)
static void log_gnss_agnss_request_event(const struct app_event_header *eh)
{
    APP_EVENT_MANAGER_LOG(eh, "got agnss request event");
}

APP_EVENT_TYPE_DEFINE(gnss_agnss_request_event, log_gnss_agnss_request_event, NULL,
                      APP_EVENT_FLAGS_CREATE());

#endif
#if defined(CONFIG_LWM2M_CLIENT_UTILS_GROUND_FIX_OBJ_SUPPORT)
static void log_ground_fix_location_request_event(const struct app_event_header *eh)
{
    APP_EVENT_MANAGER_LOG(eh, "got ground fix location request event");
}

APP_EVENT_TYPE_DEFINE(ground_fix_location_request_event, log_ground_fix_location_request_event,
                      NULL, APP_EVENT_FLAGS_CREATE());

static void log_ground_fix_location_inform_event(const struct app_event_header *eh)
{
    APP_EVENT_MANAGER_LOG(eh, "got ground fix location inform event");
}

APP_EVENT_TYPE_DEFINE(ground_fix_location_inform_event, log_ground_fix_location_inform_event, NULL,
                      APP_EVENT_FLAGS_CREATE());
#endif

#if defined(CONFIG_LWM2M_CLIENT_UTILS_LOCATION_ASSIST_AGNSS)
static bool handle_agnss_request(const struct gnss_agnss_request_event *event)
{
    while (location_assistance_agnss_set_mask(&event->agnss_req) == -EAGAIN)
    {
        k_sleep(REQUEST_WAIT_INTERVAL);
    }
    while (location_assistance_agnss_request_send(client_ctx) == -EAGAIN)
    {
        k_sleep(REQUEST_WAIT_INTERVAL);
    }

    return true;
}
#endif

#if defined(CONFIG_LWM2M_CLIENT_UTILS_GROUND_FIX_OBJ_SUPPORT)
static bool handle_ground_fix_location_event(bool send_back)
{
    ground_fix_set_report_back(send_back);
    location_assistance_ground_fix_request_send(client_ctx);

    return true;
}
#endif

static bool event_handler(const struct app_event_header *eh)
{
    if (client_ctx == 0)
    {
        return false;
    }
#if defined(CONFIG_LWM2M_CLIENT_UTILS_LOCATION_ASSIST_AGNSS)
    if (is_gnss_agnss_request_event(eh))
    {
        struct gnss_agnss_request_event *event = cast_gnss_agnss_request_event(eh);

        handle_agnss_request(event);
        return true;
    }
#endif
#if defined(CONFIG_LWM2M_CLIENT_UTILS_GROUND_FIX_OBJ_SUPPORT)
    if (is_ground_fix_location_request_event(eh))
    {
        handle_ground_fix_location_event(true);
        return true;
    }
    else if (is_ground_fix_location_inform_event(eh))
    {
        handle_ground_fix_location_event(false);
        return true;
    }
#endif

    return false;
}

APP_EVENT_LISTENER(location_handler, event_handler);
#if defined(CONFIG_LWM2M_CLIENT_UTILS_LOCATION_ASSIST_AGNSS)
APP_EVENT_SUBSCRIBE(location_handler, gnss_agnss_request_event);
#endif
#if defined(CONFIG_LWM2M_CLIENT_UTILS_GROUND_FIX_OBJ_SUPPORT)
APP_EVENT_SUBSCRIBE(location_handler, ground_fix_location_request_event);
APP_EVENT_SUBSCRIBE(location_handler, ground_fix_location_inform_event);
#endif

int location_event_handler_init(struct lwm2m_ctx *ctx)
{
    int err = 0;

    if (client_ctx == 0)
    {
        client_ctx = ctx;
    }
    else
    {
        err = -EALREADY;
    }

    return err;
}

static void log_gnss_event(const struct app_event_header *aeh)
{
    struct gnss_pvt_event *event = cast_gnss_pvt_event(aeh);

    APP_EVENT_MANAGER_LOG(aeh, "gnss_pvt_event lat: %lf long: %lf alt: %lf",
                          event->pvt.latitude, event->pvt.longitude,
                          (double)event->pvt.altitude);
}

APP_EVENT_TYPE_DEFINE(gnss_pvt_event,
                      log_gnss_event,
                      NULL,
                      APP_EVENT_FLAGS_CREATE());