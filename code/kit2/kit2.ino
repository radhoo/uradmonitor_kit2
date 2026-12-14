/**
 *  File:           kit2.ino
 *  Version:        1.0
 *  Date:           Aug 26, 2026
 *  License:        Apache License 2.0
 *  Copyright:
 *    (C) 2009 - 2014 Radu Motisan, radu.motisan@gmail.com
 *    (C) 2014 - 2026 MAGNASCI SRL, www.magnasci.com
 *
 *  Description:    uRADMonitor KIT2 firmware (ESP8266).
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
#include "webserver.h"
#include "data_client.h"

uradmonitor       urad;
Webserver         web;
DataClient        client;

char buffer[BUFFER_SIZE];

/**
 * sendFunc()
 * ----------
 * Callback passed into urad.init() below; invoked by the uradmonitor
 * core (uradmonitor.cpp) whenever it decides a reading is due to be
 * transmitted (i.e. on its internal sendInt schedule). Simply forwards
 * to DataClient::sendData(), which packages the current reading in
 * `buffer` and pushes it out (HTTP) to the uradmonitor.com backend.
 * Kept as a free function/callback (rather than a direct call from
 * uradmonitor) to avoid a hard dependency of uradmonitor.cpp on
 * DataClient.
 */
void sendFunc() {
  client.sendData();
}

/**
 * hw_wdt_disable()
 * -----------------
 * Directly clears bit 0 of the ESP8266 hardware watchdog control
 * register at fixed address 0x60000900, turning the *hardware* WDT
 * off. This is independent of/lower-level than the software watchdog
 * managed via ESP.wdtEnable()/ESP.wdtDisable() used in setup() below.
 * NOTE: not called anywhere in this file — currently dead code. If
 * kept for use elsewhere (e.g. around a long blocking operation such
 * as WiFi.scanNetworks() in webserver.cpp's handleConfig()), it should
 * be paired with hw_wdt_enable() immediately after the blocking call
 * returns; leaving the hardware WDT permanently off removes the
 * lowest-level protection against a firmware hang.
 */
void hw_wdt_disable(){
  *((volatile uint32_t*) 0x60000900) &= ~(1); // Hardware WDT OFF
}

/**
 * hw_wdt_enable()
 * ----------------
 * Sets bit 0 of the same hardware watchdog control register, turning
 * the ESP8266 hardware WDT back on. Counterpart to hw_wdt_disable().
 * NOTE: also unused/dead code in this file currently — see the note
 * above.
 */
void hw_wdt_enable(){
  *((volatile uint32_t*) 0x60000900) |= 1; // Hardware WDT ON
}

/**
 * setup()
 * -------
 * Arduino entry point, runs once at boot/reset. Order matters here:
 *   1. Enables the ESP8266 *software* watchdog with a 15s timeout
 *      (ESP.wdtEnable) — if loop() (or anything called from it, or
 *      setup() itself) fails to yield/return for 15s straight, the
 *      device resets. NOTE: webserver.cpp's handleConfig() runs a
 *      blocking WiFi.scanNetworks() on the request path, which can
 *      take several seconds — worth checking it stays safely under
 *      this 15s budget under worst-case conditions (many networks in
 *      range).
 *   2. Starts the debug UART at 9600 baud.
 *   3. urad.init(buffer, BUFFER_SIZE, &sendFunc) — wires up the shared
 *      scratch buffer and the send callback before anything else
 *      touches them.
 *   4. Derives a stable 32-bit device ID from the DEV_CLASS byte plus
 *      the last 3 bytes of the WiFi MAC address (mac[3..5]), so each
 *      physical unit gets a unique, deterministic ID without needing
 *      EEPROM-provisioned serials. (The commented-out line below it is
 *      leftover dead code for an alternate ID scheme based on a fixed
 *      DEFAULT_DEV_NUMBER — safe to delete once confirmed unused.)
 *   5. urad.loadSettings() — reads persisted WiFi/user config from
 *      EEPROM/flash. Must happen *before* urad.initNetwork() (per the
 *      "goes before initnetwork" comment) since initNetwork() needs
 *      the loaded SSID/key to attempt a connection.
 *   6. urad.initSensors() — brings up the onboard sensors (e.g. BME280,
 *      Geiger module) before the network/webserver are live, so a
 *      request to "/" or "/j" never races an uninitialized sensor.
 *   7. urad.initNetwork() — connects to the configured WiFi (or falls
 *      back to AP/config mode if none is set/reachable).
 *   8. web.init(&urad, buffer, BUFFER_SIZE) — registers HTTP routes and
 *      starts the onboard webserver (see webserver.cpp), sharing the
 *      same `urad` instance and scratch buffer.
 *   9. client.init(&urad, buffer, BUFFER_SIZE) — wires up the data
 *      client (used by sendFunc() above) with the same instance/buffer.
 * NOTE: none of init steps 3-9 check/report a failure return value;
 * if initSensors() or initNetwork() fails silently, the firmware
 * proceeds into loop() regardless.
 */
 //
 

void setup() {
  ESP.wdtEnable(15000);  // 15 secunde

  Serial.begin(9600);
  Wire.begin(D2, D1);  // SDA=D2(GPIO4), SCL=D1(GPIO5)
    
  

  

  urad.init(buffer, BUFFER_SIZE, &sendFunc);
  // configure globals

  byte mac[6];
  WiFi.macAddress(mac);
  urad.setDeviceID(((uint32_t)DEV_CLASS << 24) | ((uint32_t)mac[3] << 16) | ((uint32_t)mac[4] << 8) | ((uint32_t)mac[5]));
  #ifdef DEBUG
    Serial.printf("Device ID: %08lX\n", urad.getDeviceID());
  #endif

  
  // urad.setDeviceID(((uint32_t)DEV_CLASS << 24) | ((uint32_t)DEFAULT_DEV_NUMBER & 0x00FFFFFF));

  // goes before initnetwork
  urad.loadSettings();

  // init sensors
  urad.initSensors();

  urad.initNetwork();


  // init webserver
  web.init(&urad, buffer, BUFFER_SIZE);

  // init client
  client.init(&urad, buffer, BUFFER_SIZE);
}



/**
 * loop()
 * ------
 * Arduino main loop, called continuously after setup(). On every pass:
 *   1. yield() — hands control back to the ESP8266 SDK/WiFi stack so it
 *      can service its own background tasks (and, together with
 *      returning from loop(), keeps the software watchdog fed).
 *   2. urad.loop() — advances the core device state machine: sensor
 *      polling/timing, the sendInt countdown that eventually triggers
 *      sendFunc() via the callback wired in setup(), and any warmup/
 *      connection-state bookkeeping.
 *   3. web.loop() — services any pending HTTP client connection (see
 *      Webserver::loop() in webserver.cpp), dispatching to the
 *      registered route handlers.
 * NOTE: nothing here directly feeds the *hardware* watchdog — it relies
 * entirely on the software watchdog set up in setup(), and on
 * hw_wdt_disable()/hw_wdt_enable() (currently unused) not having been
 * left in the "disabled" state by some other code path.
 */
void loop() {
  yield();
  urad.loop() ;
  web.loop();
  /* uint8_t found = 0;
    for (uint8_t addr = 1; addr < 127; addr++) {
        Wire.beginTransmission(addr);
        if (Wire.endTransmission() == 0) {
            Serial.print("Found: 0x");
            Serial.println(addr, HEX);
            found++;
        }
    }
    if (found == 0) Serial.println("No I2C devices found!");
    else Serial.print("Total: "); Serial.println(found);
    
    Serial.println("---");
    delay(3000);*/
}