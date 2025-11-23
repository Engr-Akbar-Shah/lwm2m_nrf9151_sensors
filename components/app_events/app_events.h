#ifndef APP_EVENTS_H
#define APP_EVENTS_H

#include <zephyr/kernel.h>
#include <nrf_modem_gnss.h>
#include <app_event_manager.h>
#include <app_event_manager_profiler_tracer.h>

#if defined(CONFIG_LWM2M_CLIENT_UTILS_LOCATION_ASSIST_AGNSS)
struct gnss_agnss_request_event {
	struct app_event_header header;

	struct nrf_modem_gnss_agnss_data_frame agnss_req;
};

APP_EVENT_TYPE_DECLARE(gnss_agnss_request_event);

#endif /* CONFIG_LWM2M_CLIENT_UTILS_LOCATION_ASSIST_AGNSS */
#if defined(CONFIG_LWM2M_CLIENT_UTILS_GROUND_FIX_OBJ_SUPPORT)
struct ground_fix_location_request_event {
	struct app_event_header header;
};

APP_EVENT_TYPE_DECLARE(ground_fix_location_request_event);

struct ground_fix_location_inform_event {
	struct app_event_header header;
};

APP_EVENT_TYPE_DECLARE(ground_fix_location_inform_event);
#endif /* CONFIG_LWM2M_CLIENT_UTILS_GROUND_FIX_OBJ_SUPPORT */

struct gnss_pvt_event {
	struct app_event_header header;

	struct nrf_modem_gnss_pvt_data_frame pvt;
};

APP_EVENT_TYPE_DECLARE(gnss_pvt_event);

enum ui_input_type {
	PUSH_BUTTON,
	ON_OFF_SWITCH
};

struct ui_input_event {
	struct app_event_header header;

	enum ui_input_type type;
	uint8_t device_number;
	bool state;
};

APP_EVENT_TYPE_DECLARE(ui_input_event);

#endif // APP_EVENTS_H
