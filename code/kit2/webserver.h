/**
 *  File:           webserver.h
 *  Version:        1.0
 *  Date:           Aug 26, 2026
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

#pragma once

#include "config.h"
#include "uradmonitor.h"
#include <ESP8266WebServer.h>

class Webserver {
  ESP8266WebServer  server;                             // Define a web server at port 80 for HTTP

  uradmonitor *m_urad;
  char *m_buf;
  uint16_t m_len;

  public:

  void init(uradmonitor *urad, char *buf, uint16_t len);
  void loop();

  // webpages
  void handleRoot();
  void handleJSON();
  void handleConfig();
  void handleSave() ;
  void handleNotFound();
  
};
