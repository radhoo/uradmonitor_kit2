/**
 *  File:           webserver.cpp
 *  Version:        1.4
 *  Date:           Sep 06, 2026 (rev 4: plain-text dose value, alert status line centered below the table)
 *  License:        Apache License 2.0
 *  Copyright:
 *    (C) 2009 - 2014 Radu Motisan, radu.motisan@gmail.com
 *    (C) 2014 - 2026 MAGNASCI SRL, www.magnasci.com
 *
 *  Description:    Onboard HTTP server for the uRADMonitor KIT2 firmware
 *                  (ESP8266). Serves a human-readable status page, a JSON
 *                  status endpoint, and a WiFi/account configuration page
 *                  and its save handler. Wraps the ESP8266WebServer
 *                  library and renders responses into the shared
 *                  m_buf/m_len scratch buffer owned by the uradmonitor
 *                  instance. Part of the uRADMonitor KIT2 open source
 *                  project.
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

#include "webserver.h"

/**
 * loop()
 * ------
 * Must be called on every main firmware loop iteration. Delegates to
 * ESP8266WebServer::handleClient(), which polls for an incoming TCP
 * connection, parses the HTTP request line/headers, dispatches it to the
 * handler registered for the matching URI (see init()), and closes the
 * connection once the handler has called server.send(). This function
 * does not block waiting for a client; if no request is pending it
 * returns immediately.
 */
void Webserver::loop() {
  server.handleClient();
}

/**
 * init()
 * ------
 * One-time setup, expected to run once during firmware startup.
 *  - Stores references to the owning `uradmonitor` instance and to the
 *    shared scratch buffer (m_buf/m_len) that all handlers below render
 *    their HTML/JSON responses into. Reusing one static buffer avoids
 *    per-request heap allocation on the constrained ESP8266.
 *  - Registers the URI routing table: "/" (status page), "/j" (JSON
 *    status), "/c" (config form), "/s" (save config), plus a catch-all
 *    404 handler for anything else.
 *  - Calls server.begin() to start listening for TCP connections on the
 *    configured port (default 80).
 *
 * Params:
 *  urad - pointer to the device's uradmonitor instance; used by the
 *         handlers to read sensor data/settings and to trigger actions
 *         (saveSettings(), initNetwork()).
 *  buf, len - shared output buffer and its capacity, owned by the
 *         caller; must stay valid for the lifetime of the Webserver
 *         instance since every handler writes into it directly.
 */
void Webserver::init(uradmonitor *urad, char *buf, uint16_t len) {
  m_urad = urad;
  m_buf = buf;
  m_len = len;
  // webserver
  server.on("/", std::bind(&Webserver::handleRoot, this));
  server.on("/j", std::bind(&Webserver::handleJSON , this));
  server.on("/c", std::bind(&Webserver::handleConfig , this));
  server.on("/s", std::bind(&Webserver::handleSave , this));
  server.onNotFound (std::bind(&Webserver::handleNotFound , this));
  server.begin();
}


/**
 * handleRoot()
 * ------------
 * Handler for GET "/". Builds the device's live status page as plain
 * HTML (auto-refreshing every 10s via <meta refresh>) and sends it with
 * a 200 response.
 *
 * Layout, top to bottom (reordered per feedback so all the actual
 * measurements sit together at the top, ahead of the housekeeping
 * info):
 *   1. header + title (device id/model/HW-SW version, [MAP] link) +
 *      the sensor-name subheading.
 *   2. ALL live measurements in one place, in three columns:
 *      temperature/pressure/humidity; radiation dose rate (uSv/h, from
 *      uradmonitor::getDoseRate(), plain text like every other reading)
 *      plus CPM; and battery voltage/percentage plus the Geiger
 *      module's tube HV/duty underneath it — the same set shown on the
 *      OLED's main page and returned by "/j" and the serial "getdata"
 *      command. A colour-coded status line (normal/LOW/MEDIUM/HIGH)
 *      follows, centered under all three columns rather than tied to
 *      the dose cell specifically.
 *   3. housekeeping: uptime/send-interval/packet stats, WiFi link/
 *      signal/IP/DNS, warmup/valid state, and the JSON/CONFIG nav
 *      links.
 *   4. footer branding line (uRADMonitor® / Magnasci SRL).
 *   5. a trailing debug line showing the byte length of the buffer so
 *      far, then closes the HTML.
 * Each pass re-writes m_buf from a format string that also reads the
 * *current* contents of m_buf back in as a "%s" source argument (i.e.
 * buffer used as both destination and one of the varargs) to
 * progressively append more markup.
 * NOTE: this "%s"-with-self-as-source pattern relies on snprintf writing
 * left-to-right so the source bytes are consumed before being
 * overwritten; it is not guaranteed safe by the C standard (overlapping
 * source/destination is undefined behaviour) even though it works in
 * practice with the libc used here. Worth a comment/warning for anyone
 * porting this to a different toolchain.
 *
 * Finally sends the assembled buffer as "text/html" with HTTP 200.
 */
void Webserver::handleRoot() {
  // Pass 1: header + title only (stop before any measurement content).
  snprintf(m_buf, m_len,
    "<html><head><meta http-equiv=\"refresh\" content=\"10\"><meta name=\"viewport\" content=\"width=device-width, initial-scale=1\"><meta charset=\"UTF-8\"><title>uRADMonitor</title><style>td b { font-family: monospace; }</style></head>"
    "<body><font face='courier'><br><br><center><h3><u>uRADMonitor <a href=\"https://www.uradmonitor.com/tools/dashboard-04/?open=%08lX\">MODEL KIT2 %08lX</a> - HW:%d SW:%d</u> <a href=\"https://www.uradmonitor.com/?open=%08lX\">[MAP]</a></h3><h4>%s</h4>",
    m_urad->getDeviceID(), m_urad->getDeviceID(), VER_HW, VER_SW, m_urad->getDeviceID(), SENSOR_NAME
  );

  // Pass 2: all live measurements together — environmental sensors plus
  // radiation/Geiger/battery — mirrors GUI::drawPageDose()/drawPageSensors() on the OLED.
  // The dose figure is plain text, same as every other reading in the
  // table (no oversized inline span) — the colour-coded alert label
  // that used to sit inline next to it is now a separate row centered
  // below all 3 columns, so it reads as a status line for the whole
  // measurement block rather than being tied to just the dose cell.
  {
    float dose = m_urad->getDoseRate();
    uint8_t alertLvl = m_urad->getRadAlertLevel();
    const char* alertLabel =
      (alertLvl == 3) ? "<span style=\"color:red;\">HIGH</span>" :
      (alertLvl == 2) ? "<span style=\"color:orange;\">MEDIUM</span>" :
      (alertLvl == 1) ? "<span style=\"color:goldenrod;\">LOW</span>" :
                         "<span style=\"color:green;\">normal</span>";
    snprintf(m_buf, m_len,
      "%s<table cellpadding='10px' style=''><tr>"
      "<td><b>Temperature:</b>%s&deg;C<br><b>Pressure:</b>%luPa<br><b>Humidity:</b>%sRH</td>"
      "<td><b>Dose:</b>%.2f &micro;Sv/h<br>"
      "<b>CPM:</b>%lu</td>"
      "<td><b>Battery:</b>%.2fV (%u%%)<br>"
      "<b>Geiger HV:</b>%uV<br><b>Duty:</b>%u/1000</td>"
      "</tr></table>"
      "<center><b>Status: %s</b></center>",
      m_buf,
      String(m_urad->data.getTemperature(),2).c_str(), m_urad->data.getPressure(), String(m_urad->data.getHumidity(),2).c_str(),
      dose,
      m_urad->data.geigerCpm,
      m_urad->data.battery, m_urad->getBatteryPercent(),
      m_urad->data.geigerVol, m_urad->data.geigerDuty,
      alertLabel
    );
  }

  // Pass 3: housekeeping — uptime/interval/stats, WiFi/IP/DNS, warmup/valid, nav links.
  snprintf(m_buf, m_len,
    "%s<table cellpadding='10px' style=''><tr><td><b>Time:    </b>%lus<br><b>Interval:</b>%us<br><b>Stats:   </b>%lu/%lu %u</td>"
    "<td><b>WIFI:</b>%s (%d)<br><b>IP:  </b>%s<br><b>DNS: </b>%s</td></tr></table>"
    "Warmup: %us | %s | <u>Send in: %us</u> | <a href=\"/j\">JSON</a> | <a href=\"/c\">CONFIG</a><br><br>",
    m_buf,
    m_urad->sec, m_urad->settings.sendInt, m_urad->pcktsOk, m_urad->pcktsTotal, m_urad->code,
    m_urad->isConnected()?"connected":"disconnected",
    m_urad->isConnected()?WiFi.RSSI() : 0,
    m_urad->getLocalIP(),
    m_urad->getDNSIP(),
    m_urad->getWarmup(),
    ((m_urad->getWarmup() >0 )?"<span style=\"color:orange;\">wait</span>":((m_urad->data.valid == true)?"<span style=\"color:green;\">valid</span>":"<span style=\"color:red;\">invalid</span>")),
    (m_urad->settings.sendInt -  m_urad->sec % m_urad->settings.sendInt)
  );

  // Pass 4: branding footer.
  snprintf(m_buf, m_len, "%s<font size=\"-2\"><a href=\"https://www.uradmonitor.com\">uRADMonitor®</a> is a global project of Magnasci SRL Romania <span style='color:blue'>■</span><span style='color:yellow'>■</span><span style='color:red'>■</span> 2015-2026</font></body></html>", m_buf);

  server.send ( 200, "text/html", m_buf );
}

/**
 * handleJSON()
 * ------------
 * Handler for GET "/j". Serves a compact JSON snapshot of the device's
 * current reading: device id (hex), device class, temperature, humidity,
 * pressure, radiation CPM/dose rate, Geiger tube voltage/duty cycle,
 * battery voltage/percentage, current alert level, data-valid flag,
 * uptime in seconds, and WiFi signal — the same parameter set shown on
 * the OLED and the "/" status page, and returned by the serial
 * "getdata" command (see uradmonitor::callback_answer()).
 * Sent with HTTP 200.
 * NOTE: previously sent as Content-Type "text/html" — fixed to
 * "application/json" here since this revision touches the function
 * anyway; harmless either way for most JSON consumers, but this is the
 * technically-correct label.
 */
void Webserver::handleJSON() {
  //data.buildJSON(m_buf, m_len,  deviceId,  DEV_CLASS, sec);
  snprintf ( m_buf, m_len, "{\"data\":{\"id\":\"%08lX\",\"type\":\"%X\","
  "\"temperature\":%s,\"humidity\":%s,\"pressure\":%lu,"
  "\"cpm\":%lu,\"dose\":%.3f,\"geigervoltage\":%u,\"geigerduty\":%u,"
  "\"battery\":%.2f,\"batterypct\":%u,\"alertlevel\":%u,"
  "\"valid\":%u,\"uptime\":%lu,\"signal\":%d}}",
  m_urad->getDeviceID(), DEV_CLASS,
  String(m_urad->data.getTemperature(),2).c_str(),  String(m_urad->data.getHumidity(),2).c_str(),   m_urad->data.getPressure(),
  m_urad->data.geigerCpm, m_urad->getDoseRate(), m_urad->data.geigerVol, m_urad->data.geigerDuty,
  m_urad->data.battery, m_urad->getBatteryPercent(), m_urad->getRadAlertLevel(),
  m_urad->data.valid, m_urad->sec, m_urad->data.getSignal() );

  server.send( 200, "application/json", m_buf);
}

/**
 * signal()
 * --------
 * Free helper (not a Webserver method) that maps a WiFi RSSI value (in
 * dBm, always negative) to a human-readable quality label, used when
 * rendering the scanned-network list in handleConfig(). Thresholds:
 *   > -50 dBm : "very good"
 *   > -60 dBm : "good"
 *   > -70 dBm : "average"
 *   > -80 dBm : "low"
 *   otherwise : "weak"
 * NOTE: returns `char *` pointing at string literals; these should be
 * `const char *` — works here because literals live in read-only/flash
 * storage and are never written through, but the missing const will
 * trigger deprecation warnings on stricter toolchains. Also, naming a
 * global function `signal` shadows the POSIX <csignal> `signal()`;
 * consider a more specific name (e.g. `rssiLabel`) to avoid confusion.
 */
char *signal(int rssi) {
  if (rssi > -50) return "very good";
  else if (rssi > -60) return "good";
  else if (rssi > -70) return "average";
  else if (rssi > -80) return "low";
  else  return "weak";
}


/**
 * handleConfig()
 * --------------
 * Handler for GET "/c". Renders the WiFi + account configuration form:
 *   1. Runs a *blocking* WiFi.scanNetworks() (comment in the original
 *      code already flags this as slow) and lists every SSID found as a
 *      radio button, pre-selecting the one matching the currently
 *      configured settings.ssid and annotating each with a signal-
 *      quality label from signal(). NOTE: this blocks the single-
 *      threaded firmware loop for the scan duration (can be several
 *      seconds), during which sensor sampling/reporting and the
 *      watchdog are not serviced — a risk worth documenting or moving
 *      off the request path.
 *   2. Appends fields for the WiFi key to join, the device's own AP
 *      SSID, and its own AP key (pre-filled with the current key —
 *      i.e. the existing WiFi credentials are echoed back in plain
 *      text into the HTML form; acceptable only because this page is
 *      only reachable on the device's own local AP/LAN, but worth
 *      calling out explicitly given the public release).
 *   3. Appends the uRADMonitor user-id/user-key fields (also pre-filled
 *      in plain text) and Save/Back buttons.
 * Each section is appended with the same "buffer as both destination
 * and %s source" pattern noted in handleRoot(). Sent as "text/html"
 * with HTTP 200.
 *
 * NOTE: `strncpy(tmp, WiFi.SSID(i).c_str(), 64)` into a 64-byte `tmp`
 * buffer does not guarantee NUL-termination when the source SSID is
 * exactly 64 bytes (max SSID length is actually 32 bytes per the WiFi
 * spec, so unlikely to trigger in practice, but the off-by-one pattern
 * — size should generally be sizeof(tmp)-1 with explicit termination —
 * is worth fixing for robustness).
 */
void Webserver::handleConfig() {
  snprintf( m_buf, m_len,
  "<html><head><meta name=\"viewport\" content=\"width=device-width, initial-scale=1\"><title>Config</title></head>\
  <body><font face='courier'><div stlye=\"width:80%;max-width:400px;\">\
  <h3>Configuration</h3><br>\
  <form action=\"/s\" method=\"post\">\
  <b>Connect to: %s</b><br>\
  <div style=\"overflow-y: auto;overflow-x: hidden; max-width:400px; height:100px; \">", m_urad->settings.ssid );

  // blocking, this takes a little while
  int numberOfNetworks = WiFi.scanNetworks();
  if (numberOfNetworks == 0)
    snprintf( m_buf, m_len,  "%sCannot connect, no network in range.", m_buf);
  else {
    for(int i =0; i<numberOfNetworks; i++) {
      char tmp[64] = {0};
      strncpy(tmp, WiFi.SSID(i).c_str(), 64);
      if (strcmp(tmp, m_urad->settings.ssid) == 0)
        snprintf( m_buf, m_len,  "%s<input type=\"radio\" id=\"ssid\" name=\"ssid\" value=\"%s\" checked/> %s [%s]<br>",m_buf,  tmp, tmp, signal(WiFi.RSSI(i)));
      else
        snprintf( m_buf, m_len,  "%s<input type=\"radio\" id=\"ssid\" name=\"ssid\" value=\"%s\"/> %s [%s]<br>",m_buf,  tmp, tmp, signal(WiFi.RSSI(i)));
    }
  }

  snprintf(m_buf, m_len,"%s\
    </div>\
    Enter key: <input type=\"password\" placeholder=\"KEY?\" id=\"wifikey\" name=\"wifikey\" value=\"\">\
    <br><br><b>Sensor WiFi:</b> %s<br>\
    New key: <input type=\"text\" placeholder=\"type key\" id=\"ok1\" name=\"ok1\" value=\"%s\"><br>\
    Retype : <input type=\"text\" placeholder=\"type again\" id=\"ok2\" name=\"ok2\" value=\"%s\"><br>\
    <br>",
  m_buf,
  m_urad->settings.ownssid,
  m_urad->settings.ownkey, m_urad->settings.ownkey
  );

   snprintf(m_buf, m_len,"%s\
    <br><b>Your User (<a href=\"http://www.uradmonitor.com/dashboard\">?</a>):</b><br>\
    User-id: <input type=\"text\" placeholder=\"type key\" id=\"userid\" name=\"userid\" value=\"%s\"><br>\
    User-key : <input type=\"text\" placeholder=\"type again\" id=\"userkey\" name=\"userkey\" value=\"%s\"><br>\
    <br><br><button>Save</button>\
    <button type=\"submit\" formaction=\"/\">Back</button>\
    </form>\
  </font></body>\
  </html>",
  m_buf,
  m_urad->settings.userid,
  m_urad->settings.userkey
  );

  server.send( 200, "text/html", m_buf);
}


/**
 * handleSave()
 * ------------
 * Handler for POST "/s" (the config form's submit target). Validates
 * and persists the new WiFi/account settings, then triggers a
 * reconnect:
 *   1. Reads "ssid"/"wifikey" from the POST body via bounded strlcpy
 *      into fixed 64-byte buffers; rejects (HTTP 500) if either is
 *      empty — this is the network to join, not the device's own AP
 *      key.
 *   2. Reads "ok1"/"ok2" (new own-AP key, entered twice) and rejects
 *      (HTTP 500) unless they match and are at least 8 characters —
 *      this is the only length/strength check performed anywhere on
 *      credentials in this file.
 *   3. If both checks pass, copies ssid/wifikey/ok1/userid/userkey
 *      straight into the persistent `settings` struct (comment in the
 *      original code already flags "save regardless of result?!" —
 *      i.e. these values are written to EEPROM without first
 *      confirming the device can actually join the given network).
 *   4. Calls m_urad->saveSettings() to commit to EEPROM.
 *   5. Re-renders the root status page via handleRoot() as the HTTP
 *      response for this POST.
 *   6. Calls m_urad->initNetwork() to apply the new WiFi settings
 *      (this happens *after* the response has already been queued/sent
 *      by handleRoot(), so the reconnect doesn't block the reply to the
 *      client that just submitted the form).
 *
 * NOTE: `ok1`/`ok2` are still copied with plain `strcpy` into `tmp1`/
 * `tmp2` (unlike `ssid`/`wifikey` above, which already use bounded
 * `strlcpy`) — the same unbounded-length risk flagged previously
 * applies to those two fields and is worth closing the same way.
 * `userid`/`userkey` are copied straight into `settings` with
 * `strncpy(..., 64)`, which is bounded but still not validated for
 * length against the field's actual capacity elsewhere.
 */
void Webserver::handleSave() {
  char tmp1[64] = {0}, tmp2[64] = {0};
  strlcpy(tmp1, server.arg("ssid").c_str(), sizeof(tmp1));
  strlcpy(tmp2, server.arg("wifikey").c_str(), sizeof(tmp2));

  if(!strlen(tmp1) || !strlen(tmp2)) {
    server.send(500, "text/plain", "Wrong Wifi SSID or Key");
    return;
  }

  strcpy(tmp1, server.arg("ok1").c_str());
  strcpy(tmp2, server.arg("ok2").c_str());

  if(strcmp(tmp1, tmp2) !=0 || strlen(tmp1) < 8) {
   server.send(500, "text/plain", "Wifi Keys don't match or wrong.");
    return;
  }

  // save regardless of result?!
  strncpy(m_urad->settings.ssid, server.arg("ssid").c_str(), 64);
  strncpy(m_urad->settings.key, server.arg("wifikey").c_str(), 64);
  strncpy(m_urad->settings.ownkey, server.arg("ok1").c_str(), 64);
  strncpy(m_urad->settings.userid, server.arg("userid").c_str(), 64);
  strncpy(m_urad->settings.userkey, server.arg("userkey").c_str(), 64);

  // commit to EEPROM
  m_urad->saveSettings();
  // go back to main page
  handleRoot();

  //
  m_urad->initNetwork();
}


/**
 * handleNotFound()
 * ----------------
 * Catch-all handler registered via server.onNotFound() for any request
 * whose URI doesn't match one of "/", "/j", "/c", "/s". Builds a plain-
 * text diagnostic (requested URI, HTTP method, and every request
 * argument with its value) and returns it with HTTP 404.
 * NOTE: since this echoes request arguments back verbatim as
 * "text/plain" (not HTML), there's no XSS risk from a browser
 * rendering it, but it does reflect arbitrary client-supplied input
 * into the response body — generally fine for a plain-text diagnostic
 * endpoint, just worth being aware of.
 */
void Webserver::handleNotFound() {

  String message = "File Not Found\n\n";
  message += "URI: ";
  message += server.uri();
  message += "\nMethod: ";
  message += ( server.method() == HTTP_GET ) ? "GET" : "POST";
  message += "\nArguments: ";
  message += server.args();
  message += "\n";
  for ( uint8_t i = 0; i < server.args(); i++ ) {
    message += " " + server.argName ( i ) + ": " + server.arg ( i ) + "\n";
  }
  server.send ( 404, "text/plain", message );

}