/* A heartbeat that tells you which task died.
 *
 * A render task can wedge while every other task keeps running: the state
 * machine logs its transitions, the upload succeeds, HID types, and nothing
 * says "the screen stopped drawing thirty seconds ago".
 *
 * So: every task that can plausibly hang bumps a counter, and one low-priority
 * task prints whether those counters are moving. */
#pragma once

#include <stdint.h>

#include "esp_err.h"

/* Bumped from the UI's frame, the audio capture task, and the state machine. */
void diag_beat_ui(void);
void diag_beat_audio(void);
void diag_beat_sm(void);

/* Spawns the reporter. Call last, once everything else is up. */
esp_err_t diag_start(void);
