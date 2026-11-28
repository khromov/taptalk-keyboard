/* Waveshare ESP32-S3-Touch-AMOLED-1.8, revision V2: CO5300 display, CST816 touch.
 *
 * Everything that differs between the two revisions lives in this header and
 * in the BSP version next to it. The rest of the firmware is shared. */
#pragma once

#define BOARD_REV "v2"
#define BOARD_DESC "V2 (CO5300 + CST816)"

/* The BSP drives the CST816 through esp_lcd_touch_cst816s, at this address. */
#define BOARD_TOUCH_NAME "CST816"
#define BOARD_TOUCH_I2C_ADDR 0x15

/* The OTHER revision's touch controller (V1's FT3168). If it answers and ours
 * does not, this image was flashed onto a V1 board, whose SH8601 panel the V2
 * BSP cannot drive: the screen stays black. */
#define BOARD_OTHER_REV "v1"
#define BOARD_OTHER_TOUCH_I2C_ADDR 0x38

/* The CST816 covers almost the whole panel: dragging a finger along all four
 * edges reached raw X 9..361 and Y 1..441 (nominal 0..367, 0..447).
 * Pressing into a corner returns the clamped maximum (367, 447), so the
 * corners are left out of the band. app_main.c stretches this band to the
 * full panel, about 2% in each axis. Measured with
 * CONFIG_TAPTALK_LOG_TOUCH_RAW. */
#define BOARD_TOUCH_RAW_X_MIN 9
#define BOARD_TOUCH_RAW_X_MAX 361
#define BOARD_TOUCH_RAW_Y_MIN 1
#define BOARD_TOUCH_RAW_Y_MAX 441

/* The panel's power (P1) and both reset lines (P0 LCD, P2 touch) hang off the
 * IO expander, a TCAL9534 on V2. Without driving them, a V2 board came up
 * fine from power-off but stayed BLACK after a warm reset (the one esptool
 * does after flashing). The BSP never touches these pins. Waveshare's
 * factory firmware drives them on every boot (direction register 0x78, so
 * P0-P2 and P7 are outputs), and app_main.c's panel_power_up repeats that
 * sequence: all off, power, touch reset, LCD reset. A warm boot then starts
 * the panel from the same state a cold one does. */
#define BOARD_PANEL_POWER_VIA_EXPANDER 1
