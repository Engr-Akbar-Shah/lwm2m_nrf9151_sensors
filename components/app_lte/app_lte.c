#include <stdio.h>
#include <ctype.h>
#include <date_time.h>
#include <zephyr/kernel.h>
#include <app_event_manager.h>
#include <net/lwm2m_client_utils.h>
#include <zephyr/logging/log.h>
#include <modem/nrf_modem_lib.h>
#include <modem/modem_info.h>
#include <modem/lte_lc.h>
#include <nrf_modem_at.h>

#include "app_common.h"
#include "app_lte.h"

LOG_MODULE_REGISTER(APP_LTE, CONFIG_APP_LOG_LEVEL);

K_MUTEX_DEFINE(lte_mutex);
K_SEM_DEFINE(state_mutex, 0, 1);

uint8_t imei_buf[IMEI_LEN + sizeof("\r\nOK\r\n")];

bool modem_connected_to_network;

void modem_connect(void)
{
    int ret;

    do
    {

        LOG_INF("Connecting to network.");
        LOG_INF("This may take several minutes.");

        ret = lte_lc_connect();
        if (ret < 0)
        {
            LOG_WRN("Failed to establish LTE connection (%d).", ret);
            LOG_WRN("Will retry in a minute.");
            lte_lc_offline();
            k_sleep(K_SECONDS(60));
        }
        else
        {
            enum lte_lc_lte_mode mode;

            lte_lc_lte_mode_get(&mode);
            if (mode == LTE_LC_LTE_MODE_NBIOT)
            {
                LOG_INF("Connected to NB-IoT network");
            }
            else if (mode == LTE_LC_LTE_MODE_LTEM)
            {
                LOG_INF("Connected to LTE network");
            }
            else
            {
                LOG_INF("Connected to unknown network");
            }
        }
    } while (ret < 0);

    if (IS_ENABLED(CONFIG_LWM2M_CLIENT_UTILS_LTE_CONNEVAL))
    {
        ret = lwm2m_utils_enable_conneval(LTE_LC_ENERGY_CONSUMPTION_NORMAL,
                                          CONNEVAL_MAX_DELAY_S, CONNEVAL_POLL_PERIOD_MS);
        if (ret < 0)
        {
            LOG_ERR("Failed to enable conneval (%d)", ret);
        }
        else
        {
            LOG_INF("Conneval enabled");
        }
    }
}

static bool lte_connected(enum lte_lc_nw_reg_status nw_reg_status)
{
    if ((nw_reg_status == LTE_LC_NW_REG_REGISTERED_HOME) ||
        (nw_reg_status == LTE_LC_NW_REG_REGISTERED_ROAMING))
    {
        return true;
    }

    return false;
}

static void lwm2m_lte_reg_handler_notify(enum lte_lc_nw_reg_status nw_reg_status)
{
    bool lte_registered;

    LOG_DBG("LTE NW status: %d", nw_reg_status);
    k_mutex_lock(&lte_mutex, K_FOREVER);
    lte_registered = lte_connected(nw_reg_status);
    if (lte_registered != modem_connected_to_network)
    {
        modem_connected_to_network = lte_registered;
        if (client_state != START && client_state != BOOTSTRAP &&
            client_state != RECONNECT_AFTER_UPDATE)
        {
            k_sem_give(&state_mutex);
        }
    }
    k_mutex_unlock(&lte_mutex);
}

#ifdef CONFIG_LTE_LC_MODEM_SLEEP_NOTIFICATIONS
static void lte_modem_enter_sleep(const struct lte_lc_modem_sleep *event)
{
    switch (event->type)
    {
    case LTE_LC_MODEM_SLEEP_PSM:
    case LTE_LC_MODEM_SLEEP_PROPRIETARY_PSM:
        LOG_INF("Modem Enter PSM, time %lld", event->time);
        break;
    case LTE_LC_MODEM_SLEEP_RF_INACTIVITY:
        LOG_INF("Modem Enter eDRX state, time %lld", event->time);
        break;
    default:
        break;
    }
}
#endif

void lte_notify_handler(const struct lte_lc_evt *const evt)
{
    switch (evt->type)
    {
    case LTE_LC_EVT_NW_REG_STATUS:
        lwm2m_lte_reg_handler_notify(evt->nw_reg_status);
        break;
#ifdef CONFIG_LTE_LC_MODEM_SLEEP_NOTIFICATIONS
    case LTE_LC_EVT_MODEM_SLEEP_ENTER:
        lte_modem_enter_sleep(&evt->modem_sleep);
        break;
#endif
    default:
        break;
    }
}

int app_configure_modem_lte(void)
{
    int ret = nrf_modem_lib_init();
	if (ret < 0)
	{
		LOG_ERR("Unable to init modem library (%d)", ret);
		return 0;
	}

	ret = app_event_manager_init();
	if (ret)
	{
		LOG_ERR("Unable to init Application Event Manager (%d)", ret);
		return 0;
	}

	lte_lc_register_handler(lte_notify_handler);

	ret = modem_info_init();
	if (ret < 0)
	{
		LOG_ERR("Unable to init modem_info (%d)", ret);
		return 0;
	}

	/* query IMEI */
	ret = modem_info_string_get(MODEM_INFO_IMEI, imei_buf, sizeof(imei_buf));
	if (ret < 0)
	{
		LOG_ERR("Unable to get IMEI");
		return 0;
	}
    return ret;
}

int app_deinit_modem_lte(void)
{
    int ret;

    /* Power off the LTE modem */
    ret = lte_lc_power_off();
    if (ret < 0) {
        LOG_ERR("Failed to power off LTE modem (%d)", ret);
        return ret;
    }

    /* Shutdown the modem library */
    ret = nrf_modem_lib_shutdown();
    if (ret < 0) {
        LOG_ERR("Failed to shutdown modem library (%d)", ret);
        return ret;
    }

    LOG_INF("LTE and modem have been deinitialized and powered off.");
    return 0;
}
