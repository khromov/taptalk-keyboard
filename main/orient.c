#include "orient.h"

#include <math.h>

#include "bsp/esp-bsp.h"
#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "qmi8658.h"
#include "ui.h"

static const char *TAG = "orient";

/* Each fixed setting as an LVGL display rotation. The panel's native frame is
 * portrait (368x448); 270 is the original landscape layout, USB-C at the top. */
static lv_display_rotation_t rotation_of(orient_t mode)
{
    switch (mode) {
    case ORIENT_PORTRAIT_FLIP:  return LV_DISPLAY_ROTATION_180;
    case ORIENT_LANDSCAPE:      return LV_DISPLAY_ROTATION_270;
    case ORIENT_LANDSCAPE_FLIP: return LV_DISPLAY_ROTATION_90;
    case ORIENT_PORTRAIT:
    default:                    return LV_DISPLAY_ROTATION_0;
    }
}

/* Auto-rotate: gravity's dominant in-plane axis picks the rotation. A reading
 * counts only when it is unambiguous -- the board tilted at least ~35 degrees
 * from flat, one axis clearly ahead of the other -- and it must hold for
 * STABLE_SAMPLES in a row, so walking with it does not flip the screen.
 * Lying flat keeps whatever was last chosen. */
#define POLL_MS         200
#define STABLE_SAMPLES  3
#define MIN_TILT_MG     550.0f
#define MIN_LEAD_MG     250.0f
/* A sensor that answers but never samples reads exactly 0, 0, 0 -- which is
 * what it did until it was soft-reset at boot. Report that once, with its
 * registers, rather than silently never rotating. */
#define ZERO_REPORT_SAMPLES 25

/* The real soft reset, from Waveshare's own QMI8658 example. Not
 * qmi8658_reset(): that writes 0x80 to CTRL1, which selects 3-wire SPI rather
 * than resetting anything. The sensor stays powered across an ESP32 reset, so
 * without this it keeps whatever mode the last firmware left it in. */
#define QMI_REG_RESET     0x60
#define QMI_RESET_CMD     0xB0
#define QMI_RESET_WAIT_MS 30
#define QMI_CTRL1_AI      0x60 /* address auto-increment, as the component sets it */

static qmi8658_dev_t s_imu;

/* What the chip itself says: configuration, data-ready status, raw sample. */
static void dump_imu(const char *when)
{
    uint8_t ctrl[9] = {0}, status = 0, raw[6] = {0};
    (void)qmi8658_read_register(&s_imu, QMI8658_CTRL1, ctrl, sizeof(ctrl));
    (void)qmi8658_read_register(&s_imu, QMI8658_STATUS0, &status, 1);
    (void)qmi8658_read_register(&s_imu, QMI8658_AX_L, raw, sizeof(raw));
    ESP_LOGD(TAG, "QMI8658 %s: CTRL1..9 %02X %02X %02X %02X %02X %02X %02X %02X %02X "
                  "STATUS0 %02X raw %02X%02X %02X%02X %02X%02X",
             when, ctrl[0], ctrl[1], ctrl[2], ctrl[3], ctrl[4], ctrl[5], ctrl[6], ctrl[7], ctrl[8],
             status, raw[1], raw[0], raw[3], raw[2], raw[5], raw[4]);
}
static bool s_imu_ok;
static volatile orient_t s_mode = ORIENT_PORTRAIT;

/* Which rotation each "this IMU axis points up" reading selects, measured on a
 * V2 board: upright in portrait (Fixed vertical) reads +1 g on X; landscape
 * with USB-C at the top (Fixed horizontal, 270) reads +1 g on Y. The rest
 * follow by symmetry. */
static bool rotation_from_gravity(float ax, float ay, lv_display_rotation_t *out)
{
    const float fx = fabsf(ax), fy = fabsf(ay);
    if (fx < MIN_TILT_MG && fy < MIN_TILT_MG) {
        return false; /* close to flat: no opinion */
    }
    if (fabsf(fx - fy) < MIN_LEAD_MG) {
        return false; /* near a diagonal: no opinion */
    }
    if (fx > fy) {
        *out = ax > 0 ? LV_DISPLAY_ROTATION_0 : LV_DISPLAY_ROTATION_180;
    } else {
        *out = ay > 0 ? LV_DISPLAY_ROTATION_270 : LV_DISPLAY_ROTATION_90;
    }
    return true;
}

static void orient_task(void *arg)
{
    (void)arg;
    lv_display_rotation_t shown = rotation_of(s_mode), candidate = shown;
    int stable = 0, zeros = 0;

    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
        float ax, ay, az;
        /* In mg (set in orient_start). Not qmi8658_read_accel_mg(): the
         * component declares it but never defines it. */
        if (qmi8658_read_accel(&s_imu, &ax, &ay, &az) != ESP_OK) {
            continue;
        }
        if (ax == 0 && ay == 0 && az == 0) {
            if (++zeros == ZERO_REPORT_SAMPLES) {
                ESP_LOGW(TAG, "accelerometer reads only zeros; auto-rotate cannot work");
                dump_imu("reads zero");
            }
            continue;
        }
        zeros = 0;
        if (s_mode != ORIENT_AUTO) {
            stable = 0;
            continue;
        }

        lv_display_rotation_t r;
        if (!rotation_from_gravity(ax, ay, &r)) {
            stable = 0;
            continue;
        }
        if (r != candidate) {
            candidate = r;
            stable = 1;
            continue;
        }
        if (++stable >= STABLE_SAMPLES && candidate != shown) {
            shown = candidate;
            ESP_LOGI(TAG, "auto-rotate to %d degrees", (int)shown * 90);
            ui_set_rotation(shown);
        }
    }
}

void orient_set_mode(orient_t mode)
{
    if (mode >= ORIENT_COUNT) {
        mode = ORIENT_PORTRAIT;
    }
    if (mode == ORIENT_AUTO && !s_imu_ok) {
        ESP_LOGW(TAG, "no accelerometer; auto-rotate falls back to fixed vertical");
        mode = ORIENT_PORTRAIT;
    }
    s_mode = mode;
    if (mode != ORIENT_AUTO) {
        ui_set_rotation(rotation_of(mode));
    }
    ESP_LOGI(TAG, "orientation mode %d", (int)mode);
}

esp_err_t orient_start(orient_t mode)
{
    i2c_master_bus_handle_t bus = bsp_i2c_get_handle();
    const uint8_t addrs[] = {QMI8658_ADDRESS_HIGH, QMI8658_ADDRESS_LOW};
    for (size_t i = 0; bus != NULL && i < sizeof(addrs) && !s_imu_ok; i++) {
        if (i2c_master_probe(bus, addrs[i], 50) != ESP_OK) {
            continue;
        }
        if (qmi8658_init(&s_imu, bus, addrs[i]) != ESP_OK) {
            continue;
        }
        dump_imu("as found");
        /* Reset, then configure with the sensors off, then enable. */
        (void)qmi8658_write_register(&s_imu, QMI_REG_RESET, QMI_RESET_CMD);
        vTaskDelay(pdMS_TO_TICKS(QMI_RESET_WAIT_MS));
        if (qmi8658_write_register(&s_imu, QMI8658_CTRL1, QMI_CTRL1_AI) == ESP_OK &&
            qmi8658_enable_sensors(&s_imu, 0) == ESP_OK &&
            qmi8658_set_accel_range(&s_imu, QMI8658_ACCEL_RANGE_2G) == ESP_OK &&
            /* A normal-mode rate: the low-power rates (0x0C..0x0F) belong to
             * the chip's separate low-power mode, which nothing here enters. */
            qmi8658_set_accel_odr(&s_imu, QMI8658_ACCEL_ODR_62_5HZ) == ESP_OK &&
            qmi8658_enable_sensors(&s_imu, QMI8658_ENABLE_ACCEL) == ESP_OK) {
            qmi8658_set_accel_unit_mg(&s_imu, true);
            s_imu_ok = true;
            ESP_LOGI(TAG, "QMI8658 accelerometer at 0x%02X", addrs[i]);
            vTaskDelay(pdMS_TO_TICKS(50)); /* a few samples at 62.5 Hz */
            dump_imu("configured");
        }
    }
    if (!s_imu_ok) {
        ESP_LOGW(TAG, "QMI8658 not found; fixed orientations only");
    }

    orient_set_mode(mode);

    if (s_imu_ok) {
        /* Core 1 with the UI. Small: it reads six bytes five times a second. */
        ESP_RETURN_ON_FALSE(
            xTaskCreatePinnedToCore(orient_task, "orient", 3072, NULL, 3, NULL, 1) == pdPASS,
            ESP_FAIL, TAG, "task");
    }
    return ESP_OK;
}
