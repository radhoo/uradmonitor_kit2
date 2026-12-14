/**
 *  File:           config.h
 *  Version:        1.0
 *  Date:           2026
 *  License:        Apache License 2.0
 *  Copyright:
 *    (C) 2009 - 2014 Radu Motisan, radu.motisan@gmail.com
 *    (C) 2014 - 2026 MAGNASCI SRL, www.magnasci.com
 *
 *  Description:    Compile-time configuration for the uRADMonitor
 *                  KIT2: device class, server endpoint, send/read
 *                  intervals, sensor selection and default sensor
 *                  calibration coefficients. Part of the uRADMonitor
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
 
 
#pragma once

#define VER_SW            37



// system
#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <SoftwareSerial.h>
#include <HardwareSerial.h>
#include <EEPROM.h>
#include <Wire.h>
#include "src/drivers/Adafruit_SSD1306.h"
#include "src/drivers/splash.h"
#include "src/drivers/drv_geigermodule.h"
#include "src/drivers/drv_bme280.h"

// KIT2
#include "src/config/devices-52/5200XXX_SBM20.h"

// DATA upload protocol
#include "src/data/data_ex.h"


#include "misc.h"
#include "Calibration.h"
#include "limits.h"

//#define            DEFAULT_DEV_NUMBER        0x0C
//#define DEBUG


#define SCREEN_WIDTH    128 // OLED display width, in pixels
#define SCREEN_HEIGHT   64 // OLED display height, in pixels
#define OLED_RESET      -1 // Reset pin # (or -1 if sharing Arduino reset pin)
#define SCREEN_ADDRESS  0x3C ///< See datasheet for Address; 0x3D for 128x64, 0x3C for 128x32

#define BME_ADDRESS     0x76

#define VBAT_MULTIPLIER 4.7  // (220k + 150k + 100k) / 100k


// eeprom settings structure
typedef struct {
  char sig[4];
  uint16_t sendInt;   // 2
  uint16_t warmup;    // 2
  uint8_t flag_mute;  // 1
  uint16_t disableap; // 2
  uint8_t flag_encrypt;

  char ssid[64];      // 64
  char key[64];       // 64
  char userid[64];    // 64
  char userkey[64];   // 64
  char ownssid[64];
  char ownkey[64];
  char server[64];
  char script[64];
  uint8_t lan_dhcp;			// 1B is set will use DHCP, enabled by default
	uint8_t lan_ip[4];			// 4B // if not set, DHCP will be used
	uint8_t lan_gw[4];			// 4B gateway
	uint8_t	lan_netmask[4]; 	// 4B netmask


  uint32_t cal[CAL_VALUES];  // 60B: CAL_VALUES * 4 size, concatenated as AABB for ax+b

} t_settings; // total:
