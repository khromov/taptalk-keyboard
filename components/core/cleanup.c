#include "core/cleanup.h"

#include <math.h>
#include <stdlib.h>

const cleanup_params_t CLEANUP_DEFAULTS = {
    .target_dbfs  = -24.0f,
    .max_gain_db  = 40.0f,
    .ceiling_dbfs = -1.0f,
    .highpass_hz  = 100.0f,
};

#define FULL_SCALE 32768.0f
#define PI_F       3.14159265f /* M_PI is not C11: glibc hides it under -std=c11 */
/* The first and last 100 ms are left out of the level: whatever is left of
 * the tones and the button's click lives there. */
#define GUARD_FRAMES 5
#define LOOKAHEAD_MS 2
#define RELEASE_MS   60
#define FADE_MS      5
#define RING         128 /* > the look-ahead in samples at any rate up to 48 kHz, a power of two */

typedef struct {
    float b0, b1, b2, a1, a2; /* normalised: a0 == 1 */
    float z1, z2;
} biquad_t;

/* RBJ high-pass, Butterworth Q. With fc 0 it passes everything. */
static biquad_t highpass(float fc, uint32_t rate)
{
    if (fc <= 0.0f) {
        return (biquad_t){.b0 = 1.0f};
    }
    const float w0 = 2.0f * PI_F * fc / (float)rate;
    const float c = cosf(w0), alpha = sinf(w0) / (2.0f * 0.70710678f);
    const float a0 = 1.0f + alpha;
    return (biquad_t){
        .b0 = (1.0f + c) / 2.0f / a0,
        .b1 = -(1.0f + c) / a0,
        .b2 = (1.0f + c) / 2.0f / a0,
        .a1 = -2.0f * c / a0,
        .a2 = (1.0f - alpha) / a0,
    };
}

static inline float step(biquad_t *q, float x) /* transposed direct form II */
{
    const float y = q->b0 * x + q->z1;
    q->z1         = q->b1 * x - q->a1 * y + q->z2;
    q->z2         = q->b2 * x - q->a2 * y;
    return y;
}

static float level_dbfs(float mean_square)
{
    return 10.0f * log10f(fmaxf(mean_square, 1e-3f) / (FULL_SCALE * FULL_SCALE));
}

static int by_value(const void *a, const void *b)
{
    const float x = *(const float *)a, y = *(const float *)b;
    return (x > y) - (x < y);
}

/* Linear interpolation between the closest ranks, as numpy does by default. */
static float percentile(const float *sorted, size_t n, float p)
{
    const float k = (float)(n - 1) * p;
    const size_t lo = (size_t)k;
    const size_t hi = lo + 1 < n ? lo + 1 : lo;
    return sorted[lo] + (sorted[hi] - sorted[lo]) * (k - (float)lo);
}

static int16_t to_pcm(float v)
{
    v = roundf(v);
    return v > 32767.0f ? 32767 : v < -32768.0f ? -32768 : (int16_t)v;
}

size_t cleanup_frames(size_t n, uint32_t rate)
{
    const size_t frame = (size_t)rate * CLEANUP_FRAME_MS / 1000;
    return frame ? n / frame : 0;
}

/* Steps 1 and 2: the speech level of the high-passed clip, from its frames.
 * The filtered samples are not kept: pass 2 filters again, so they are
 * rounded to 16 bits only once, after the gain. */
static void measure(const int16_t *pcm, size_t n, uint32_t rate, const cleanup_params_t *p,
                    float *scratch, cleanup_report_t *r)
{
    const size_t frame  = (size_t)rate * CLEANUP_FRAME_MS / 1000;
    const size_t frames = cleanup_frames(n, rate);
    float *energy = scratch, *sorted = scratch + frames;

    biquad_t q = highpass(p->highpass_hz, rate);
    for (size_t f = 0; f < frames; f++) {
        float sum = 0.0f;
        for (size_t i = f * frame; i < (f + 1) * frame; i++) {
            const float y = step(&q, (float)pcm[i]);
            sum += y * y;
        }
        energy[f] = sum / (float)frame;
    }

    /* Leave the edges out once the clip is long enough to spare them. */
    const size_t guard = frames >= 4 * GUARD_FRAMES + 10 ? GUARD_FRAMES : 0;
    const size_t first = guard, count = frames - 2 * guard;
    r->speech_dbfs = -120.0f;
    r->noise_dbfs  = -120.0f;
    if (count == 0) {
        return;
    }
    for (size_t f = 0; f < count; f++) {
        sorted[f] = level_dbfs(energy[first + f]);
    }
    qsort(sorted, count, sizeof(float), by_value);
    const float noise = percentile(sorted, count, 0.10f);
    const float top   = percentile(sorted, count, 0.95f);
    r->noise_dbfs     = noise;
    if (top - noise < 10.0f || top < -72.0f) {
        return; /* nothing stands out from the floor: not speech */
    }

    /* The power mean of the frames clearly above the floor, each capped at
     * the top, so a click or a clap in one frame cannot drag the level up. */
    const float threshold = fmaxf(noise + 8.0f, top - 25.0f);
    const float cap       = FULL_SCALE * FULL_SCALE * powf(10.0f, top / 10.0f);
    float sum             = 0.0f;
    size_t active         = 0;
    for (size_t f = first; f < first + count; f++) {
        if (level_dbfs(energy[f]) >= threshold) {
            sum += fminf(energy[f], cap);
            active++;
        }
    }
    if (active > 0) {
        r->speech      = true;
        r->speech_dbfs = level_dbfs(sum / (float)active);
    }
}

bool cleanup_run(int16_t *pcm, size_t n, uint32_t rate, const cleanup_params_t *p, float *scratch,
                 cleanup_report_t *r)
{
    const size_t lookahead = (size_t)rate * LOOKAHEAD_MS / 1000;
    if (pcm == NULL || n == 0 || rate == 0 || p == NULL || r == NULL || lookahead + 1 >= RING ||
        (cleanup_frames(n, rate) > 0 && scratch == NULL)) {
        return false;
    }
    *r = (cleanup_report_t){0};
    measure(pcm, n, rate, p, scratch, r);

    if (r->speech) {
        r->gain_db = fminf(fmaxf(p->target_dbfs - r->speech_dbfs, 0.0f), p->max_gain_db);
    }

    /* Pass 2: filter again, apply the gain, and limit with a look-ahead: a
     * sample's gain already falls for a peak up to LOOKAHEAD_MS later, so the
     * peak itself never goes over. The largest value in the look-ahead window
     * is kept in a monotonic queue: indices whose values decrease. Reads run
     * `lookahead` samples ahead of the writes, so it works in place. */
    biquad_t q          = highpass(p->highpass_hz, rate);
    const float gain    = powf(10.0f, r->gain_db / 20.0f);
    const float ceiling = FULL_SCALE * powf(10.0f, p->ceiling_dbfs / 20.0f);
    const float release = expf(-1.0f / ((float)rate * RELEASE_MS / 1000.0f));
    const size_t fade   = (size_t)rate * FADE_MS / 1000 < n / 2 ? (size_t)rate * FADE_MS / 1000 : n / 2;

    float value[RING];
    size_t queue[RING];
    size_t head = 0, tail = 0, next = 0;
    float current = 1.0f, lowest = 1.0f;

    for (size_t i = 0; i < n; i++) {
        for (; next < n && next <= i + lookahead; next++) {
            const float v = gain * step(&q, (float)pcm[next]);
            value[next % RING] = v;
            while (tail > head && fabsf(value[queue[(tail - 1) % RING] % RING]) <= fabsf(v)) {
                tail--;
            }
            queue[tail++ % RING] = next;
        }
        while (queue[head % RING] < i) {
            head++;
        }

        const float peak = fabsf(value[queue[head % RING] % RING]);
        const float want = peak > ceiling ? ceiling / peak : 1.0f;
        current          = want < current ? want : 1.0f - (1.0f - current) * release;
        if (current > want) {
            current = want;
        }
        if (current < 0.999f) {
            r->limited++;
            lowest = fminf(lowest, current);
        }

        float out = value[i % RING] * current;
        if (i < fade) {
            out *= 0.5f * (1.0f - cosf(PI_F * (float)i / (float)fade));
        } else if (i >= n - fade) {
            out *= 0.5f * (1.0f - cosf(PI_F * (float)(n - 1 - i) / (float)fade));
        }
        pcm[i] = to_pcm(out);
    }
    r->max_reduction_db = -20.0f * log10f(lowest);
    return true;
}
