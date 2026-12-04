# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

ESP-IDF firmware (ESP32-S3, C plus C++ for the screens) that records speech while a button is held, posts it to an
OpenAI-compatible transcription endpoint, and types the transcript as a USB or Bluetooth LE HID keyboard. Target:
the Waveshare ESP32-S3-Touch-AMOLED-1.8 **V2** (CO5300 + CST820) only. `README.md` is the user manual and has the
full module map; `docs/hardware.md` has the pin map and boot order.

## Commands

There is no ESP-IDF on the host. Builds run in the pinned `espressif/idf:v6.1.1` container. That tag is also in
`.github/workflows/deploy-pages.yml`, `test/host/Makefile` and `tools/release.sh`; change all four together.

```sh
git submodule update --init                 # once: third_party/HaloWatch is needed to build
tools/idf.sh build                          # shipping build -> build/  (any idf.py subcommand except flash/monitor)
tools/flash.sh                              # flash build/ from the host (Docker on macOS cannot see USB)

# Bring-up build: no USB HID, console stays on USB-Serial-JTAG, Halo accepts serial commands
tools/idf.sh -B build-bringup -DSDKCONFIG=build-bringup/sdkconfig \
    -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.bringup" build
BUILD_DIR=build-bringup tools/flash.sh

cd test/host && make test                   # every host suite + interop.py (C compiler and python3 only, ~1 s)
cd test/host && make test_sm && ./test_sm   # one suite
cd test/host && make test-linux             # same suites on glibc in the IDF container; run before pushing host-code changes

python3 tools/portal_page.py                # after editing tools/portal/form.html (--check only compares; CI runs it)
python3 tools/preview_portal.py             # settings page from a mock device: hotspot :4174, LAN :4175
tools/ui_assets.sh                          # regenerate main/ui/src/halo_assets.* from main/ui/assets/halo.conf
tools/release.sh                            # reproduce CI's merged image into web/static/firmware/

cd web && npm ci                            # once, and after package-lock.json changes (Node 22.17+ or 24+)
cd web && npm run dev                       # the website; its installer flashes what release.sh put in static/firmware/
cd web && npm run check                     # svelte-check; CI runs it
cd web && npm run build                     # -> web/build/ (CI sets BASE_PATH=/vocakey for Pages)
build/assets-venv/bin/python tools/site_screens.py   # build/video/takes-site/<scene> -> the 3D device's screen frames
```

`make test-linux` exists because glibc under `-std=c11` hides POSIX extras that Apple's libm exposes (`M_PI` once
passed on macOS and failed CI).

CI (`deploy-pages.yml`) runs the host tests and the portal-literal check, then the firmware build, and builds the
site (`npm run check`, `npm run build`) alongside. It refuses to build if `main/secrets.h` exists, merges the image,
puts it next to the site's `manifest.json` and checks it, and on `main` only deploys `web/build` plus the image to
GitHub Pages.

## Architecture

### Pure core vs. hardware

- `components/core/` is pure C with **no `esp_*` headers** and an empty `REQUIRES`. That is what lets
  `test/host/` compile the same sources natively. Keep it that way: logic that can be pure goes here and gets a host
  test.
- `main/` is the hardware side: drivers, tasks, the network, and the screens.
- Adding a core source file: list it in `components/core/CMakeLists.txt`, whose `SRCS` is explicit and does not
  glob. Then add it to `SRC` in `test/host/Makefile`, which globs only `keymap_*.c`. A new test suite goes in
  `TESTS` in the Makefile and in `.gitignore`.

### State machine: pure decision, impure execution

- `core/sm.c` holds `sm_step(state, event, guards) -> {next, actions bitmask}` and has no side effects. Every
  transition is tested in `test_sm.c`.
- `main/app_sm.c` owns the state, drains a FreeRTOS event queue, latches the guards from the events themselves, and
  executes the `ACT_*` bits.
- Other tasks only `app_sm_post()` events and read snapshots (`app_sm_state()`, `app_sm_has_pending()`). They never
  drive the flow directly. The file-level statics in `app_sm.c` are written only by the sm task.
- A `(state, event)` pair the machine does not handle is a deliberate no-op, because events really do arrive out of
  order. A new behavior means a new event and/or action in `sm.h`, a transition in `sm.c`, a test in `test_sm.c`,
  and the action's execution in `app_sm.c`.
- A settings save from the LAN page that arrives mid-dictation is deferred until the machine is quiet.

### Screens: Halo is single-threaded

- `third_party/HaloWatch` (submodule) provides Halo, the display driver, touch driver and UI engine.
- Only Halo's frame task may touch what is drawn. Other tasks call the setters in `main/ui.h`, which write a model
  under a spinlock; `update()` copies it once per frame. Slow work a tap asks for (NVS, Wi-Fi, Bluetooth) goes to
  the UI worker task as a job.
- `main/ui/ui.cpp` is one translation unit that `#include`s the screen headers (`ui_record.h`, `ui_settings.h`, …).
  It is compiled at `-O2` because the wave rasterizer misses the frame budget at `-Og`.
- `main/linker.lf` places the screens' statics in PSRAM. Internal RAM is the scarce resource on this board (the
  BLE controller alone takes a lot), so report internal-heap impact when adding anything resident.

### Halo is never edited in place

`components/halo/CMakeLists.txt` copies the submodule's `libraries/Halo/src` into the build directory, applies
`components/halo/patches/*.patch` in name order, and compiles that copy with an Arduino shim
(`components/halo/shim/`). To change Halo, add or refresh a patch: a plain `git diff` taken at the HaloWatch repo
root. A patch that stops applying fails the build and names itself.

### Boot order is load-bearing (`main/app_main.c`)

1. NVS.
2. `ui_init()`. Halo creates the shared I2C bus and switches every AXP2101 LDO off, including the microphone's
   rail.
3. `pmic_init()` restores that rail, then the state machine, orientation, audio, beeper, buttons and BLE start.
4. TinyUSB **last**. Installing it moves the console from USB-Serial-JTAG to the composite CDC interface, so earlier
   logs appear only on the port you flashed from. `CONFIG_VOCAKEY_HID_DELAY_MS` holds it back for debugging.

### Dictation and typing path

1. `audio_capture.c` records 16 kHz mono into one static PSRAM clip.
2. `stt_client.c` streams a multipart body (`core/wav.c`, `core/multipart.c`) straight from PSRAM without copying.
   It asks for `response_format=json` (OpenAI's gpt-4o transcribe models accept nothing else), and
   `core/sttresp.c` takes the `text` member out of the answer; a plain-text answer is taken as is.
3. `hid_kbd_type()` runs `core/textnorm.c`, then `core/keymap*.c` (codepoint to HID step sequence; dead keys take
   two steps), then `core/typeplan.c` (press/release framing).
4. It types over USB or BLE (`hid_kbd_link()`).
5. `core/undo.c` tracks the dictations since the last Send. Anything that could desync the host's text from the
   stack clears it.

### Keyboard layouts are generated, never written from memory

- Windows/Linux tables come from `tools/gen_keymap.py` (Microsoft `.klc` files, which are not committed).
- macOS tables come from `tools/gen_keymap_mac.py` (`UCKeyTranslate` on an installed layout).
- `keymap_us`, `keymap_abnt2` and `keymap_pt` are maintained by hand.
- Adding a layout takes:
  - the generator run
  - the file in `components/core/CMakeLists.txt`
  - an entry in `keymap_layouts[]` (`components/core/keymap.c`)
  - an `<option>` in `tools/portal/form.html` (then run `portal_page.py`)
  - an entry in `LAYOUTS` in `main/ui/ui.cpp`

### Settings page

`tools/portal/form.html` is the source. `main/provisioning.c` carries it as a generated C string literal: edit the
HTML, never the literal, then run `tools/portal_page.py`. The same page is served on the setup SoftAP (captive
portal, `core/dnsreply.c`) and on the LAN behind a PIN. Form parsing (`core/formdec.c`), DNS, and SSID escaping
for the `/scan` JSON (`core/jsonesc.c`) all handle untrusted input; the host tests cover them, and fuzz the DNS
replies.

### Configuration

- `sdkconfig` is generated and gitignored. Persistent options go in `sdkconfig.defaults`, or in `sdkconfig.bringup`
  for the bring-up build.
- An existing `sdkconfig` or build directory keeps its old values when `sdkconfig.defaults` changes. Delete them to
  pick the change up.
- App options are the `CONFIG_VOCAKEY_*` entries in `main/Kconfig.projbuild`.
- The version is `VOCAKEY_RELEASE` plus the git hash (`CMakeLists.txt`). `tools/idf.sh` passes it in because the
  container cannot read git from a worktree.
- `main/secrets.h` (copy of `secrets.example.h`) optionally seeds NVS for bench builds. It is gitignored, and no
  image built with it may be shared.

### Website

SvelteKit 3 in `web/`: config in `web/vite.config.ts` (no `svelte.config.js`), Svelte 5 runes, adapter-static, one
prerendered page. Imports use the `#lib` alias with the file extension (`'#lib/story.ts'`). The chapters in
`web/src/lib/story.ts` drive the copy, the three.js stage and the screen player. The device's screen plays frames cut
by `tools/site_screens.py` from captures of `tools/video/scenes/site-*.scene`, `dictation` and `undo`.
`web/static/manifest.json` points at `firmware/<image>`, which CI (or `tools/release.sh`) supplies; it is never
committed.

## Working with the physical board

- The attached board may be someone's configured device: on their Wi-Fi, paired to their computer. A real press of
  the talk button, Send or Undo types into that computer.
- Send synthetic touches (`tools/halo.py tap/press/swipe/...`) **only** in demo mode: run `tools/halo.py demo on`
  and confirm `demo=1`. Never send `pwr`, and never run `esptool erase-*`. The full rules are in
  `tools/video/README.md`, under "Safety first".
- Keep network details (SSID, IP, PIN) out of screenshots and the repo. Demo mode's made-up data exists for that.
- The shipping (HID) build accepts no console input and cannot be reset into the bootloader from the host. To flash
  it, the person switches it off (holds PWR until the screen goes dark; a tap would be Undo), then holds BOOT, taps PWR
  and releases BOOT; ask them. A running bring-up build flashes without buttons.
- `main/ui/ui_debug.h` lists the `ui` console overrides for showing screens in states the hardware is not in
  (bring-up builds only).
