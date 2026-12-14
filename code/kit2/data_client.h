/**
 *  File:           data_client.h
 *  Version:        1.0
 *  Date:           2026
 *  License:        Apache License 2.0
 *  Copyright:      (C) 2026 Radu Motisan, radu.motisan@gmail.com
 *
 *  Description:    HTTP client for posting measurement data to the
 *                  uRADMonitor server using the EX protocol. Part of
 *                  the uRADMonitor KIT2 open source project.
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

#include "uradmonitor.h"
#include <ESP8266HTTPClient.h>


class DataClient {
  WiFiClient        client;
  uradmonitor       *m_urad;
  char              *m_buf;
  uint16_t          m_len;

  public:
  void init(uradmonitor *urad, char *buf, uint16_t len);  
  bool sendData();
};
