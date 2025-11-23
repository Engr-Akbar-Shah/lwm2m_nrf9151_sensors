#include <stdio.h>
#include <ctype.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <modem/lte_lc.h>

#include "app_lwm2m_obj.h"
#include "app_lwm2m.h"
#include "app_ui.h"
#include "app_events.h"
#include "app_gnss.h"
#include "app_sleep.h"
#include "app_mcp9800.h"
#include "app_lis2dw12tr.h"

#define APP_BANNER "*******ZANE SYSTEMS nRF9151*******"

LOG_MODULE_REGISTER(APP_MAIN, CONFIG_APP_LOG_LEVEL);

int main(void)
{
	int ret;

	LOG_INF(APP_BANNER);

	init_user_buttons();
	app_lis2dw12tr_init();
	app_mcp9800_init();

	/*Setup and configure modema and LTE*/
	ret = app_configure_modem_lte();
	if (ret != 0)
	{
		return 0;
	}

	/* use IMEI as unique endpoint name */
	snprintk(endpoint_name, sizeof(endpoint_name), "%s%.*s", CONFIG_APP_ENDPOINT_PREFIX,
			 IMEI_LEN, imei_buf);
	LOG_INF("endpoint: %s", (char *)endpoint_name);
	/* Setup LwM2M */
	ret = lwm2m_setup();
	if (ret < 0)
	{
		LOG_ERR("Failed to setup LWM2M fields (%d)", ret);
		return 0;
	}

	modem_connect();

#if defined(CONFIG_APP_GNSS)
	initialise_gnss();
	lte_lc_func_mode_set(LTE_LC_FUNC_MODE_ACTIVATE_GNSS);
	k_msleep(1000);
	start_gnss();
#endif

#if defined(CONFIG_APP_LWM2M_CONFORMANCE_TESTING)
	k_work_init_delayable(&send_periodical_work, send_periodically_work_handler);
#endif

	while (true)
	{
		if (lwm2m_security_needs_bootstrap())
		{
			bootstrap_flags = LWM2M_RD_CLIENT_FLAG_BOOTSTRAP;
		}
		else
		{
			bootstrap_flags = 0;
		}

		k_mutex_lock(&lte_mutex, K_FOREVER);

		switch (client_state)
		{
		case START:
			LOG_INF("Client connect to server");
			lwm2m_client_start();
			break;

		case BOOTSTRAP:
			state_set_and_unlock(BOOTSTRAP);
			LOG_INF("LwM2M is bootstrapping");
			break;

		case CONNECTING:
			LOG_INF("LwM2M is connecting to server");
			k_mutex_unlock(&lte_mutex);
			break;

		case CONNECTED:
			if (!modem_connected_to_network)
			{
				/* LTE connection down suspend LwM2M engine */
				suspend_lwm2m_engine();
			}
			else
			{
				k_mutex_unlock(&lte_mutex);
				LOG_INF("LwM2M is connected to server");
				if (update_session_lifetime)
				{
					app_rd_client_update_lifetime();
				}

#if defined(CONFIG_APP_LWM2M_CONFORMANCE_TESTING)
				lwm2m_register_server_send_mute_cb();
#endif
				/* Get current time and date */
				date_time_update_async(date_time_event_handler);
			}
			break;

		case LTE_OFFLINE:
			if (modem_connected_to_network)
			{
				state_trigger_and_unlock(CONNECTING);
				LOG_INF("Resume LwM2M engine");
				ret = lwm2m_engine_resume();
				if (ret)
				{
					LOG_ERR("LwM2M engine Resume fail %d", ret);
				}
			}
			else
			{
				LOG_INF("LTE Offline");
				k_mutex_unlock(&lte_mutex);
			}
			break;

		case RECONNECT_AFTER_UPDATE:
			/* Enable client reconnect */
			LOG_INF("Restart modem and client after an update");
			state_trigger_and_unlock(START);
			modem_connect();
			break;

		case NETWORK_ERROR:
			/* Stop the LwM2M engine. */
			state_trigger_and_unlock(START);
			app_lwm2m_rd_client_stop();

			/* Set network state to start for blocking LTE */
			if (reconnect)
			{
				reconnect = false;

				LOG_INF("LwM2M restart requested. The sample will try to"
						" re-establish network connection.");

				/* Try to reconnect to the network. */
				ret = lte_lc_offline();
				if (ret < 0)
				{
					LOG_ERR("Failed to put LTE link in offline state (%d)",
							ret);
				}
				modem_connect();
			}
			break;
		case DEEP_SLEEP:
			app_lwm2m_stop();
			app_deinit_modem_lte();
			enter_device_deep_sleep();
			break;
		}

		/* Wait for statmachine update event */
		k_sem_take(&state_mutex, K_FOREVER);
	}

	return 0;
}
