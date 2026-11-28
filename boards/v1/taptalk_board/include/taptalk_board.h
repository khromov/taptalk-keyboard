/* Waveshare ESP32-S3-Touch-AMOLED-1.8, revision V1: SH8601 display, FT3168 touch.
 *
 * Everything that differs between the two revisions lives in this header and
 * in the BSP version next to it. The rest of the firmware is shared. */
#pragma once

#define BOARD_REV "v1"
#define BOARD_DESC "V1 (SH8601 + FT3168)"

/* The BSP drives the FT3168 through esp_lcd_touch_ft5x06, at this address. */
#define BOARD_TOUCH_NAME "FT3168"
#define BOARD_TOUCH_I2C_ADDR 0x38

/* The OTHER revision's touch controller (V2's CST816). If it answers and ours
 * does not, this image was flashed onto a V2 board, whose CO5300 panel the V1
 * BSP cannot drive: the screen stays black. */
#define BOARD_OTHER_REV "v2"
#define BOARD_OTHER_TOUCH_I2C_ADDR 0x15

/* This FT3168 panel under-reports its coordinate range: a full-surface drag
 * measured raw X in 27..339 (nominal 0..368) and raw Y in 41..411 (nominal
 * 0..448), so it never reaches the display edges and the corner controls --
 * Wi-Fi, Send, Undo -- were untappable. app_main.c stretches this band to the
 * full panel. */
#define BOARD_TOUCH_RAW_X_MIN 27
#define BOARD_TOUCH_RAW_X_MAX 339
#define BOARD_TOUCH_RAW_Y_MIN 41
#define BOARD_TOUCH_RAW_Y_MAX 411

/* V1 has always come up, cold or warm, without the firmware driving the
 * panel's power and reset lines on its expander, so they are left alone. */
#define BOARD_PANEL_POWER_VIA_EXPANDER 0
