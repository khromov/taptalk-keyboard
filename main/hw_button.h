/* The BOOT button (GPIO0) as a hold-to-talk button: hold to record, release to
 * transcribe and type, exactly like the on-screen button. It works with the
 * screen dark, and leaves it dark, so the device can be used without looking
 * at it. The press and release tones are the confirmation.
 *
 * BOOT, not PWR: PWR belongs to the AXP2101, and holding it for a few seconds
 * powers the board off, while a dictation can run for minutes. GPIO0 is only a
 * strapping pin at reset. Holding BOOT while the board RESETS still enters
 * download mode, which is how reflashing works. */
#pragma once

#include "esp_err.h"

esp_err_t hw_button_start(void);
