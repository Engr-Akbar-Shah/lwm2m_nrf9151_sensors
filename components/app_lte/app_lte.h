#ifndef APP_LTE_H
#define APP_LTE_H

#define IMEI_LEN 15

#define CONNEVAL_MAX_DELAY_S 60
#define CONNEVAL_POLL_PERIOD_MS 5000

extern struct k_mutex lte_mutex;
extern struct k_sem state_mutex;

extern uint8_t imei_buf[IMEI_LEN + sizeof("\r\nOK\r\n")];

extern bool modem_connected_to_network;

void modem_connect(void);

int app_configure_modem_lte(void);

int app_deinit_modem_lte(void);

#endif // APP_LTE_H
