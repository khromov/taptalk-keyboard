#include "hw_button.h"

#include "app_sm.h"
#include "beeper.h"
#include "driver/gpio.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "pmic.h"
#include "ui.h"

static const char *TAG = "button";

/* BOOT pulls GPIO0 low when pressed; the board has its own pull-up. */
#define BOOT_GPIO GPIO_NUM_0

/* Polled rather than interrupt-driven: a contact that bounces needs a debounce
 * timer either way, and 10 ms of latency on a hold-to-talk button is nothing.
 * A level must hold for DEBOUNCE_SAMPLES polls before it counts. */
#define POLL_MS          10
#define DEBOUNCE_SAMPLES 3

/* PWR goes over I2C, so it is polled less often than the GPIO. A second tap
 * within DOUBLE_TAP_MS of the first makes Undo; otherwise the first is Send,
 * which therefore lands DOUBLE_TAP_MS after the tap. */
#define PWR_EVERY        3 /* polls of BOOT per poll of PWR: 30 ms */
#define DOUBLE_TAP_MS    400

static bool s_pwr_ok;

/* Send or Undo from PWR. Same order as the touch handlers -- note the press
 * for the screen, click, post -- except that with nothing pending the state
 * machine would ignore it in silence, which in the dark reads as a dead
 * button. So say so with the error tone instead. */
static void pwr_action(app_event_t ev)
{
    ui_note_hw_button();
    if (!app_sm_has_pending()) {
        ESP_LOGI(TAG, "PWR %s: nothing typed to act on", ev == EV_SEND ? "Send" : "Undo");
        beeper_play(BEEP_ERROR);
        return;
    }
    ESP_LOGI(TAG, "PWR %s", ev == EV_SEND ? "Send" : "Undo");
    beeper_play(BEEP_PRESS);
    app_sm_post(ev);
}

static void pwr_poll(void)
{
    static bool tap_pending;
    static int64_t tap_us;
    const int64_t now = esp_timer_get_time();

    const uint8_t ev = pmic_pwrkey_poll();
    if (ev != 0) {
        ESP_LOGI(TAG, "PWR key events 0x%02x", ev);
    }
    if (ev & PMIC_PWRKEY_SHORT) {
        if (tap_pending && now - tap_us <= DOUBLE_TAP_MS * 1000) {
            tap_pending = false;
            pwr_action(EV_UNDO);
            return;
        }
        tap_pending = true;
        tap_us = now;
        return;
    }
    if (tap_pending && now - tap_us > DOUBLE_TAP_MS * 1000) {
        tap_pending = false;
        pwr_action(EV_SEND);
    }
}

static void button_task(void *arg)
{
    (void)arg;
    bool pressed = false;
    int agree = 0;
    int pwr_tick = 0;

    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
        if (s_pwr_ok && ++pwr_tick >= PWR_EVERY) {
            pwr_tick = 0;
            pwr_poll();
        }
        const bool level_pressed = gpio_get_level(BOOT_GPIO) == 0;
        if (level_pressed == pressed) {
            agree = 0;
            continue;
        }
        if (++agree < DEBOUNCE_SAMPLES) {
            continue;
        }
        agree = 0;
        pressed = level_pressed;

        /* Same order as the touch handlers: the tone is bound to the button,
         * not to what the state machine makes of it, so a refused press still
         * clicks (and then gets the error tone). */
        if (pressed) {
            ESP_LOGD(TAG, "BOOT pressed");
            ui_note_hw_button();
            beeper_play(BEEP_PRESS);
            app_sm_post(EV_BTN_PRESS);
        } else {
            ESP_LOGD(TAG, "BOOT released");
            beeper_play(BEEP_RELEASE);
            app_sm_post(EV_BTN_RELEASE);
        }
    }
}

esp_err_t hw_button_start(void)
{
    const gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << BOOT_GPIO,
        .mode         = GPIO_MODE_INPUT,
        .pull_up_en   = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE,
    };
    ESP_RETURN_ON_ERROR(gpio_config(&cfg), TAG, "gpio0");

    s_pwr_ok = pmic_pwrkey_init() == ESP_OK;
    if (!s_pwr_ok) {
        ESP_LOGW(TAG, "PWR key unavailable; Send and Undo are on-screen only");
    }

    /* Core 1 with the state machine and audio. Tiny stack: it only polls. */
    ESP_RETURN_ON_FALSE(
        xTaskCreatePinnedToCore(button_task, "button", 2560, NULL, 4, NULL, 1) == pdPASS,
        ESP_FAIL, TAG, "task");
    ESP_LOGI(TAG, "BOOT is hold-to-talk; PWR taps Send, double-taps Undo");
    return ESP_OK;
}
