// ui_power.h — the panel's brightness, and dimming.
//
// Left alone for prefs.dim_s the screen fades to near-dark and stays there, showing what it showed: the same screen,
// only dim (Always On). A touch or either hardware button brings full brightness back at once; that touch presses
// nothing. With Always On switched off the screen goes black instead, and with "Dim after: Never" it stays lit.
//
// Only the picture dims. Wi-Fi, the Bluetooth link and USB stay up and BOOT starts a recording at once, so the chip
// never sleeps and Halo's own sleep (halo_sleep) is not used.
//
// A screen that shows the same picture for hours wears its pixels unevenly, so while dimmed the whole picture sits a
// few pixels off its place, somewhere else every minute (pw_shift_x / pw_shift_y, which every screen's layout applies
// through shifted()).
//
// Dimmed or dark, the screen stands still, so the frames are computed only every fourth refresh, 15 a second, once
// nothing has moved for half a second (halo_frame_every): update() is most of what an idle board does. What can change
// the picture or wake the screen wakes the frames as well, for the next refresh as before (halo_frame_wake: a touch,
// BOOT and PWR, whatever ui.h's setters change, the worker's findings, the battery); what this screen does by the clock
// alone — the minute's shift — comes at most three refreshes late.
// Included from ui.cpp, last.

#define PW_DIM_BRIGHT 28  // the dimmed panel (of 255); never more than half of the brightness set
#define PW_STILL_EVERY 4  // dimmed or dark: a frame every 4th refresh while nothing moves

enum { PW_ACTIVE, PW_FADING, PW_DIM, PW_DARK };
static int pw_mode = PW_ACTIVE;
static HaloSpring pw_power = {1, 0, 1};  // 1 — full brightness, 0 — dimmed (or off)
static float pw_shown;                   // the brightness setting as shown: the slider's steps glide
static int64_t pw_active_us;             // the last touch, button or dictation
static bool pw_swallow;                  // the finger that woke the screen is still down: it presses nothing
static int pw_sent = -1;                 // the brightness last sent to the panel

static uint8_t pw_start_level() {  // the first frame's brightness
#if UI_DEBUG
  const uint8_t b = demo ? dbg.prefs.brightness : prefs.brightness;  // demo mode: the setting from before it
#else
  const uint8_t b = prefs.brightness;
#endif
  return BRIGHT[b <= BRIGHT_STEPS ? b : BRIGHT_STEPS];
}

// Every frame, right after the finger
static void power_tick(float dt) {
  HaloFinger &f = halo_finger;
  const int64_t now = esp_timer_get_time();
  const bool hw = __atomic_exchange_n(&model_hw_button, false, __ATOMIC_RELAXED);
  const bool busy = M.state == ST_RECORDING || M.state == ST_UPLOADING || M.state == ST_TYPING;
#if UI_DEBUG
  if (dbg.dim && pw_mode == PW_ACTIVE) pw_mode = PW_FADING, pw_power.target = 0;  // `ui dim`
  else if (dbg.dim) pw_active_us = 0;
  dbg.dim = false;
  if (demo) {  // demo mode: lit all along — a take is never dimmed, and a touch never only wakes the screen
    if (pw_mode != PW_ACTIVE) pw_mode = PW_ACTIVE, halo_spring_set(pw_power, 1);
    pw_active_us = now, pw_power.target = 1;
  }
#endif
  switch (pw_mode) {
    case PW_ACTIVE:
    case PW_FADING:
      if (f.down || hw || busy || M.setup || off_up) {  // in use: lit (a fade already under way turns back)
        // A finger that lands while the screen is fading out is reaching for a screen that already looks dark: it
        // wakes it and presses nothing, as on a dimmed one
        if (pw_mode == PW_FADING && f.down) pw_swallow = true;
        pw_active_us = now, pw_mode = PW_ACTIVE, pw_power.target = 1;
      } else if (pw_mode == PW_ACTIVE) {
        if (prefs.dim_s && now - pw_active_us > (int64_t)prefs.dim_s * 1000000) pw_mode = PW_FADING, pw_power.target = 0;
      } else if (pw_power.x < 0.01f) {
        pw_mode = prefs.always_on ? PW_DIM : PW_DARK;
      }
      break;
    case PW_DIM:
    case PW_DARK:
      if (f.pressed || hw || busy || M.setup || off_up) {  // back at once, where it was
        pw_swallow = f.down;
        pw_mode = PW_ACTIVE, pw_active_us = now;
        halo_spring_set(pw_power, 1);
      }
      break;
  }
  // The touch that woke the screen is nobody's: hidden from every screen until the finger has lifted
  if (pw_swallow) {
    if (!f.down && !f.released) pw_swallow = false;
    else f.down = f.pressed = f.released = f.tap = f.dragging = f.drag_start = false;
  }
  // Dimmed: eight places on a 7 px circle, one a minute
  static const int8_t SX[8] = {0, 5, 7, 5, 0, -5, -7, -5}, SY[8] = {-7, -5, 0, 5, 7, 5, 0, -5};
  const int place = (int)(now / 60000000) & 7;
  pw_shift_x = pw_mode == PW_DIM ? SX[place] : 0, pw_shift_y = pw_mode == PW_DIM ? SY[place] : 0;

  halo_spring_run(pw_power, K_POWER, dt);
  const float want = pw_start_level();
  pw_shown += (want - pw_shown) * fminf(1, dt * 14);
  if (fabsf(want - pw_shown) < 0.5f) pw_shown = want;
  const float k = halo_clamp01(pw_power.x), low = prefs.always_on ? fminf(PW_DIM_BRIGHT, pw_shown / 2) : 0;
  int level = (int)lroundf(low + (pw_shown - low) * k * k);  // the eye: the fade's end is the slow part
  if (pw_mode == PW_DARK) level = 0;
  if (level != pw_sent) halo_brightness(level), pw_sent = level;
  halo_frame_every(pw_mode == PW_DIM || pw_mode == PW_DARK ? PW_STILL_EVERY : 1);
}

static void power_build() {
  pw_shown = pw_start_level();
  pw_active_us = esp_timer_get_time();
}
