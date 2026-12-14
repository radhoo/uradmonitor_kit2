/**
 *  File:           uradmonitor.cpp
 *  Version:        1.6
 *  Date:           Sep 06, 2026 (rev 6: simplified low-battery check back down, Button reads real initial pin state, longer press threshold)
 *  License:        Apache License 2.0
 *  Copyright:
 *    (C) 2009 - 2014 Radu Motisan, radu.motisan@gmail.com
 *    (C) 2014 - 2026 MAGNASCI SRL, www.magnasci.com
 *
 *  Description:    Core firmware class for the uRADMonitor KIT2 —
 *                  handles device init, WiFi networking, EEPROM
 *                  settings, sensor sampling with moving-average
 *                  filtering, the server command/answer protocol,
 *                  radiation alerting with buzzer feedback, and the
 *                  per-second scheduling loop. OLED rendering/menu
 *                  state lives in GUI (gui.h/.cpp) and button edge/
 *                  hold-time detection lives in Button (button.h);
 *                  this file owns and delegates to instances of both.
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

#include "uradmonitor.h"

// NOTE: aux_detectorFactor() and the GEIGER_TUBE_SBM20 identifier are
// assumed to live in a "detectors.h" module (per the project's own
// CPM-to-dose calibration file, detectors.cpp) — this include wasn't
// part of the files reviewed in this session, so verify the actual
// header name/path and adjust if it differs.
#include "src/config/detectors.h"

/**
 * init
 * One-time hardware bring-up. Stores the shared work buffer and the
 * data-send callback, opens the SoftwareSerial link to the Geiger
 * module (D7 RX / D8 TX at SENSOR_BAUDRATE), and configures the status
 * LED and speaker GPIOs. Runs a short RGB cross-fade animation twice as
 * a visual power-on indicator, then silences the speaker. The pin
 * comments track the HW4 vs HW5 board revisions (single LEDs vs RGB).
 * Also brings up the OLED and shows the splash bitmap.
 *
 * NOTE: an earlier revision of this file also called display->dim(true)
 * here as a low-effort step toward longer OLED life. That call sets the
 * SSD1306 contrast register to 0 and is never undone anywhere (not even
 * in GUI::wake()), so once it ran, the panel stayed pinned at minimum
 * contrast for the rest of runtime — regardless of SSD1306_DISPLAYON/
 * OFF toggling or what was drawn to the buffer. On the two-tone yellow/
 * cyan OLED in use here that made the screen read as fully black right
 * after the splash, with no visible change from any button press (the
 * content and on/off state were changing correctly underneath, it just
 * couldn't be seen). Removed. If dimming is wanted later for a future
 * all-white panel, it needs a real on/off pair (e.g. dim() when the
 * screen times out — as an alternative to, or combined with,
 * SSD1306_DISPLAYOFF — and an explicit dim(false) in GUI::wake()) and
 * should be visually verified on the actual hardware before shipping.
 */
void uradmonitor::init(char *buf, uint16_t len, DataSendCallback pSendFunc) {

  btn1.begin(D3, BUTTON_LONGPRESS_MS);              // button 1: short = next page, long = enter/leave settings
  btn2.begin(D0, BUTTON_LONGPRESS_MS, true);        // button 2: short = prev page, long = power off; ignores its boot-time release (see button.h)

  pinMode(D4, OUTPUT); // EN RL3.3
  digitalWrite(D4, 1);

  pinMode(D5, OUTPUT); // SPEAKER
  digitalWrite(D5, 0);

  delay(250);

  m_buf = buf;
  m_len = len;
  m_pSendFunc = pSendFunc;

  p_sserial = new SoftwareSerial(D7, D8); //MCU-RX, MCU-TX  //D7=GPIO13 MCU-RX, D8=GPIO15 MCU-TX
  p_sserial->begin(SENSOR_BAUDRATE);


  display = new Adafruit_SSD1306(
      SCREEN_WIDTH,
      SCREEN_HEIGHT,
      &Wire,
      OLED_RESET
  );

  if (!display->begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) {
      Serial.println("SSD1306 allocation failed");
      return;
  }

  display->clearDisplay();
  display->drawBitmap(
    0, 0,                 // x, y
    splash1_data,
    128, 64,              // width, height
    SSD1306_WHITE
  );
  display->display();

  gui.begin(display, this);

  Serial.flush();


}

/**
 * setDeviceID / getDeviceID
 * Store and retrieve the 32-bit unique device identifier used to tag
 * outgoing data and to derive the default AP SSID.
 */
void uradmonitor::setDeviceID(uint32_t devid) {
  deviceId = devid;
}

uint32_t uradmonitor::getDeviceID() {
  return deviceId;
}


/**
 * initNetwork
 * Brings up WiFi in combined AP+STA mode: starts the device's own
 * access point (for local configuration) using the stored ownssid/
 * ownkey, then, if a station SSID is configured, joins that network —
 * applying a static IP/gateway/netmask when DHCP is disabled, otherwise
 * relying on DHCP. Always returns 1.
 */
bool uradmonitor::initNetwork() {
  // configure WIFI
  WiFi.hostname(settings.ownssid); //test it?!

  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(settings.ownssid, settings.ownkey,1,0);

  if (strlen(settings.ssid) > 0)
      if (settings.lan_dhcp == 0) {
        // IP fix
        IPAddress ip(settings.lan_ip[0], settings.lan_ip[1], settings.lan_ip[2], settings.lan_ip[3]);
        IPAddress gw(settings.lan_gw[0], settings.lan_gw[1], settings.lan_gw[2], settings.lan_gw[3]);
        IPAddress nm(settings.lan_netmask[0], settings.lan_netmask[1], settings.lan_netmask[2], settings.lan_netmask[3]);
        WiFi.config(ip, gw, nm);
    }
    WiFi.begin(settings.ssid, settings.key);

    return 1;
}


/**
 * isConnected
 * Returns true when the station interface holds a valid local IP and
 * WiFi.status() reports an active link.
 */
bool uradmonitor::isConnected() {
  return (strlen(WiFi.localIP().toString().c_str()) && WiFi.status());
}

/**
 * getLocalIP / getDNSIP
 * Copy the current station IP / DNS server IP into an internal buffer
 * as a printable string and return a pointer to it.
 */
char* uradmonitor::getLocalIP() {
  strcpy(ipLAN, WiFi.localIP().toString().c_str());
  return ipLAN;
}
char* uradmonitor::getDNSIP() {
  strcpy(ipDNS, WiFi.dnsIP().toString().c_str());
  return ipDNS;
}




/**
 * reboot
 * Flushes the serial buffer and triggers a full software reset of the
 * ESP8266.
 */
void uradmonitor::reboot () {
  Serial.flush();
    ESP.reset();
}

/**
 * printIPAddressOfHost
 * Resolves a hostname via DNS as a connectivity self-check. If the
 * lookup fails, the device resets itself — a blunt watchdog-style
 * recovery for a wedged network stack. (The diagnostic prints are
 * commented out.)
 */
void uradmonitor::printIPAddressOfHost(const char* host) {
  IPAddress resolvedIP;
  if (!WiFi.hostByName(host, resolvedIP)) {
    //Serial.println("DNS lookup failed.  Rebooting...");
    Serial.flush();
    ESP.reset();
  }
  //Serial.print(host);
  //Serial.print(" IP: ");
  //Serial.println(resolvedIP);
}

/**
 * loadSettings
 * Reads the persisted settings struct from EEPROM. If the "SIG"
 * signature is absent (first boot or wiped EEPROM), it populates the
 * struct with compile-time defaults — send/warmup intervals, mute/
 * encrypt flags, DHCP, station credentials, a per-device AP SSID
 * derived from the low byte of deviceId, the default open-source AP
 * password, server/script endpoints, and default calibration
 * coefficients. Finally it pushes all calibration parameters into the
 * calibration engine so they take effect immediately.
 *
 * Security note (for the open-source build): the station SSID/key come
 * from DEFAULT_INTERNET_* and the AP password defaults to a fixed
 * string — these are placeholders meant to be overwritten by the user
 * via the config interface, not shipped as-is.
 */
void uradmonitor::loadSettings() {



  EEPROM.begin(1024);
  memset(&settings, 0, sizeof(settings));

  EEPROM.get(EEPROM_BASE_ADDR, settings);

  // default settings?
  if (strcmp(settings.sig, "SIG") != 0) {
    strcpy(settings.sig, "SIG");
    // Apply default values
    settings.sendInt  = DEFAULT_SEND_INTERVAL;
    settings.warmup  = DEFAULT_WARMUP;
    warmup = settings.warmup;
    settings.flag_mute = DEFAULT_MUTE;
    settings.disableap = DEFAULT_DISABLEAP;
    settings.flag_encrypt = DEFAULT_ENCRYPT;

    settings.lan_dhcp = DEFAULT_USEDHCP;

    memset(settings.ssid, 0, sizeof(settings.ssid));
    strncpy(settings.ssid, DEFAULT_INTERNET_SSID, 64);
    settings.ssid[63] = 0;

    memset(settings.key, 0, sizeof(settings.key));
    strncpy(settings.key, DEFAULT_INTERNET_KEY, 64);
    settings.key[63] = 0;

    memset(settings.ownkey, 0, sizeof(settings.ownkey));
    sprintf(settings.ownssid, "uRADMonitor-%02X",  (uint8_t)(deviceId & 0xFF));
    settings.ownssid[63] = 0;

    memset(settings.ownkey, 0, sizeof(settings.ownkey));

//#if DEV_CLASS == SMOGGIE_PM_KIT || DEV_CLASS == MODEL_A4
    strcpy(settings.ownkey, "uradmonitor"); // default password in open source variant
//#else
//    sprintf(settings.ownkey, "%08lX", deviceId);
//#endif

    settings.ownkey[63] = 0;

    strcpy(settings.userid,"1"); settings.userid[63] = 0;
    strcpy(settings.userkey,"get it in dashboard"); settings.userkey[63] = 0;

    memset(settings.server, 0, sizeof(settings.server));
    strncpy(settings.server, DEFAULT_SERVER, 64);
    settings.server[63] = 0;

    memset(settings.script, 0, sizeof(settings.script));
    strncpy(settings.script, DEFAULT_SCRIPT, 64);
    settings.script[63] = 0;

    // calibration
    for (uint8_t i = 0 ; i< CAL_VALUES; i++)  settings.cal[i] = calib.getDefault(i);
  }



  // apply calibration
  for (uint8_t i = 0 ; i< CAL_VALUES; i++) calib.setCalibrationParam(i, settings.cal[i]);
}

/**
 * saveSettings
 * Writes the current settings struct back to EEPROM and commits it to
 * flash.
 */
void uradmonitor::saveSettings() {
  EEPROM.put(EEPROM_BASE_ADDR, settings);
  EEPROM.commit();
}

/**
 * defaultSettings
 * Wipes the persisted settings (zeroes EEPROM and commits), then calls
 * loadSettings() — which, finding no valid signature, regenerates all
 * factory defaults. This is the factory-reset path.
 */
void uradmonitor::defaultSettings() {
  EEPROM.begin(1024);
  memset(&settings, 0, sizeof(settings));
  EEPROM.put(EEPROM_BASE_ADDR, settings);
  EEPROM.commit();
  loadSettings();
}


/**
 * initSensors
 * Sensor initialization hook. Currently a no-op stub (the enableSensor
 * call is commented out) that returns true; kept as an extension point
 * for sensor variants that need explicit power-up.
 */
bool uradmonitor::initSensors() {


  return true;
}


/**
 * callback_answer
 * Handles a server (or local serial) reply. Only acts on HTTP 200. It
 * scans the answer for a set of recognized command keys and applies
 * each: runtime tunables (sendint, warmup, mute, encrypt), network
 * credentials and endpoints (key1..key4, server, script), AP timeout
 * (disableap), and static LAN config (landhcp, lanip/lannm/langw,
 * parsed via ipv4_parse). Special verbs are also handled: "reset"
 * reboots; "getsettings"/"getdata"/"getcal" print current state as
 * JSON; "default" performs a factory reset. Any calibration nouns
 * present update the calibration engine. Recognized changes set a
 * 'save' flag so the settings are persisted once at the end.
 *
 * "getdata" now also reports the radiation dose rate, the Geiger
 * module's tube voltage/duty cycle, battery voltage, and the current
 * alert level, alongside the existing environmental readings — the
 * same set exposed on the OLED and via the webserver's "/j" endpoint.
 *
 * Design note: this is the single point where a 200 reply implicitly
 * confirms server contact — the watchdog-pet call is present but
 * currently commented out.
 */
void uradmonitor::callback_answer(uint16_t webstatuscode, char *serverAnswer) {

  code = webstatuscode;
  // if the server replied OK, we reset the watchdog to prevent auto-reset. This is currently the only point in code where we do this.
  if (webstatuscode == 200) {
    pcktsOk ++;
    //wd.petTheDog();
    char value[64] = {0};

    bool save = false;
    if (jsonKeyFind(serverAnswer, "\"success\"", "\"", value, 64)) {
      //eeprom.setDeviceID(hex2int(value));
      Serial.printf("OK\r\n%s\r\n", value);
    } else if (jsonKeyFind(serverAnswer, "\"sendint\"", "\"", value, 64)) {
      settings.sendInt = atoi(value);
      save = true;
      Serial.printf("OK\r\n%s\r\n", value);
    } else if (jsonKeyFind(serverAnswer, "\"setmute\"", "\"", value, 64)) {
      settings.flag_mute = atoi(value);
      save = true;
      Serial.printf("OK\r\n%s\r\n", value);
    } else if (jsonKeyFind(serverAnswer, "\"warmup\"", "\"", value, 64)) {
      settings.warmup = atoi(value);
      warmup = settings.warmup;
      save = true;
      Serial.printf("OK\r\n%s\r\n", value);
    } else if (jsonKeyFind(serverAnswer, "\"key1\"", "\"", value, 64)) {
      strcpy(settings.ssid, value);
      save = true;
      Serial.printf("OK\r\n%s\r\n", value);
    } else if (jsonKeyFind(serverAnswer, "\"key2\"", "\"", value, 64)) {
      strcpy(settings.key, value);
      save = true;
      Serial.printf("OK\r\n%s\r\n", value);
    }  else if (jsonKeyFind(serverAnswer, "\"key3\"", "\"", value, 64)) {
      strcpy(settings.userid, value);
      save = true;
      Serial.printf("OK\r\n%s\r\n", value);
    } else if (jsonKeyFind(serverAnswer, "\"key4\"", "\"", value, 64)) {
      strcpy(settings.userkey, value);
      save = true;
      Serial.printf("OK\r\n%s\r\n", value);
    } else if (jsonKeyFind(serverAnswer, "\"disableap\"", "\"", value, 64)) {
      settings.disableap = atoi(value);
      save = true;
      Serial.printf("OK\r\n%s\r\n", value);
    } else if (jsonKeyFind(serverAnswer, "\"encrypt\"", "\"", value, 64)) {
      settings.flag_encrypt = atoi(value);
      save = true;
      Serial.printf("OK\r\n%s\r\n", value);
    } else if (jsonKeyFind(serverAnswer, "\"server\"", "\"", value, 64)) {
      strcpy(settings.server, value);
      save = true;
      Serial.printf("OK\r\n%s\r\n", value);
    } else if (jsonKeyFind(serverAnswer, "\"script\"", "\"", value, 64)) {
      strcpy(settings.script, value);
      save = true;
      Serial.printf("OK\r\n%s\r\n", value);
    } else if (strstr(serverAnswer, "\"reset\"")) {
      reboot();
    } else if (jsonKeyFind(serverAnswer, "\"landhcp\"", "\"", value, 64)) {
      settings.lan_dhcp = atoi(value);
      save = true;
      Serial.printf("OK\r\n%s\r\n", value);
    } else if (jsonKeyFind(serverAnswer, "\"lanip\"", "\"", value, 64)) {
		  bool res = ipv4_parse(value, settings.lan_ip);
      save = true;
			if (res)
        Serial.printf("OK\r\n%u.%u.%u.%u\r\n", settings.lan_ip[0],settings.lan_ip[1],settings.lan_ip[2],settings.lan_ip[3]);
			else
        Serial.printf("ERROR\r\n%s\r\n", value);
		} else if (jsonKeyFind(serverAnswer, "\"lannm\"", "\"", value, 64)) {
      bool res = ipv4_parse(value, settings.lan_netmask);
      save = true;
			if (res)
        Serial.printf("OK\r\n%u.%u.%u.%u\r\n", settings.lan_netmask[0],settings.lan_netmask[1],settings.lan_netmask[2],settings.lan_netmask[3]);
			else
        Serial.printf("ERROR\r\n%s\r\n", value);
    } else if (jsonKeyFind(serverAnswer, "\"langw\"", "\"", value, 64)) {
		  bool res = ipv4_parse(value, settings.lan_gw);
      save = true;
			if (res)
        Serial.printf("OK\r\n%u.%u.%u.%u\r\n", settings.lan_gw[0],settings.lan_gw[1],settings.lan_gw[2],settings.lan_gw[3]);
			else
        Serial.printf("ERROR\r\n%s\r\n", value);
  }
    else if (strstr(serverAnswer, "\"getsettings\"")) {
      Serial.printf("{\"settings\":{\"key1\":\"%s\",\"key2\":\"%s\",\"key3\":\"%s\",\"key4\":\"%s\","
        "\"server\":\"%s\",\"script\":\"%s\","
        "\"warmup\":%u,\"sendint\":%u,\"encrypt\":%u,\"mute\":%u,\"disableap\":%u,"
        "\"sw\":%u,\"hw\":%u,\"status\":\"%s\","
        "\"landhcp\":%u,\"lanip\":\"%u.%u.%u.%u\",\"lannm\":\"%u.%u.%u.%u\",\"langw\":\"%u.%u.%u.%u\""
        "}}\r\n",
        settings.ssid, settings.key, settings.userid, settings.userkey, settings.server, settings.script, settings.warmup, settings.sendInt, settings.flag_encrypt, settings.flag_mute, settings.disableap, VER_SW, VER_HW, isConnected()?"connected":"disconnected",
        settings.lan_dhcp, settings.lan_ip[0], settings.lan_ip[1], settings.lan_ip[2], settings.lan_ip[3],
        settings.lan_netmask[0], settings.lan_netmask[1], settings.lan_netmask[2], settings.lan_netmask[3],
        settings.lan_gw[0], settings.lan_gw[1], settings.lan_gw[2], settings.lan_gw[3]
      );
    } else if (strstr(serverAnswer, "\"getdata\"")) {
      // NOTE: the original format string here closed the JSON with a
      // single '}' even though it opens two objects ({"data":{...}) —
      // fixed to "}}" below (was emitting malformed JSON on every call).
      Serial.printf("{\"data\":{\"id\":\"%08lX\","
        "\"temperature\":%.2f,\"humidity\":%.2f,\"pressure\":%lu,"
        "\"cpm\":%lu,\"dose\":%.3f,\"geigervoltage\":%u,\"geigerduty\":%u,"
        "\"battery\":%.2f,\"batterypct\":%u,\"alertlevel\":%u,"
        "\"valid\":%u,\"uptime\":%lu}}\r\n",
        getDeviceID(),
        data.sensorTemperature,  data.sensorHumidity, (uint32_t) data.sensorPressure,
        data.geigerCpm, getDoseRate(), data.geigerVol, data.geigerDuty,
        data.battery, getBatteryPercent(), radAlertLevel,
        data.valid, sec);
    } else if (strstr(serverAnswer, "\"getcal\"")) {
        for (uint8_t i = 0; i<CAL_VALUES;i++)
          Serial.printf("%d,%08lX\r\n", i, (uint32_t)settings.cal[i]);
    } else if (strstr(serverAnswer, "\"default\"")) {
      defaultSettings();
      Serial.printf("OK\r\n");
    }

    // check calibration params
    for (uint8_t i = 0; i< CAL_VALUES; i++)
      if (jsonKeyFind(serverAnswer, calNoun[i], "\"", value, 64)) {
        uint32_t param = hex2int(value);
        calib.setCalibrationParam(i, param);
        settings.cal[i] = param;
        save = true;
        Serial.printf("%d,%08lX,%s\r\n", i, (uint32_t)settings.cal[i], value);
      }
    if (save) {
      saveSettings();
    }
  }
}

/**
 * addAvg
 * Incremental (running) mean update: folds new_value into current_avg
 * given how many samples (current_count) are already averaged, without
 * storing the samples. Used to accumulate sensor readings between
 * transmissions.
 */
void uradmonitor::addAvg(double *current_avg, uint16_t current_count, double new_value) {
   *current_avg = (new_value + *current_avg * current_count) / (current_count + 1) ;
}


/**
 * getDoseRate
 * Converts the current Geiger CPM (counts per minute) reading into an
 * absorbed-dose rate in uSv/h, using the per-tube conversion factor
 * from the detectors module. This is the single source of truth for
 * "the dose" everywhere it's displayed (OLED, webserver, JSON, serial
 * getdata) and for the alert-level thresholds below.
 */
float uradmonitor::getDoseRate() {
  return data.geigerCpm * aux_detectorFactor(GEIGER_TUBE_SBM20);
}

/**
 * getRadAlertLevel
 * Recomputes and returns the current radiation alert level by comparing
 * getDoseRate() against the RAD_ALERT_*_USVH thresholds (uradmonitor.h):
 *   0 = normal, 1 = low, 2 = medium, 3 = high/dangerous.
 * The result is cached in radAlertLevel so serviceBuzzer() (called every
 * loop() iteration) doesn't need to recompute the dose rate itself.
 * When the user has disabled the radiation alarm from PAGE_SETTINGS
 * (alarmEnabled == false), this always reports/caches 0 — this is the
 * single choke point that turns off both the buzzer (serviceBuzzer()
 * keys off radAlertLevel) and the alarm-aware screen-timeout override
 * in callback_second(), without touching either of those in two places.
 */
uint8_t uradmonitor::getRadAlertLevel() {
  if (!alarmEnabled) { radAlertLevel = 0; return 0; }
  float dose = getDoseRate();
  if (dose >= RAD_ALERT_HIGH_USVH)      radAlertLevel = 3;
  else if (dose >= RAD_ALERT_MED_USVH)  radAlertLevel = 2;
  else if (dose >= RAD_ALERT_LOW_USVH)  radAlertLevel = 1;
  else                                   radAlertLevel = 0;
  return radAlertLevel;
}

/**
 * getBatteryPercent
 * Maps the raw battery voltage (readBattery(), already sampled into
 * data.battery each read cycle) onto a 0..100% estimate using the
 * BATTERY_MIN_V/BATTERY_MAX_V reference points. Linear approximation —
 * real Li-ion/LiPo discharge curves are not linear, so treat this as a
 * rough gauge rather than a fuel-gauge-accurate reading.
 */
uint8_t uradmonitor::getBatteryPercent() {
  float v = data.battery;
  if (v <= BATTERY_MIN_V) return 0;
  if (v >= BATTERY_MAX_V) return 100;
  return (uint8_t)(((v - BATTERY_MIN_V) / (BATTERY_MAX_V - BATTERY_MIN_V)) * 100.0f);
}

/**
 * soundClick
 * Short UI feedback beep for a button press, respecting the mute flag
 * (settings.flag_mute) — the same single flag also gates the radiation
 * alert beeps in serviceBuzzer(), per the "un flag de mute" requirement.
 */
void uradmonitor::soundClick() {
  if (settings.flag_mute) return;
  digitalWrite(D5, 1);
  delay(10);
  digitalWrite(D5, 0);
}

/**
 * serviceBuzzer
 * Non-blocking alert-beep scheduler, called on every loop() iteration
 * (not just once per second) so beep timing stays responsive. Does
 * nothing when muted or when radAlertLevel is 0 (normal). Otherwise,
 * once nextBeepDueMs has elapsed, fires one short click and reschedules
 * using the interval matching the current alert level:
 *   1 (low)    -> BEEP_INTERVAL_LOW_MS   ("beep beep rar")
 *   2 (medium) -> BEEP_INTERVAL_MED_MS   ("beep beep des")
 *   3 (high)   -> BEEP_INTERVAL_HIGH_MS  (fastest repeat = quasi-continuous)
 * The due-time comparison is done via subtraction rather than a direct
 * "now >= due" test so it keeps working correctly across a millis()
 * rollover (~49.7 days of uptime).
 */
void uradmonitor::serviceBuzzer() {
  if (settings.flag_mute || radAlertLevel == 0) return;

  uint32_t now = millis();
  if ((int32_t)(now - nextBeepDueMs) < 0) return; // not due yet

  uint32_t interval;
  switch (radAlertLevel) {
    case 1:  interval = BEEP_INTERVAL_LOW_MS; break;
    case 2:  interval = BEEP_INTERVAL_MED_MS; break;
    default: interval = BEEP_INTERVAL_HIGH_MS; break;
  }

  digitalWrite(D5, 1);
  delay(10);
  digitalWrite(D5, 0);

  nextBeepDueMs = now + interval;
}

float uradmonitor::readBattery() {
    int raw = analogRead(A0);                  // 0-1023
    float vbat = (raw / 1023.0) * VBAT_MULTIPLIER;
    return vbat;
}

/**
 * callback_button1 / callback_button1_longpress
 * Button 1 (D3) is purely a menu control (it isn't wired to any power
 * function, unlike button 2 — see callback_button2_longpress()). Both
 * handlers are thin dispatchers onto GUI, which owns all page/cursor
 * state: the audio feedback (a hardware/UI concern) stays here, gated
 * on gui.isOn() so a press that only wakes the screen up stays silent,
 * same as before this was split into its own class.
 *   - Short press: next page, or advance the settings cursor
 *     (GUI::onButton1Short() — see gui.h for exactly which, depending
 *     on the current page).
 *   - Long press: enter or leave the settings menu
 *     (GUI::onButton1Long()) — deliberately NOT part of the short-press
 *     page cycle, so browsing MAIN/NETWORK can never drop the user into
 *     the settings menu by accident.
 */
void uradmonitor::callback_button1() {
  bool wasOn = gui.isOn();
  if (wasOn) soundClick();
  gui.onButton1Short();
}

void uradmonitor::callback_button1_longpress() {
  bool wasOn = gui.isOn();
  if (wasOn) soundClick();
  gui.onButton1Long();
}

/**
 * callback_button2
 * Short-press handler for button 2 (D0): plays a distinct double-click
 * feedback (mute-aware, to distinguish it audibly from button1, and
 * silent if the screen was off and this press only wakes it) then
 * dispatches to GUI::onButton2Short() — previous page, or toggle
 * whichever settings row is selected, depending on the current page
 * (see gui.h). Button 2 is also the physical power-on control for the
 * device (see callback_button2_longpress() and button.h) — a plain
 * short press during normal operation is free to use for
 * navigation/toggling.
 */
void uradmonitor::callback_button2() {
  bool wasOn = gui.isOn();
  if (wasOn && !settings.flag_mute) {
    digitalWrite(D5, 1);
    delay(10);
    digitalWrite(D5, 0);
    delay(20);
    digitalWrite(D5, 1);
    delay(10);
    digitalWrite(D5, 0);
  }
  gui.onButton2Short();
}

/**
 * shutdown
 * Shared power-off sequence: plays a distinct descending double-beep
 * (mute-aware), shows `reason` on the OLED as user feedback, then
 * drives D4 ("EN RL3.3") low to disable the 3.3V regulator enable line
 * — expected to drop power to the whole board shortly after — with a
 * trailing delay(1000) so the message/beep has time to be seen/heard
 * first. Extracted out of callback_button2_longpress() so the new
 * low-battery auto-shutdown check in callback_second() can trigger the
 * exact same sequence with its own message instead of duplicating it.
 */
void uradmonitor::shutdown(const char *reason) {
  if (!settings.flag_mute) {
    digitalWrite(D5, 1); delay(80); digitalWrite(D5, 0);
    delay(80);
    digitalWrite(D5, 1); delay(150); digitalWrite(D5, 0);
  }

  display->ssd1306_command(SSD1306_DISPLAYON);
  display->clearDisplay();
  display->setTextSize(1);
  display->setTextColor(SSD1306_WHITE);
  display->setCursor(16, 28);
  display->print(reason);
  display->display();
  delay(1000);

  // soft-latch off: cuts the 3.3V rail enable (same test code that used
  // to live inline in callback_button1())
  pinMode(D4, OUTPUT);
  digitalWrite(D4, 0);
}

/**
 * callback_button2_longpress
 * Long-press handler for button 2: powers the device off via
 * shutdown() with a "Shutting down..." message. See loop() for how
 * "long" is measured (BUTTON_LONGPRESS_MS, in uradmonitor.h).
 */
void uradmonitor::callback_button2_longpress() {
  shutdown("Shutting down...");
}


/**
 * callback_second
 * The one-second scheduler, driven from loop(). Responsibilities:
 *   - After 'disableap' seconds, tears down the local AP and switches
 *     to station-only mode (security/power measure once configured).
 *   - Delegates OLED power management to gui.tick(): while a radiation
 *     alert is active (radAlertLevel > 0 — already forced to 0 when the
 *     user has disabled the alarm from PAGE_SETTINGS, see
 *     getRadAlertLevel()), the screen is forced on and never times out;
 *     otherwise the normal SCREEN_TIMEOUT_SEC idle timeout applies, or
 *     never fires at all if oledTimeoutEnabled has been turned off from
 *     PAGE_SETTINGS.
 *   - While 'warmup' is counting down, skips sampling (lets sensors
 *     stabilize) and resets the moving-average counter when it reaches
 *     zero.
 *   - Once warm: every READ_INTERVAL seconds it reads the BME280
 *     (temperature/pressure/humidity), marks data invalid on
 *     out-of-range values, applies calibration, folds each reading into
 *     the running averages, samples WiFi RSSI, reads the Geiger module
 *     (CPM/voltage/duty) and battery — triggering shutdown() if the
 *     battery has dropped below BATTERY_MIN_V and low-battery
 *     auto-shutdown is enabled — computes the dose rate and alert
 *     level, appends a history sample for the main page's graph, and
 *     redraws the OLED (only while it's actually on).
 *   - Every 'sendInt' seconds it forces a reconnect if offline, fires
 *     the registered send callback to transmit, and resets the moving
 *     average for the next window.
 */
void uradmonitor::callback_second(uint32_t sec) {

  if (settings.disableap > 0 && sec == settings.disableap) {
    WiFi.softAPdisconnect();
    WiFi.mode(WIFI_STA);
  }

  gui.tick(sec, radAlertLevel > 0, oledTimeoutEnabled);

  if (warmup == 0) {

    // -------------------------------------
    // read sensors only if sensor is active and it is the right interval
    if (sec % READ_INTERVAL == 0) {

      #ifdef DEBUG
        Serial.printf("# sec %03d READING sensors %d \n", sec, mvgAvgCnt);
      #endif

      uint8_t timeout = 100;

      // assume data is valid
      data.valid = true;

      data.signal = WiFi.RSSI();

      double t = 0, h = 0, p = 0;

      bme280.start(BME_ADDRESS);
      bme280.readSensors(&t, &p, &h);
      Serial.printf("BME280: T=%.2f H=%.2f P=%.2f\n", t, h, p);

      if (t <= -40 || t >= 125 || h <= 0 || h == 100 || p == 0) data.valid = false;

      addAvg(&data.sensorTemperature, mvgAvgCnt, calib.calibrate(t, CAL_TEMPERATURE, 0));
      addAvg(&data.sensorPressure, mvgAvgCnt, calib.calibrate(p, CAL_PRESSURE, 1));
      addAvg(&data.sensorHumidity, mvgAvgCnt, calib.calibrate(h, CAL_HUMIDITY, 1));

      // read rad
      data.geigerCpm = geiger.getCPM();
		  data.geigerDuty = geiger.getDuty();
		  data.geigerVol = geiger.getVoltage();


      data.battery = readBattery();

      // Low-battery auto-shutdown: only trust readings that look like a
      // battery is actually connected (>0.5V) so a device running off
      // USB with no LiPo attached doesn't shut itself down on a
      // near-zero reading.
      if (lowBattShutdownEnabled && data.battery > 0.5f && data.battery < BATTERY_MIN_V) {
        shutdown("Low battery!");
      }

      // dose rate + alert level + rolling history for the main page's graph
      float dose = getDoseRate();
      getRadAlertLevel();
      gui.pushHistorySample(dose);

      // moving average increment
      mvgAvgCnt ++;
      // read data complete
      if (gui.isOn()) gui.update(); // skip the I2C refresh entirely while the panel is off
    } //if (sec % READ_INTERVAL == 0) {

    // -------------------------------------
    // ready to send
    if (sec % settings.sendInt == 0) {
      #ifdef DEBUG
        Serial.printf("# sec %03d SENDING \n", sec);
      #endif
      // if no connection force reconnect
      if (!isConnected()) initNetwork();
      pcktsTotal++;

      if (m_pSendFunc) m_pSendFunc();

      mvgAvgCnt = 0; // moving average reset
    }
  }
  else { // if warmup > 0
    #ifdef DEBUG
      Serial.printf("# sec %03d warmup not ready %d\n", sec, warmup);
    #endif
    if (lastSensorVal == 0) {
      // blink while warmup, this goes every second, only if lastVal is null
      //ledGreen(sec % 2); // green
    }
    // decrease warmup
    warmup --;
    // reset moving average when ready
    if (warmup == 0)
      mvgAvgCnt = 0; // moving average reset
  }
}

/**
 * loop
 * Main firmware loop. Derives a one-second tick from millis() and
 * invokes callback_second() once per elapsed second. Services the
 * alert buzzer every iteration (non-blocking scheduling — see
 * serviceBuzzer()), then polls the two front-panel Button instances
 * (see button.h) and dispatches whatever each reports:
 *   - Button 1 (D3): SHORT_PRESS -> callback_button1() (menu "next
 *     page", or advance the settings cursor); LONG_PRESS ->
 *     callback_button1_longpress() (enter/leave the settings menu).
 *   - Button 2 (D0): SHORT_PRESS -> callback_button2() (menu "previous
 *     page", or toggle the selected setting); LONG_PRESS ->
 *     callback_button2_longpress() (soft-latch power OFF). btn2 was
 *     configured (see init()) to swallow its very first release, since
 *     it doubles as the physical power-on latch button and that first
 *     release is just the user letting go after boot, not a real
 *     navigation/shutdown request.
 * Also services two input streams: bytes on the hardware Serial are
 * treated as a command line and dispatched to callback_answer() (local
 * config protocol), while bytes from the SoftwareSerial link to the
 * Geiger module are echoed as hex and fed one at a time into
 * sensor.fusedata() for payload reassembly.
 */
void uradmonitor::loop() {

  // check second tick
  sec = millis() / 1000;
  if (sec != oldsec) {
    oldsec = sec;
    callback_second(sec);
  }

  // non-blocking alert-beep scheduler; cheap no-op check when there's no active alert
  serviceBuzzer();

  switch (btn1.poll()) {
    case Button::Event::SHORT_PRESS: callback_button1();           break;
    case Button::Event::LONG_PRESS:  callback_button1_longpress(); break;
    default: break;
  }

  switch (btn2.poll()) {
    case Button::Event::SHORT_PRESS: callback_button2();           break;
    case Button::Event::LONG_PRESS:  callback_button2_longpress(); break;
    default: break;
  }

  // device protocol, read Geiger MOdule
  int n = 0;
  if (Serial.available()) {
    if (n = Serial.readBytesUntil('\n', m_buf, m_len - 1)) {
      m_buf[n] = 0;
      callback_answer(200, m_buf);
    }
  }
  // send to UART sensor
  if (p_sserial->available()) {

    uint8_t ch = p_sserial->read();
    Serial.printf("%02X", ch);
    geiger.fusedata(ch);
  }

}