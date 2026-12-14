/**
 *  File:           uradmonitor.h
 *  Version:        1.6
 *  Date:           Sep 06, 2026 (rev 6: simplified low-battery check back down, Button reads real initial pin state, longer press threshold)
 *  License:        Apache License 2.0
 *  Copyright:
 *    (C) 2009 - 2014 Radu Motisan, radu.motisan@gmail.com
 *    (C) 2014 - 2026 MAGNASCI SRL, www.magnasci.com
 *
 *  Description:    Class declaration for the uRADMonitor KIT2 core
 *                  firmware — device state, settings, sensors and the
 *                  networking / scheduling interface. Part of the
 *                  uRADMonitor KIT2 open source project.
 *
 *  www.uradmonitor.com
 *
 *  Licensed under the Apache License, Version 2.0 (the "License");
 *  you may not use this file except in compliance with the License.
 *  You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 *  Unless required by applicable law or agreed to in writing, software
 *  distributed under the License is distributed on an "AS IS" BASIS,
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or
 *  implied. See the License for the specific language governing
 *  permissions and limitations under the License.
 *
 *  uRADMonitor® is a registered trademark of Magnasci SRL.
 */

#pragma once

#include "config.h"
#include "button.h"
#include "gui.h"

#define BUFFER_SIZE       4096      // size of the shared work/receive buffer
#define EEPROM_BASE_ADDR  0         // start offset of the settings struct in EEPROM
#define CHART_POINTS      0         // reserved: number of on-device chart history points (unused here)

// ---------------------------------------------------------------------
// OLED menu / alert / history tunables (new in this revision).
// These are sensible open-source defaults; ideally move them into
// config.h so they live alongside the rest of the compile-time
// configuration, or make them EEPROM-configurable later. Each is
// guarded with #ifndef so a definition already present in config.h
// (defined before this header is reached) takes precedence.
// ---------------------------------------------------------------------
#ifndef SCREEN_TIMEOUT_SEC
#define SCREEN_TIMEOUT_SEC      20      // OLED auto-off after this many seconds without a button press
#endif
#ifndef BUTTON_LONGPRESS_MS
#define BUTTON_LONGPRESS_MS     2000    // hold time (ms) that counts as a "long press", both buttons
#endif
#ifndef HISTORY_POINTS
#define HISTORY_POINTS          60      // samples kept for the on-screen dose history graph
#endif

// Radiation dose-rate alert thresholds, in uSv/h, evaluated against
// getDoseRate() = data.geigerCpm * aux_detectorFactor(GEIGER_TUBE_SBM20).
// NOTE: these are placeholder values, not a calibrated safety standard —
// tune them to the tube in use and to how conservative the alerting
// should be for this product line.
#ifndef RAD_ALERT_LOW_USVH
#define RAD_ALERT_LOW_USVH      0.5f    // low alert: sparse beep
#endif
#ifndef RAD_ALERT_MED_USVH
#define RAD_ALERT_MED_USVH      2.0f    // medium alert: frequent beep
#endif
#ifndef RAD_ALERT_HIGH_USVH
#define RAD_ALERT_HIGH_USVH     10.0f   // high/dangerous alert: fastest beep (quasi-continuous)
#endif

// Alert beep repetition periods. The speaker driver here is a simple
// digitalWrite click (see soundClick()/serviceBuzzer() in the .cpp), not
// a sustained tone, so "continuous" at the high level is approximated by
// beeping as fast as the click routine allows rather than a true
// held tone.
#ifndef BEEP_INTERVAL_LOW_MS
#define BEEP_INTERVAL_LOW_MS    4000    // "beep beep rar"
#endif
#ifndef BEEP_INTERVAL_MED_MS
#define BEEP_INTERVAL_MED_MS    800     // "beep beep des"
#endif
#ifndef BEEP_INTERVAL_HIGH_MS
#define BEEP_INTERVAL_HIGH_MS   150     // fastest repeat rate available with a simple click
#endif

// Battery percentage reference points.
// NOTE: assumes a single-cell Li-ion/LiPo pack (3.3V empty .. 4.2V full)
// — adjust to the actual pack chemistry/cutoff used on this board.
#ifndef BATTERY_MIN_V
#define BATTERY_MIN_V           3.3f
#endif
#ifndef BATTERY_MAX_V
#define BATTERY_MAX_V           4.2f
#endif

// Signature of the user-supplied callback that transmits a data packet.
typedef void (*DataSendCallback)();

class uradmonitor {
  char              *m_buf,                                 // shared work/receive buffer (owned by caller)
                    ipLAN[15], ipDNS[15];                   // printable IPv4 strings for LAN IP and DNS
  SoftwareSerial    *p_sserial;                             // software UART to the Geiger module
  DataSendCallback  m_pSendFunc;                            // callback invoked when it's time to send data

  BME280            bme280;                                 // temperature/pressure/humidity sensor (I2C)
  GEIGERMODULE      geiger;
  Adafruit_SSD1306  *display;

  Calibration       calib;                                  // per-parameter calibration engine

  uint16_t          m_len         = 0,                      // length of m_buf
                    mvgAvgCnt     = 0,                      // samples folded into the current moving average
                    warmup        = 0;                      // seconds remaining before sampling starts
  uint32_t          deviceId,                               // 32-bit unique device identifier
                    oldsec        = 0;                      // last processed second tick (edge detection)

  float             lastSensorVal = 0;                      // last radiation reading (used for warmup blink logic)
  uint8_t           levelAlert    = 0;                      // legacy alert level field (superseded by radAlertLevel below)

  // Front-panel buttons. Both support short/long press (see button.h);
  // button2 additionally swallows its first-ever release, because it's
  // double-purposed as the physical power-on latch button (init() drives
  // D4 high to take over the soft-latch the user's press-and-hold first
  // engaged in hardware) — that first release is always the tail end of
  // the power-on gesture, not a real navigation/shutdown request, and a
  // user naturally holds a power button well past BUTTON_LONGPRESS_MS
  // while the device boots.
  Button            btn1, btn2;

  GUI               gui;                                   // owns OLED page/menu state and all drawing (see gui.h)

  // Settings toggled from PAGE_SETTINGS (GUI::SettingsItem). Public
  // (below) so GUI can read/flip them directly. Deliberately runtime-only
  // (not persisted to EEPROM/t_settings): adding fields to t_settings
  // safely needs a struct-version migration (existing devices already
  // have an EEPROM image at the current layout/size, and appending
  // fields changes what "the rest of the struct" reads as on first boot
  // after an upgrade) which is worth doing carefully rather than folding
  // in here. settings.flag_mute is the one exception — it already exists
  // in t_settings and is persisted as before.

  uint32_t          nextBeepDueMs     = 0;                  // millis() when the next alert beep is due
  uint8_t           radAlertLevel     = 0;                  // 0 normal, 1 low, 2 medium, 3 high

  void        soundClick();                                 // short UI feedback beep (mute-aware)
  void        serviceBuzzer();                               // non-blocking alert-beep scheduler, call every loop()
  void        shutdown(const char *reason);                  // shared soft-latch power-off sequence (long-press and low-battery paths)

public:
  //SENSOR_CLASS      sensor;                                 // active sensor driver (selected at compile time)
  DATA_CLASS        data;                                   // measurement payload / packing (selected at compile time)


  t_settings        settings;                               // persisted configuration (mirrors EEPROM)
  uint16_t          code          = 0;                      // last HTTP status code received
  uint32_t          pcktsOk       = 0,                      // count of successful (200) transmissions
                    pcktsTotal    = 0,                      // count of transmission attempts
                    sec           = 0;                      // uptime in seconds

  // See the field comment above: deliberately not part of t_settings.
  // Public so GUI (a separate class) can read and flip them directly.
  bool              oledTimeoutEnabled     = true;          // if false, the OLED never auto-powers-off
  bool              alarmEnabled           = true;          // if false, radAlertLevel stays 0 (no buzzer/visual alert)
  bool              lowBattShutdownEnabled = true;          // if true, auto soft-latch power off below BATTERY_MIN_V

  // --- lifecycle ---
  void        init(char *buf, uint16_t len, DataSendCallback pSendFunc);  // one-time hardware/LED/serial bring-up
  void        setDeviceID(uint32_t devid);                 // set the unique device id
  uint32_t    getDeviceID();                               // get the unique device id

  // --- networking ---
  bool        initNetwork();                               // start AP+STA WiFi, apply static IP if configured
  bool        isConnected();                               // true when station has a valid IP and link
  char*       getLocalIP();                                // current station IP as a string
  char*       getDNSIP();                                  // current DNS server IP as a string

  // 0: turn off blue led, enable sensor  1: turn on blue led, disable sensor
  void        reboot();                                    // flush serial and software-reset the ESP

  void        printIPAddressOfHost(const char* host);      // DNS self-check; resets device on failure

  // --- settings persistence ---
  void        loadSettings();                              // read EEPROM, apply defaults on first boot, load calibration
  void        saveSettings();                              // write settings struct to EEPROM
  void        defaultSettings();                           // factory reset: wipe EEPROM and reload defaults
  float       readBattery();
  bool        initSensors();                               // sensor init hook (currently a no-op stub)

  // --- radiation / battery derived readings (new in this revision) ---
  float       getDoseRate();                               // uSv/h = geigerCpm * aux_detectorFactor(GEIGER_TUBE_SBM20)
  uint8_t     getRadAlertLevel();                           // recomputes + returns 0 (normal) .. 3 (high) from thresholds above
  uint8_t     getRadAlertLevelCached() const { return radAlertLevel; } // last value from getRadAlertLevel(), no recompute (used by GUI)
  uint8_t     getBatteryPercent();                          // battery charge estimate, 0..100%, from readBattery()

  // --- runtime ---
  void        addAvg(double *current_avg, uint16_t current_count, double new_value);  // running-mean update
  void        callback_answer(uint16_t webstatuscode, char *serverAnswer);            // parse/apply server or serial commands
  void        callback_second(uint32_t sec);               // per-second scheduler: sample, average, send
  void        callback_button1();                          // short press: menu "next page" (wakes screen if it was off)
  void        callback_button1_longpress();                 // long press: enter/leave the settings menu
  void        callback_button2();                          // short press: menu "previous page" (wakes screen if it was off)
  void        callback_button2_longpress();                // long press: soft-latch power OFF (see loop() for timing)
  void        loop();                                      // main loop: tick + serial/sensor input servicing
  uint16_t    getWarmup() { return warmup; }               // seconds of warmup remaining

};