/* Screen orientation: one of four fixed ways round, or following the
 * QMI8658 accelerometer.
 *
 * The UI is laid out by alignment, so it reflows for either aspect; the
 * background has one baked image per aspect. LVGL rotates touch input along
 * with the display, so nothing else has to know. */
#pragma once

#include "config_store.h"
#include "esp_err.h"

/* Applies `mode` and, if the accelerometer answers, starts the task that
 * follows it in ORIENT_AUTO. Call after ui_init() and config_load(). Without
 * an accelerometer, auto falls back to the default fixed orientation. */
esp_err_t orient_start(orient_t mode);

/* A new setting from the settings page. Safe from any task. */
void orient_set_mode(orient_t mode);
