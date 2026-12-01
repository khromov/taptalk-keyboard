/* Wi-Fi plus SNTP.
 *
 * SNTP is not optional. mbedTLS validates a certificate's notBefore against
 * the system clock, which reads 1970 until we sync, so every HTTPS request
 * fails with a confusing cert error until the time is right. */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "config_store.h"
#include "esp_err.h"

/* netif, the default event loop, and esp_wifi_init(). Must run after NVS is up
 * (app_main does that first) and before either net_wifi_sta_connect() or
 * provisioning_start(), which choose the radio mode between them. */
esp_err_t net_init_common(void);

/* Creates the station netif once. Provisioning needs it to scan; connecting
 * needs it to associate. Idempotent. */
void net_wifi_ensure_sta_netif(void);

/* Resets the STA run-state so the next net_wifi_sta_connect() does a full start.
 * Provisioning calls this when it stops the radio to raise its setup AP. */
void net_wifi_sta_forget(void);

/* Cap Wi-Fi TX power to keep association bursts from browning out the board.
 * Call once right after esp_wifi_start(). */
void net_wifi_limit_tx_power(void);

/* Associates using stored credentials. Posts EV_WIFI_UP on success; a
 * disconnect posts EV_WIFI_DOWN and the state machine owns the retry policy. */
esp_err_t net_wifi_sta_connect(const app_config_t *cfg);

/* Stops the station so the next net_wifi_sta_connect() joins with new
 * credentials. The disconnect this causes is deliberate and posts nothing. */
void net_wifi_sta_stop(void);

/* The network we are on and our address on it, for the Wi-Fi screen. False
 * while not associated with an address. */
bool net_wifi_sta_info(char *ssid, size_t ssid_cap, char *ip, size_t ip_cap);

/* Blocks on its own short-lived task until the clock looks sane, then posts
 * EV_TIME_OK, or EV_TIME_FAIL on timeout. */
void net_sntp_start(void);

uint32_t net_wifi_retries(void);
