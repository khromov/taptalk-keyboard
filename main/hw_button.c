#include "hw_button.h"

#include "app_sm.h"
#include "beeper.h"
#include "driver/gpio.h"
#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ui.h"

static const char *TAG = "button";

/* BOOT pulls GPIO0 low when pressed; the board has its own pull-up. */
#define BOOT_GPIO GPIO_NUM_0

/* Polled rather than interrupt-driven: a contact that bounces needs a debounce
 * timer either way, and 10 ms of latency on a hold-to-talk button is nothing.
 * A level must hold for DEBOUNCE_SAMPLES polls before it counts. */
#define POLL_MS          10
#define DEBOUNCE_SAMPLES 3

static void button_task(void *arg)
{
    (void)arg;
    bool pressed = false;
    int agree = 0;

    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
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

    /* Core 1 with the state machine and audio. Tiny stack: it only polls. */
    ESP_RETURN_ON_FALSE(
        xTaskCreatePinnedToCore(button_task, "button", 2560, NULL, 4, NULL, 1) == pdPASS,
        ESP_FAIL, TAG, "task");
    ESP_LOGI(TAG, "BOOT is hold-to-talk");
    return ESP_OK;
}
