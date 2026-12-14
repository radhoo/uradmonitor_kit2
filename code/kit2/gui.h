/**
 *  File:           gui.h
 *  Version:        1.3
 *  Date:           Sep 06, 2026 (rev 3: dropped the "uSv/h" unit label from the dose page entirely — it kept wrapping into the graph below it — and moved the page indicator off the dose page's graph area)
 *  License:        Apache License 2.0
 *  Copyright:
 *    (C) 2009 - 2014 Radu Motisan, radu.motisan@gmail.com
 *    (C) 2014 - 2026 MAGNASCI SRL, www.magnasci.com
 *
 *  Description:    OLED GUI class for the uRADMonitor KIT2 — owns the
 *                  128x64 bicolor SSD1306 panel's page/menu state and
 *                  all drawing, extracted out of uradmonitor so the
 *                  "how it's displayed" concerns are separate from the
 *                  "what the device is doing" concerns (sensors,
 *                  networking, power management). Reads live readings
 *                  and settings through a back-reference to its owning
 *                  uradmonitor instance rather than duplicating them.
 *                  Part of the uRADMonitor KIT2 open source project.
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

#ifndef HISTORY_POINTS
#define HISTORY_POINTS      60      // samples kept for the on-screen dose history graph
#endif
#ifndef SCREEN_TIMEOUT_SEC
#define SCREEN_TIMEOUT_SEC  20      // OLED auto-off after this many seconds without a button press
#endif

class uradmonitor; // gui.cpp includes uradmonitor.h for the full definition

class GUI {
public:
  // PAGE_DOSE, PAGE_SENSORS and PAGE_NETWORK are the 3 pages reachable
  // by short-press cycling (button1/button2 "next"/"previous"), in that
  // order (see BROWSABLE_PAGE_COUNT). PAGE_SETTINGS is a separate mode
  // entered/left with a long press on button1 (see onButton1Long()),
  // precisely so browsing the other three can never accidentally drop
  // the user into the settings menu — it deliberately isn't part of
  // this cycle, so its enum value doesn't need to stay contiguous with
  // the others.
  enum DisplayPage : uint8_t { PAGE_DOSE = 0, PAGE_SENSORS = 1, PAGE_NETWORK = 2, PAGE_SETTINGS = 3 };
  static const uint8_t BROWSABLE_PAGE_COUNT = 3; // PAGE_DOSE, PAGE_SENSORS, PAGE_NETWORK

  // Items on PAGE_SETTINGS, selected in order by button1 and toggled by
  // button2; SETTINGS_BACK is a pseudo-item that leaves the page
  // instead of toggling anything.
  enum SettingsItem : uint8_t {
    SETTINGS_MUTE = 0, SETTINGS_OLED_TIMEOUT = 1, SETTINGS_ALARM = 2,
    SETTINGS_LOWBATT_OFF = 3, SETTINGS_BACK = 4, SETTINGS_ITEM_COUNT = 5
  };

  void begin(Adafruit_SSD1306 *disp, uradmonitor *owner);

  // Full redraw of whichever page is current. Call once per
  // sensor-read cycle and after any navigation event.
  void update();

  // Per-second screen-power management. While alarmActive is true the
  // screen is forced on and the idle timer is continuously reset, so
  // it can never time out mid-alarm and wakes immediately if it had
  // already timed out; otherwise, if oledTimeoutEnabled, it powers off
  // after SCREEN_TIMEOUT_SEC seconds of no button activity.
  void tick(uint32_t sec, bool alarmActive, bool oledTimeoutEnabled);

  void screenWake(); // power the panel back on, reset the idle timer, redraw
  void screenDim();

  bool isOn() const { return screenOn; }

  // Button-driven navigation. Called from uradmonitor's button
  // callbacks after they've applied their own audio feedback (beeping
  // is a hardware/UI-feedback concern that stays with uradmonitor, not
  // the GUI).
  void onButton1Short(); // next page, or advance the settings cursor
  void onButton1Long();  // enter/leave the settings menu
  void onButton2Short(); // previous page, or toggle the selected setting

  void pushHistorySample(float doseUsvh); // rolling dose-rate history for the graph

private:
  void drawPageDose();
  void drawPageSensors();
  void drawPageNetwork();
  void drawPageSettings();
  void drawStatusIcons();
  void drawDoseGraph(uint8_t x, uint8_t y, uint8_t w, uint8_t h);

  void enterSettings();
  void exitSettings();
  void applyCurrentSettingsToggle();

  Adafruit_SSD1306  *display = nullptr; // not owned; lifetime managed by uradmonitor
  uradmonitor       *dev     = nullptr; // back-reference for live data/settings, not owned

  uint8_t   currentPage        = PAGE_DOSE;
  uint8_t   pageBeforeSettings = PAGE_DOSE; // where to return to when leaving PAGE_SETTINGS
  uint8_t   settingsCursor     = 0;
  bool      screenOn           = true;
  uint32_t  lastActivitySec    = 0;

  uint16_t  doseHistory[HISTORY_POINTS] = {0}; // fixed-point, uSv/h * 100
  uint8_t   historyCount = 0;
  uint8_t   historyHead  = 0;
};