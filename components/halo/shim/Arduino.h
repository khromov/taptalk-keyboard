// Arduino.h -- NOT the Arduino core. The few pieces of the arduino-esp32 3.x API that the Halo library
// (third_party/HaloWatch/libraries/Halo/src) uses, re-implemented over plain ESP-IDF so Halo builds without that core.
// Semantics follow arduino-esp32 3.3.11 (cores/esp32/esp32-hal-misc.c, esp32-hal-cpu.c, Arduino.h).
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include <math.h>
#include <time.h>

// What the real Arduino.h drags in, and Halo's sources use without including themselves
#include "sdkconfig.h"
#include "esp_attr.h"        // IRAM_ATTR, DRAM_ATTR, RTC_NOINIT_ATTR
#include "esp_err.h"
#include "esp_system.h"      // esp_reset_reason
#include "esp_timer.h"
#include "esp_heap_caps.h"   // heap_caps_*, MALLOC_CAP_*
#include "esp_cpu.h"         // esp_cpu_get_cycle_count
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "soc/soc.h"         // REG_WRITE / REG_READ
#include "soc/gpio_reg.h"    // GPIO_OUT_W1TS_REG ...
#include "driver/gpio.h"

#ifdef __cplusplus
extern "C" {
#endif

// arduino-esp32: esp32-hal-cpu.c / esp32-hal-misc.c (implemented in arduino_shim.cpp)
bool setCpuFrequencyMhz(uint32_t cpu_freq_mhz);
uint32_t getCpuFrequencyMhz(void);
float temperatureRead(void);

// esp32-hal-misc.c: the same bodies; always inlined so they stay safe in IRAM code
static inline __attribute__((always_inline)) unsigned long millis(void) {
  return (unsigned long)(esp_timer_get_time() / 1000ULL);
}
static inline __attribute__((always_inline)) unsigned long micros(void) {
  return (unsigned long)esp_timer_get_time();
}
static inline void delay(uint32_t ms) {
  vTaskDelay(ms / portTICK_PERIOD_MS);
}

// esp32-hal-gpio.h values; pinMode over gpio_config (no peripheral manager). Halo uses pinMode(0, INPUT_PULLUP)
#define INPUT        0x01
#define OUTPUT       0x03
#define INPUT_PULLUP 0x05
void pinMode(uint8_t pin, uint8_t mode);

#ifdef __cplusplus
}
#endif

#define constrain(amt, low, high) ((amt) < (low) ? (low) : ((amt) > (high) ? (high) : (amt)))
typedef bool boolean;
typedef uint8_t byte;

#ifdef __cplusplus
#include <algorithm>
#include <cmath>
using std::abs;
using std::max;
using std::min;
using std::round;

// Serial: the subset Halo calls. Output and input go through stdio (the ESP-IDF console: USB-Serial-JTAG, or
// TinyUSB CDC after tinyusb_console_init). Override halo_serial_out / halo_serial_in (weak) to route it elsewhere.
class ShimSerial {
 public:
  void begin(unsigned long baud = 115200);
  size_t write(const uint8_t *buf, size_t n);
  size_t write(uint8_t c) { return write(&c, 1); }
  size_t print(const char *s) { return write((const uint8_t *)s, strlen(s)); }
  size_t println(const char *s) { return print(s) + println(); }
  size_t println() { return print("\r\n"); }
  size_t printf(const char *fmt, ...) __attribute__((format(printf, 2, 3)));
  int available();
  int read();
  void flush();
  void setTxBufferSize(size_t) {}   // only under ARDUINO_USB_CDC_ON_BOOT in Halo; harmless no-ops
  void setTxTimeoutMs(uint32_t) {}
 private:
  int peeked_ = -1;
};
extern ShimSerial Serial;
#endif
