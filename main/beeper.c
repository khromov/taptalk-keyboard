#include "beeper.h"

#include <math.h>
#include <string.h>

#include "audio_capture.h"
#include "board.h"
#include "esp_codec_dev.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

static const char *TAG = "beep";

#define RATE AUDIO_SAMPLE_RATE
#define MAX_MS 60
#define MAX_SAMPLES ((RATE * MAX_MS) / 1000)

/* Loud enough to hear over a room at the default volume, quiet enough not to
 * clip the amplifier or dominate the microphone that is about to start
 * recording. The volume setting scales it in the codec, not here. */
#define AMPLITUDE 7000

typedef struct {
    uint16_t freq_a, freq_b; /* freq_b == 0 for a single tone */
    uint16_t ms;
} tone_spec_t;

/* A press that starts a recording should sound like a start: brief and bright.
 * The release falls, so the pair reads as open-then-close without either being
 * long enough to intrude. */
static const tone_spec_t TONES[] = {
    [BEEP_PRESS]   = {.freq_a = 1320, .freq_b = 0, .ms = BEEP_PRESS_MS},
    [BEEP_RELEASE] = {.freq_a = 880, .freq_b = 0, .ms = 40},
    /* Falling, like the release, but two notes and longer. 440/330 Hz for 55 ms
     * was inaudible on this board's speaker, which barely reproduces anything
     * that low -- and with the screen dark, this tone is the only error report. */
    [BEEP_ERROR]   = {.freq_a = 880, .freq_b = 622, .ms = 70},
};
#define TONE_COUNT (sizeof(TONES) / sizeof(TONES[0]))

static esp_codec_dev_handle_t s_spk;
static QueueHandle_t s_queue;
static int16_t s_pcm[TONE_COUNT][MAX_SAMPLES];
static size_t s_len[TONE_COUNT];

/* What beeper_set_volume() asked for, and what the codec was last set to. Only
 * the beeper task (and beeper_init(), before that task exists) talks to the
 * codec, so a volume change from the UI never races a tone being written. A
 * word-sized int, so a plain volatile is enough between tasks. */
static volatile int s_volume = BEEP_DEFAULT_VOLUME;
static int s_applied = -1;

bool beeper_available(void) { return s_spk != NULL; }

bool beeper_audible(void) { return s_spk != NULL && s_volume > 0; }

void beeper_set_volume(int percent)
{
    s_volume = percent < 0 ? 0 : percent > 100 ? 100 : percent;
}

/* On the beeper task (or in beeper_init(), before it exists). */
static void apply_volume(void)
{
    const int want = s_volume;
    if (want == s_applied || want == 0) {
        return; /* 0 is handled by not playing at all */
    }
    if (esp_codec_dev_set_out_vol(s_spk, want) == ESP_CODEC_DEV_OK) {
        s_applied = want;
        ESP_LOGD(TAG, "volume %d%%", want);
    } else {
        ESP_LOGW(TAG, "could not set volume %d%%", want);
    }
}

/* A raised-cosine (Hann) envelope over the whole tone. Without it, the tone
 * starts and ends on a discontinuity, and a discontinuity is a click -- which
 * is precisely the artefact a confirmation sound must not have. */
static void render(size_t idx)
{
    const tone_spec_t *t = &TONES[idx];
    size_t n = ((size_t)RATE * t->ms) / 1000;
    if (n > MAX_SAMPLES) {
        n = MAX_SAMPLES;
    }
    if (n < 2) {
        s_len[idx] = 0; /* the envelope below divides by n-1 */
        return;
    }
    s_len[idx] = n;

    for (size_t i = 0; i < n; i++) {
        const double phase = (2.0 * M_PI * t->freq_a * i) / RATE;
        double s = sin(phase);

        /* A second voice a fifth below turns the error tone into a blip you
         * notice rather than a beep you ignore. */
        if (t->freq_b != 0) {
            s = 0.6 * s + 0.4 * sin((2.0 * M_PI * t->freq_b * i) / RATE);
        }

        const double env = 0.5 * (1.0 - cos((2.0 * M_PI * i) / (double)(n - 1)));
        s_pcm[idx][i] = (int16_t)(AMPLITUDE * s * env);
    }
}

static void beep_task(void *arg)
{
    (void)arg;
    for (;;) {
        beep_t tone;
        if (xQueueReceive(s_queue, &tone, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        if (s_spk == NULL || (size_t)tone >= TONE_COUNT || s_len[tone] == 0 || s_volume == 0) {
            continue; /* muted since it was queued: drop it */
        }
        apply_volume();
        const int bytes = (int)(s_len[tone] * sizeof(int16_t));
        const int written = esp_codec_dev_write(s_spk, s_pcm[tone], bytes);
        if (written != ESP_CODEC_DEV_OK) {
            ESP_LOGW(TAG, "write failed (%d)", written);
        }
    }
}

void beeper_play(beep_t tone)
{
    if (s_queue == NULL || s_spk == NULL || s_volume == 0) {
        return;
    }
    /* Never block. The caller may be the UI task on a touch-down; a dropped
     * beep is nothing, a stalled UI task is a frozen screen. */
    (void)xQueueSend(s_queue, &tone, 0);
}

esp_err_t beeper_init(void)
{
#if !CONFIG_TAPTALK_BEEP
    ESP_LOGI(TAG, "beeps disabled by Kconfig");
    return ESP_OK;
#else
    /* The same I2S pair as the microphone, at the same 16 kHz. */
    s_spk = board_codec_speaker();
    if (s_spk == NULL) {
        ESP_LOGW(TAG, "no speaker; the device will be silent");
        return ESP_OK; /* never fatal */
    }

    esp_codec_dev_sample_info_t fs = {
        .sample_rate     = RATE,
        .channel         = AUDIO_CHANNELS,
        .bits_per_sample = AUDIO_BITS,
    };
    const int err = esp_codec_dev_open(s_spk, &fs);
    if (err != ESP_CODEC_DEV_OK) {
        ESP_LOGW(TAG, "speaker open failed (%d); staying silent", err);
        s_spk = NULL;
        return ESP_OK;
    }
    /* Whatever beeper_set_volume() said before now, or the default. A device
     * muted from the start sets it on its first audible tone instead. */
    apply_volume();

    for (size_t i = 0; i < TONE_COUNT; i++) {
        render(i);
    }

    s_queue = xQueueCreate(4, sizeof(beep_t));
    if (s_queue == NULL) {
        return ESP_ERR_NO_MEM;
    }
    /* Core 1, with audio. esp_codec_dev_write blocks for the duration of the
     * tone, which is why it does not run on a caller's task. */
    xTaskCreatePinnedToCore(beep_task, "beeper", 3072, NULL, 4, NULL, 1);

    ESP_LOGI(TAG, "speaker up: %d Hz, %d tones", RATE, (int)TONE_COUNT);
    return ESP_OK;
#endif
}
