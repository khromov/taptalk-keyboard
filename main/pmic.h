/* AXP2101 power management.
 *
 * Per the board schematic, ALDO1 supplies the ES8311's analog rail and the
 * microphone. With ALDO1 off the codec still enumerates on I2C and records
 * pure silence, with nothing in any log to explain why.
 *
 * Halo's board bring-up, inside ui_init(), writes register 0x90 = 0x00: every
 * LDO off, ALDO1 included. (Halo's own audio module would switch ALDO1 back on
 * around each sound it plays; that module is never started here.) So
 * pmic_init() runs after ui_init() and before the codec is opened, and puts
 * ALDO1 back at 3.3 V itself.
 *
 * Halo also owns the PWR key: it enables the key's interrupt flags (0x41),
 * reads and clears them (0x49) every 100 ms, and hands presses to the UI. This
 * file never touches those registers -- a second reader would steal presses. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool present;      /* chip answered on I2C with a plausible ID */
    uint8_t chip_id;   /* register 0x03 */
    bool aldo1_on;     /* after our write */
    uint16_t aldo1_mv; /* after our write */
} pmic_status_t;

/* Probes the AXP2101 on the shared I2C bus, dumps its rail configuration to
 * the log, then ensures ALDO1 is enabled at 3.3 V. Every write is
 * read-modify-write.
 *
 * The bus is Halo's (board_i2c_bus()), so this must run after ui_init();
 * before it, it returns ESP_ERR_INVALID_STATE. Returns ESP_ERR_NOT_FOUND if
 * the chip does not answer or is not an AXP2101, in which case no write is
 * attempted.
 *
 * Idempotent: the first success is cached, and later calls (the state
 * machine's first action) return that result without touching the chip. A
 * failed call is not cached, so a later one tries again. */
esp_err_t pmic_init(pmic_status_t *out);

/* Is USB-C delivering power right now?
 *
 * TinyUSB's tud_mounted() is configured bus-powered (self_powered = false), so
 * it assumes VBUS is present whenever the firmware is running -- and this board
 * keeps running on battery after the cable is pulled, so tud_mounted() never
 * reports the unplug and the "USB" icon would stay lit forever. The AXP2101, as
 * the power-path controller, always knows: register 0x00 ("PMU status 1")
 * bit 5 is VBUS-good. Returns false if the chip is absent or the read fails. */
bool pmic_vbus_present(void);

#ifdef __cplusplus
}
#endif
