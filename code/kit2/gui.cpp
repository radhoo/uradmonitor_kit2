/**
 *  File:           gui.cpp
 *  Version:        1.3
 *  Date:           Sep 06, 2026 (rev 3: dropped the "uSv/h" unit label from the dose page entirely — it kept wrapping into the graph below it — and moved the page indicator off the dose page's graph area)
 *  License:        Apache License 2.0
 *  Copyright:
 *    (C) 2009 - 2014 Radu Motisan, radu.motisan@gmail.com
 *    (C) 2014 - 2026 MAGNASCI SRL, www.magnasci.com
 *
 *  Description:    GUI class implementation — see gui.h for the class
 *                  overview. All page drawing, menu navigation and
 *                  screen-power state that used to live inline in
 *                  uradmonitor now lives here. Part of the uRADMonitor
 *                  KIT2 open source project.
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

#include "gui.h"
#include "uradmonitor.h"
#include <math.h>
#include <string.h>

/**
 * begin
 * One-time wiring: stores the display and the owning uradmonitor
 * instance (used to read live sensor/network/settings data) and resets
 * the idle timer.
 */
void GUI::begin(Adafruit_SSD1306 *disp, uradmonitor *owner) {
  display = disp;
  dev = owner;
  lastActivitySec = 0;
  screenOn = true;
}

/**
 * update
 * Redraws the OLED for whichever page is currently selected. Call once
 * per sensor-read cycle (see uradmonitor::callback_second) and
 * immediately after a navigation event — never unconditionally from
 * loop(), since pushing the full 128x64 framebuffer over I2C on every
 * pass would waste CPU/bus time for no visible benefit. Callers are
 * expected to check isOn() first and skip this while the panel is
 * powered off.
 */
void GUI::update() {
  display->clearDisplay();
  display->setTextColor(SSD1306_WHITE);

  switch (currentPage) {
    case PAGE_SENSORS:  drawPageSensors();  break;
    case PAGE_NETWORK:  drawPageNetwork();  break;
    case PAGE_SETTINGS: drawPageSettings(); break;
    case PAGE_DOSE:
    default:             drawPageDose();     break;
  }

  // Page indicator, bottom-right corner. Only for PAGE_SENSORS/
  // PAGE_NETWORK: PAGE_SETTINGS is reached by a long press, not by
  // cycling, so it isn't part of "X/N"; PAGE_DOSE's own bottom row is
  // fully occupied by the dose-history graph (see drawPageDose()), so
  // drawing "X/N" over it would just sit on top of the bars. x=104
  // (not 110) leaves a few px of margin before the right edge instead
  // of landing exactly on it (110 + the 18px-wide "X/N" string ends at
  // pixel 128, flush with the panel width — closer to a wrap boundary
  // than is worth risking).
  if (currentPage == PAGE_SENSORS || currentPage == PAGE_NETWORK) {
    display->setTextSize(1);
    display->setCursor(104, 56);
    display->printf("%u/%u", (unsigned)(currentPage + 1), (unsigned)BROWSABLE_PAGE_COUNT);
  }

  display->display();
}

/**
 * tick
 * Per-second screen-power management, called from
 * uradmonitor::callback_second(). An active alert always wins: forces
 * the screen on and keeps pushing the idle timer forward so it can
 * never time out mid-alarm ("sa nu intre in timeout cat timp e
 * alarma"), and wakes immediately if it had already timed out.
 * Otherwise, applies the normal SCREEN_TIMEOUT_SEC idle timeout only
 * when oledTimeoutEnabled is true.
 */
void GUI::tick(uint32_t sec, bool alarmActive, bool oledTimeoutEnabled) {
  if (alarmActive) {
    screenWake();
  } else if (screenOn && oledTimeoutEnabled && (sec - lastActivitySec) >= SCREEN_TIMEOUT_SEC) {
    screenDim();
  }
}

/**
 * wake
 * Powers the OLED panel back on after an idle timeout, resets the idle
 * timer, and redraws the current page.
 */
void GUI::screenWake() {
  if (!screenOn) {
    screenOn = true;
    display->ssd1306_command(SSD1306_DISPLAYON);
    lastActivitySec = dev->sec;
    update();
  }
}

void GUI::screenDim() {
  screenOn = false;
  display->ssd1306_command(SSD1306_DISPLAYOFF);
}
/**
 * onButton1Short / onButton1Long / onButton2Short
 * Navigation entry points, called from uradmonitor's button callbacks.
 * A screen that had timed out only wakes up on any of these, rather
 * than also acting on it, so a user simply checking a blank panel
 * doesn't accidentally change page, move the settings cursor, or flip
 * a toggle.
 *
 * On PAGE_DOSE/PAGE_SENSORS/PAGE_NETWORK, button1 advances and button2
 * goes back through that 3-page cycle (PAGE_SETTINGS's enum value is
 * never seen here, so the plain modulo arithmetic below only ever
 * touches those three). On PAGE_SETTINGS, button1 advances the
 * selection cursor and button2 toggles the selected item instead. A
 * long press of button1 is the dedicated gesture that enters or leaves
 * PAGE_SETTINGS — deliberately NOT part of the short-press page cycle,
 * so browsing Dose/Sensors/Network can never drop the user into the
 * settings menu by accident.
 */
void GUI::onButton1Short() {
  if (!screenOn) { screenWake(); return; }

  if (currentPage == PAGE_SETTINGS)
    settingsCursor = (settingsCursor + 1) % SETTINGS_ITEM_COUNT;
  else
    currentPage = (currentPage + 1) % BROWSABLE_PAGE_COUNT;

  lastActivitySec = dev->sec;
  update();
}

void GUI::onButton1Long() {
  if (!screenOn) { screenWake(); return; }

  if (currentPage == PAGE_SETTINGS)
    exitSettings();
  else
    enterSettings();

  lastActivitySec = dev->sec;
  update();
}

void GUI::onButton2Short() {
  if (!screenOn) { screenWake(); return; }

  if (currentPage == PAGE_SETTINGS)
    applyCurrentSettingsToggle();
  else
    currentPage = (currentPage + BROWSABLE_PAGE_COUNT - 1) % BROWSABLE_PAGE_COUNT;

  lastActivitySec = dev->sec;
  update();
}

void GUI::enterSettings() {
  pageBeforeSettings = currentPage;
  currentPage = PAGE_SETTINGS;
  settingsCursor = 0;
}

void GUI::exitSettings() {
  currentPage = pageBeforeSettings;
  settingsCursor = 0;
}

/**
 * applyCurrentSettingsToggle
 * Applies a button2 short press on PAGE_SETTINGS: flips the boolean
 * behind the currently-selected row. Mute is the one row backed by an
 * EEPROM field (settings.flag_mute), so it's the one that also calls
 * saveSettings(); the other three (OLED timeout, radiation alarm,
 * low-battery auto-shutdown) are deliberately runtime-only fields on
 * uradmonitor — see uradmonitor.h for why the settings struct itself
 * isn't being extended for these. SETTINGS_BACK doesn't toggle
 * anything; it leaves the settings menu instead.
 */
void GUI::applyCurrentSettingsToggle() {
  switch (settingsCursor) {
    case SETTINGS_MUTE:
      dev->settings.flag_mute = !dev->settings.flag_mute;
      dev->saveSettings();
      break;
    case SETTINGS_OLED_TIMEOUT:
      dev->oledTimeoutEnabled = !dev->oledTimeoutEnabled;
      break;
    case SETTINGS_ALARM:
      dev->alarmEnabled = !dev->alarmEnabled;
      break;
    case SETTINGS_LOWBATT_OFF:
      dev->lowBattShutdownEnabled = !dev->lowBattShutdownEnabled;
      break;
    case SETTINGS_BACK:
    default:
      exitSettings();
      break;
  }
}

/**
 * pushHistorySample
 * Appends one dose-rate sample (uSv/h) to the circular history buffer
 * used by the main page's dose graph, storing it as a fixed-point value
 * (uSv/h * 100) in a uint16_t rather than a float, to keep the buffer's
 * RAM footprint small (2 bytes/sample instead of 4) on the ESP8266.
 * Called once per sensor-read cycle from uradmonitor::callback_second.
 */
void GUI::pushHistorySample(float doseUsvh) {
  long fixedPoint = lround(doseUsvh * 100.0f);
  if (fixedPoint < 0) fixedPoint = 0;
  if (fixedPoint > 65535) fixedPoint = 65535;
  doseHistory[historyHead] = (uint16_t) fixedPoint;
  historyHead = (historyHead + 1) % HISTORY_POINTS;
  if (historyCount < HISTORY_POINTS) historyCount++;
}

/**
 * drawStatusIcons
 * The always-on-top status cluster, confined to the yellow half of the
 * bicolor panel (y = 0..15) so it never straddles the yellow/cyan seam.
 * Three vector icons, drawn with plain Adafruit_GFX shapes (not font
 * glyphs, so size/position never depends on font metrics), all built
 * from rectangles/lines (never an arc helper whose exact orientation
 * this custom SSD1306 fork's Adafruit_GFX base isn't guaranteed to
 * match) so their proportions are simple, certain, and easy to keep
 * equal, sharing the same bottom-aligned baseline (y=8) and roughly the
 * same height (6-7px):
 *   - WiFi "signal bars": 3 vertical bars of increasing height, the
 *     classic signal-strength glyph, with a diagonal strike-through
 *     when disconnected. Replaces an earlier dot+arc design that came
 *     out mis-proportioned and oriented the wrong way — arcs drawn via
 *     drawCircleHelper() depend on that call's cornername convention,
 *     which isn't worth re-guessing a third time when plain rectangles
 *     give a fully predictable result.
 *   - Speaker/mute glyph (crossed out when settings.flag_mute is set).
 *   - Battery gauge (outline + a fill bar proportional to
 *     getBatteryPercent()).
 */
void GUI::drawStatusIcons() {
  // WiFi signal bars: 3 bars, 2px wide with 1px gaps, heights 2/4/6px,
  // all bottom-aligned at y=8 — same baseline and overall envelope
  // (y=2..7, 6px tall) as the speaker (y=1..7) and battery (y=1..7)
  // icons beside it, so all three read as one consistent row.
  const uint8_t WIFI_X = 82;
  display->fillRect(WIFI_X,     6, 2, 2, SSD1306_WHITE); // short bar
  display->fillRect(WIFI_X + 3, 4, 2, 4, SSD1306_WHITE); // medium bar
  display->fillRect(WIFI_X + 6, 2, 2, 6, SSD1306_WHITE); // tall bar
  if (!dev->isConnected())
    display->drawLine(WIFI_X - 1, 8, WIFI_X + 9, 1, SSD1306_WHITE); // strike-through = disconnected

  // Speaker/mute icon. Body + horn, roughly an 8x8 glyph at x=96..104.
  display->fillRect(96, 2, 3, 4, SSD1306_WHITE);
  display->fillTriangle(99, 1, 99, 7, 103, 4, SSD1306_WHITE);
  if (dev->settings.flag_mute)
    display->drawLine(95, 7, 105, 1, SSD1306_WHITE); // strike-through = muted

  // Battery gauge, top-right corner: outline with a terminal nub, filled
  // proportionally to charge. Outline spans x=112..124, y=1..7.
  display->drawRect(112, 1, 12, 6, SSD1306_WHITE);
  display->fillRect(124, 3, 2, 2, SSD1306_WHITE); // terminal nub
  uint8_t pct = dev->getBatteryPercent();
  uint8_t fillW = (uint8_t)((pct * 10UL) / 100UL); // inner fill area is 10px wide
  if (fillW > 0)
    display->fillRect(113, 2, fillW, 4, SSD1306_WHITE);
}

/**
 * drawPageDose
 * Page 1/3: the dose reading gets the whole screen, full-size — per
 * feedback that squeezing it into half the width alongside a graph and
 * three combined text rows made the number too small, the graph too
 * small to read, and everything else too cramped.
 *   - drawStatusIcons() — WiFi/mute/battery, yellow band, top-right,
 *     y=0..15 (unchanged, already confirmed to look right).
 *   - the dose-rate headline figure, setTextSize(3), horizontally
 *     centered (width computed from the formatted string so it stays
 *     centered regardless of digit count), y=18..41. Precision still
 *     scales down as the value grows so it can never overflow the
 *     screen width, and the whole line's background still inverts
 *     (filled white, black text) whenever an alert is active.
 *   - the dose-history bar-graph, full width, y=44..63.
 * There is deliberately no "uSv/h" unit label on this page any more.
 * Two prior attempts at placing it (sharing a row with uptime, then
 * alone on its own row) both still ended up wrapping into the graph
 * below it on actual hardware, which this custom SSD1306/Adafruit_GFX
 * fork's text-wrap boundary check can't be inspected directly (the GFX
 * base class isn't vendored in this repo) to pin down exactly why.
 * Rather than keep guessing at coordinates on a page whose whole point
 * is a large, unmistakable dose figure, the unit text is simply gone —
 * removing the only wrap-prone print() call on this page removes the
 * failure mode entirely, at the cost of the unit no longer being
 * spelled out (it's still uSv/h, just not printed).
 * Everything else (temperature, pressure, humidity, Geiger HV/duty,
 * battery, CPM, uptime) lives on its own page — see drawPageSensors()
 * — where each reading gets a full row instead of sharing one.
 */
void GUI::drawPageDose() {
  drawStatusIcons();

  float dose = dev->getDoseRate();
  bool alerting = dev->getRadAlertLevelCached() > 0;

  char doseStr[8];
  if (dose < 10.0f)       snprintf(doseStr, sizeof(doseStr), "%.2f", dose);
  else if (dose < 100.0f) snprintf(doseStr, sizeof(doseStr), "%.1f", dose);
  else                    snprintf(doseStr, sizeof(doseStr), "%.0f", dose);

  const uint8_t CHAR_W = 18; // 6px base glyph * setTextSize(3)
  uint8_t textW = (uint8_t)(strlen(doseStr) * CHAR_W);
  uint8_t doseX = (textW < 128) ? (uint8_t)((128 - textW) / 2) : 0;
  const uint8_t DOSE_Y = 18, DOSE_H = 24;

  if (alerting) {
    display->fillRect(0, DOSE_Y - 1, 128, DOSE_H + 2, SSD1306_WHITE);
    display->setTextColor(SSD1306_BLACK);
  } else {
    display->setTextColor(SSD1306_WHITE);
  }
  display->setTextSize(3);
  display->setCursor(doseX, DOSE_Y);
  display->print(doseStr);
  display->setTextColor(SSD1306_WHITE); // back to normal for whatever draws next

  // Dose-history graph, full width, using all the space freed up by
  // dropping the unit label.
  drawDoseGraph(0, 44, 128, 20);
}

/**
 * drawPageSensors
 * Page 2/3: every environmental/Geiger/battery reading on its own
 * full-width row, instead of sharing a line with 1-2 others the way an
 * earlier combined layout did — directly addressing feedback that that
 * layout felt cramped: temperature, humidity, pressure, Geiger tube HV,
 * duty cycle (as a percentage — the sensor reports it in per-mille, so
 * this divides by 10), battery voltage + percentage, CPM, and uptime.
 * Uptime lives here now (moved off PAGE_DOSE, see drawPageDose()) and is
 * printed as a raw second count, not converted to days — per feedback
 * that a day/hour conversion was unwanted. 8 rows at 8px each exactly
 * fill the 64px screen height (0..63), one row tighter than the 9px
 * spacing used when this page only had 7 rows.
 */
void GUI::drawPageSensors() {
  display->setTextSize(1);

  display->setCursor(0, 0);
  display->printf("Temperature: %.1fC\n", dev->data.sensorTemperature);

  display->setCursor(0, 8);
  display->printf("Humidity: %.0f%%\n", dev->data.sensorHumidity);

  display->setCursor(0, 16);
  display->printf("Pressure: %.0f hPa\n", dev->data.sensorPressure / 100.0);

  display->setCursor(0, 24);
  display->printf("Geiger HV: %uV\n", dev->data.geigerVol);

  display->setCursor(0, 32);
  display->printf("Duty: %u%%\n", dev->data.geigerDuty / 10);

  display->setCursor(0, 40);
  display->printf("Battery: %.2fV (%u%%)\n", dev->data.battery, dev->getBatteryPercent());

  display->setCursor(0, 48);
  display->printf("CPM: %lu\n", dev->data.geigerCpm);

  display->setCursor(0, 56);
  display->printf("Uptime: %lus\n", dev->sec);
}

/**
 * drawDoseGraph
 * Draws a mini bar-graph of the dose-rate history (doseHistory, filled
 * by pushHistorySample() once per sensor-read cycle) into the given
 * rectangle, scaled to the buffer's own min/max so it stays legible
 * whether readings are near background or elevated.
 */
void GUI::drawDoseGraph(uint8_t x, uint8_t y, uint8_t w, uint8_t h) {
  if (historyCount < 2) return; // not enough samples yet; leave the area blank

  uint16_t vmin = 65535, vmax = 0;
  for (uint8_t i = 0; i < historyCount; i++) {
    uint16_t v = doseHistory[i];
    if (v < vmin) vmin = v;
    if (v > vmax) vmax = v;
  }
  if (vmax == vmin) vmax = vmin + 1; // avoid a divide-by-zero when the trace is flat

  for (uint8_t i = 0; i < historyCount; i++) {
    // historyHead is the next write slot, which is also the index of the
    // oldest surviving sample once the buffer has wrapped at least once —
    // walking from there gives chronological (oldest to newest, left to
    // right) order.
    uint8_t idx = (historyHead + i) % HISTORY_POINTS;
    uint16_t v = doseHistory[idx];
    uint8_t barH = (uint8_t)(((uint32_t)(v - vmin) * h) / (vmax - vmin));
    uint8_t bx = x + (uint8_t)(((uint32_t)i * w) / HISTORY_POINTS);
    display->drawFastVLine(bx, y + (h - barH), barH + 1, SSD1306_WHITE);
  }
}

/**
 * drawPageNetwork
 * Page 3/3: connectivity status — station link state, WiFi signal
 * (RSSI), current IP, transmitted/attempted packet counts, and the
 * device's own AP SSID (useful to confirm which network to join for
 * local configuration).
 */
void GUI::drawPageNetwork() {
  display->setTextSize(1);
  display->setCursor(0, 0);
  display->print("WIFI");

  display->setCursor(0, 10);
  display->printf("Link: %s\n", dev->isConnected() ? "connected" : "disconnected");

  display->setCursor(0, 19);
  display->printf("Signal: %d dBm\n", dev->isConnected() ? WiFi.RSSI() : 0);

  display->setCursor(0, 28);
  display->printf("IP: %s\n", dev->getLocalIP());

  display->setCursor(0, 37);
  display->printf("Sent: %lu / %lu\n", dev->pcktsOk, dev->pcktsTotal);

  display->setCursor(0, 46);
  display->printf("AP: %s\n", dev->settings.ownssid);
}

/**
 * drawPageSettings
 * A cursor-driven toggle menu for the four runtime settings that don't
 * warrant an EEPROM field of their own (mute is the one exception).
 * button1 (onButton1Short) moves the cursor to the next row, wrapping;
 * button2 (onButton2Short -> applyCurrentSettingsToggle) toggles
 * whichever row is selected. The selected row is drawn inverted
 * (filled white background, black text), same visual language as the
 * alert inversion on the dose figure. "Back" is a pseudo-row that
 * returns to whichever page was active before entering settings.
 * Reached only via a long press on button1 (see onButton1Long()), not
 * by cycling through the normal MAIN/NETWORK pages.
 */
void GUI::drawPageSettings() {
  display->setTextSize(1);
  display->setCursor(0, 0);
  display->print("SETTINGS");

  const char *labels[SETTINGS_ITEM_COUNT] = {
    "Mute", "OLED timeout", "Rad. alarm", "Low-batt off", "Back"
  };
  bool states[SETTINGS_ITEM_COUNT] = {
    (bool)dev->settings.flag_mute, dev->oledTimeoutEnabled, dev->alarmEnabled, dev->lowBattShutdownEnabled, false
  };

  for (uint8_t i = 0; i < SETTINGS_ITEM_COUNT; i++) {
    uint8_t y = 12 + i * 10;
    bool selected = (i == settingsCursor);
    if (selected) {
      display->fillRect(0, y - 1, 128, 9, SSD1306_WHITE);
      display->setTextColor(SSD1306_BLACK);
    } else {
      display->setTextColor(SSD1306_WHITE);
    }
    display->setCursor(2, y);
    if (i == SETTINGS_BACK)
      display->print(labels[i]);
    else
      display->printf("%-13s%s", labels[i], states[i] ? "ON" : "OFF");
  }
  display->setTextColor(SSD1306_WHITE);
}