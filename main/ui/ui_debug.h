// ui_debug.h — bring-up builds only (CONFIG_TAPTALK_ENABLE_HID=n, where Halo takes commands from the console): show
// the screens in states the hardware is not in, to look at them and to take screenshots (tools/halo.py).
//
//   ui state N       pretend the state machine is in app_state_t N (ui state -1 — back to the real one)
//   ui setup 0|1|3   the setup screen down / up / up with Back     ui pending 0|1   a dictation waits for Send or Undo
//   ui wifi 0|1      ui ble 0..2      ui host 0..2 (none, USB, Bluetooth)      ui usb 0|1
//   ui level N       the microphone, 0..100            ui clip MS       the recording's length
//   ui error TEXT    an error line (ui error — none)
//   ui dim           dim now                           ui off           every override off
//
// Only what the screen shows is overridden: the state machine, the radios and the buttons carry on as they are.
// Included from ui.cpp.

static struct {
  volatile int state = -1, setup = -1, pending = -1, wifi = -1, ble = -1, host = -1, usb = -1, level = -1, clip = -1;
  volatile bool has_error = false, dim = false;
  char error[72] = "";
} dbg;

static void dbg_command(const char *a) {
  char key[12] = "";
  int n = 0;
  sscanf(a, "%11s%n", key, &n);
  const char *rest = a + n;
  while (*rest == ' ') rest++;
  const int v = atoi(rest);
  if (!strcmp(key, "state")) dbg.state = v;
  else if (!strcmp(key, "setup")) dbg.setup = v;
  else if (!strcmp(key, "pending")) dbg.pending = v;
  else if (!strcmp(key, "wifi")) dbg.wifi = v;
  else if (!strcmp(key, "ble")) dbg.ble = v;
  else if (!strcmp(key, "host")) dbg.host = v;
  else if (!strcmp(key, "usb")) dbg.usb = v;
  else if (!strcmp(key, "level")) dbg.level = v;
  else if (!strcmp(key, "clip")) dbg.clip = v;
  else if (!strcmp(key, "dim")) dbg.dim = true;

  else if (!strcmp(key, "error")) {
    dbg.has_error = false;
    strlcpy(dbg.error, rest, sizeof(dbg.error));
    dbg.has_error = true;
  } else if (!strcmp(key, "off")) {
    for (volatile int *p : {&dbg.state, &dbg.setup, &dbg.pending, &dbg.wifi, &dbg.ble, &dbg.host, &dbg.usb, &dbg.level,
                            &dbg.clip})
      *p = -1;
    dbg.has_error = false;
  } else {
    LOG("ui state|setup|pending|wifi|ble|host|usb|level|clip N, ui error TEXT, ui dim, ui off\n");
  }
}

// After the real model has been taken, on the frame task
static void dbg_apply() {
  if (dbg.state >= 0 && dbg.state < ST_COUNT) M.state = (app_state_t)(int)dbg.state;
  if (dbg.setup >= 0) M.setup = dbg.setup & 1, M.setup_exit = dbg.setup > 1 ? true : M.setup_exit;  // 3 — with Back
  if (dbg.pending >= 0) M.pending = dbg.pending;
  if (dbg.wifi >= 0) M.wifi = dbg.wifi;
  if (dbg.ble >= 0) M.ble = dbg.ble;
  if (dbg.usb >= 0) M.usb = dbg.usb;
  if (dbg.host >= 0) I.host = dbg.host;
  if (dbg.level >= 0) model_level = dbg.level;
  if (dbg.clip >= 0) M.clip_ms = dbg.clip;
  if (dbg.has_error) strlcpy(M.error, dbg.error, sizeof(M.error));
}
