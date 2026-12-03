/* Levelling a dictation before it is uploaded.
 *
 * The microphone records speech well below where recorded speech usually
 * sits (around -45 dBFS while talking at 12 dB of codec gain; -57 at the 0 dB
 * it used to record with), at a level that depends on how far away the mouth
 * was. A transcriber copes with quiet audio up to a
 * point and then gets worse (DSP_REPORT.md, section 3). So, once per clip,
 * after the button is let go:
 *
 *   1. a 100 Hz high-pass: breath and plosive rumble, which carry no words;
 *   2. the speech level, measured so that a click or a clap cannot move it:
 *      20 ms frame levels, the noise floor (10th percentile) and the top
 *      (95th), then the power mean of the frames clearly above the floor,
 *      each capped at the top;
 *   3. one gain for the whole clip that brings that level to a target, so
 *      the signal-to-noise ratio does not change, and nothing at all if no
 *      speech stands out from the floor;
 *   4. a look-ahead peak limiter so the gain never clips, a 50 ms fade in
 *      (against the room's echo of the press tone) and a 5 ms fade out.
 *
 * Deliberately not here: noise suppression, compression and AGC. All three
 * make Whisper-class transcribers worse at the signal-to-noise ratios this
 * microphone gives (DSP_REPORT.md, section 3).
 *
 * Pure, so it has a host test (test/host/test_cleanup.c). */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CLEANUP_FRAME_MS 20

typedef struct {
    float target_dbfs;  /* where the speech level is brought to */
    float max_gain_db;  /* never more than this (a near-silent clip is not a roar) */
    float ceiling_dbfs; /* the limiter's ceiling */
    float highpass_hz;  /* 0: no high-pass */
} cleanup_params_t;

/* -24 dBFS speech, at most +40 dB, peaks at -1 dBFS, high-pass at 100 Hz. */
extern const cleanup_params_t CLEANUP_DEFAULTS;

typedef struct {
    bool speech;            /* speech stood out from the floor, so the gain was applied */
    float speech_dbfs;      /* its level before the gain; -120 with no speech */
    float noise_dbfs;       /* the floor: 10th percentile of the frame levels */
    float gain_db;          /* applied: 0 with no speech */
    uint32_t limited;       /* samples the limiter turned down */
    float max_reduction_db; /* by at most this much */
} cleanup_report_t;

/* Frames of scratch cleanup_run() needs for n samples at rate: two floats
 * each (allocate 2 * this many floats). */
size_t cleanup_frames(size_t n, uint32_t rate);

/* Cleans pcm in place. scratch holds at least 2 * cleanup_frames(n, rate)
 * floats; on the device it is PSRAM. Fills r and returns true; false if the
 * arguments are unusable (pcm then unchanged): a high-pass at or past half
 * the rate, a negative gain, a ceiling above full scale, or one the gain
 * would push below a single LSB.
 *
 * With no quiet at all in the clip (one unbroken phrase from the first sample
 * to the last), the floor cannot be told from the speech, and the clip is
 * left as it was. */
bool cleanup_run(int16_t *pcm, size_t n, uint32_t rate, const cleanup_params_t *p, float *scratch,
                 cleanup_report_t *r);
