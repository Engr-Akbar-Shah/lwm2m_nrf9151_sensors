#ifndef APP_LWM2M_H
#define APP_LWM2M_H

#include <stdbool.h>
#include <stdint.h>
#include <date_time.h>
#include <zephyr/net/lwm2m.h>
#include <net/lwm2m_client_utils.h>
#include "app_lte.h"
#include "app_common.h"

extern uint32_t bootstrap_flags;
extern bool reconnect;
extern bool update_session_lifetime;

#define ENDPOINT_NAME_LEN (IMEI_LEN + sizeof(CONFIG_APP_ENDPOINT_PREFIX) + 1)

extern uint8_t endpoint_name[ENDPOINT_NAME_LEN + 1];

void date_time_event_handler(const struct date_time_evt *evt);
void rd_client_event(struct lwm2m_ctx *client, enum lwm2m_rd_client_event client_event);
void rd_client_update_lifetime(int srv_obj_inst);
void state_set_and_unlock(enum client_state new_state);
void state_trigger_and_unlock(enum client_state new_state);
int lwm2m_setup(void);
void suspend_lwm2m_engine(void);
int lwm2m_client_start(void);
void app_rd_client_update_lifetime(void);
void app_lwm2m_rd_client_stop(void);
void app_lwm2m_stop(void);

#endif // APP_LWM2M_H
