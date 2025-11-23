#ifndef APP_COMMON_H
#define APP_COMMON_H

/* Client State Machine states */
enum client_state {
    START,                  /* Start connection to a server */
    CONNECTING,             /* LwM2M engine is connecting */
    BOOTSTRAP,              /* LwM2M engine is bootstrapping */
    CONNECTED,              /* Client connection established */
    LTE_OFFLINE,            /* LTE offline */
    RECONNECT_AFTER_UPDATE, /* Reconnect after modem update */
    NETWORK_ERROR,           /* Network error + reset */
    DEEP_SLEEP
};

/* Extern global variable */
extern enum client_state client_state;

#endif /* APP_COMMON_H */
