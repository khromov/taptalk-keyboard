/* The two hardware buttons, so the device works without the touch screen.
 *
 * BOOT (GPIO0) is hold-to-talk: hold to record, release to transcribe and
 * type, exactly like the on-screen button. GPIO0 is only a strapping pin at
 * reset; holding BOOT while the board RESETS still enters download mode,
 * which is how reflashing works.
 *
 * PWR taps act on the dictation just typed: one tap is Send, two quick taps
 * are Undo. PWR belongs to the AXP2101, so its taps are read from the PMIC's
 * latched interrupt flags. It cannot be hold-to-talk: holding it powers the
 * board off, and a dictation can run for minutes.
 *
 * Both work with the screen dark and leave it dark; the tones are the
 * confirmation. */
#pragma once

#include "esp_err.h"

esp_err_t hw_button_start(void);
