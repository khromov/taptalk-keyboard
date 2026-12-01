/* USB HID keyboard, on a composite device that also carries a CDC console.
 *
 * Installing TinyUSB hands the USB PHY from the USB-Serial-JTAG controller to
 * the OTG controller, which kills the serial console. Rather than lose it, we
 * enumerate as CDC + HID and redirect the log to the CDC interface. The cost
 * is that esptool can no longer reset the board into the bootloader over USB:
 * reflashing means holding BOOT and tapping PWR. See docs/hardware.md. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Installs TinyUSB and starts the typing task. Call once, late in boot: it
 * takes the console with it. */
esp_err_t hid_kbd_start(void);

/* Selects the keymap transcripts are typed with, by its stored settings name
 * ("us", "abnt2", ...). Call before hid_kbd_start(); an unknown name falls
 * back to US rather than fail. */
void hid_kbd_set_layout(const char *name);

/* True once a host has enumerated us. There is no point recording with nobody
 * to type into, so this gates the record button. */
bool hid_kbd_mounted(void);

/* Where a keystroke would go if one were typed now: USB while a host has
 * enumerated us there, otherwise Bluetooth while a paired host is connected
 * and encrypted, otherwise nowhere. The same rule each typing operation uses
 * to pick its host (once, at its start). Safe from any task. */
typedef enum {
    HID_HOST_NONE,
    HID_HOST_USB,
    HID_HOST_BLE,
} hid_host_t;

hid_host_t hid_kbd_host(void);

/* Bluetooth is switched on (the Bluetooth screen's switch). It decides where
 * typing goes -- see hid_kbd_host(). */
void hid_kbd_set_bluetooth(bool on);

/* USB-C is delivering power, as the PMIC reports it. TinyUSB is configured
 * bus-powered and never notices the cable being pulled, so "a host has
 * enumerated us" is only believed while there is power on the cable. */
void hid_kbd_set_usb_power(bool present);

/* Types `utf8` on the typing task and posts EV_TYPE_DONE, or EV_TYPE_ABORT if
 * the host went away mid-string. Safe to call from the state machine task. */
esp_err_t hid_kbd_type(const char *utf8);

/* Strikes one chord (hold `mod`, tap `key`, release) on the typing task and
 * reports back with the same EV_TYPE_DONE / EV_TYPE_ABORT events. This is how
 * Send submits a dictation -- typically Enter, or a modifier + Enter. */
esp_err_t hid_kbd_send(uint8_t mod, uint8_t key);

/* What the last hid_kbd_type() to finish put on screen: the characters that
 * advanced the cursor, including any trailing space, so that this many
 * Backspaces take it back exactly. *host (may be NULL) is where it landed.
 * Read it after EV_TYPE_DONE; 0 if the typing was cut short or typed nothing. */
int hid_kbd_last_typed(hid_host_t *host);

/* Strikes `chars` Backspaces on the host the last dictation was typed into:
 * how Undo takes one dictation back, given the count hid_kbd_last_typed()
 * reported for it. Reports back with EV_TYPE_DONE / EV_TYPE_ABORT; does
 * nothing (still EV_TYPE_DONE) if typing now goes to a different host. */
esp_err_t hid_kbd_undo(int chars);

void hid_kbd_abort(void);

#ifdef __cplusplus
}
#endif
