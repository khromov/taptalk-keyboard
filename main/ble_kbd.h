/* Bluetooth LE keyboard (HID over GATT), on NimBLE.
 *
 * The second way to reach a host, after USB: hid_kbd.c types over USB while a
 * host has enumerated us there, and over Bluetooth otherwise. Same report
 * format as USB (report ID 1, 8-byte boot keyboard report), so typeplan's
 * frames go out unchanged.
 *
 * Pairing is gated. A NEW host can pair only while the pairing window is open:
 * whenever nothing is paired yet, and for BLE_PAIR_WINDOW_S after power-on.
 * Outside it the board is not discoverable, and a host that tries anyway is
 * dropped. A host that is already paired can always reconnect. Without the gate
 * anyone nearby could pair while your computer is away and receive the next
 * dictation. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#define BLE_PAIR_WINDOW_S 180

typedef enum {
    BLE_KBD_OFF,       /* not running, or no host and not pairable */
    BLE_KBD_PAIRABLE,  /* discoverable: a new host may pair now */
    BLE_KBD_CONNECTED, /* a paired host is connected and listening */
} ble_kbd_status_t;

/* Brings up the controller, the NimBLE host and the HID service, and starts
 * advertising. Call after nvs_flash_init(): bonds live in NVS. */
esp_err_t ble_kbd_start(void);

/* A paired, encrypted host has subscribed to our input reports. */
bool ble_kbd_ready(void);

ble_kbd_status_t ble_kbd_status(void);

/* Sends one 8-byte keyboard report. Blocks briefly while the stack's buffers
 * drain; returns false if the host went away or the stack stayed full. Call
 * from one task only (hid_kbd.c's typing task). */
bool ble_kbd_send_report(uint8_t mod, uint8_t key);

/* Deletes every bond, drops any connection, and reopens pairing. */
void ble_kbd_forget_all(void);
