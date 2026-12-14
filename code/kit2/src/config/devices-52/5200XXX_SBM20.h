/**
 *  File:           52000XXX_SBM20.h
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
 *                  KIT2 open source project. Custom config for SBM20 KIT2 units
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

#include "../models.h"
#include "../sensors.h"
#include "../detectors.h"


#define 			ENCRYPT_PAYLOAD										// Payload should always be encrypted, E3/E3B format
#define 			DEFAULT_SEND_INTERVAL 		60	 					// 5min for LoraWAN // 10!
#define 			DEFAULT_WARMUP		 		0	 					// 110sec for CO2
#define      		READ_INTERVAL   			5
#define 			VER_HW						1
#define				DEV_CLASS					0x52
#define				DEFAULT_SERVER 				"data.uradmonitor.com"	// The name of the virtual host which you want to  contact to - hostname
#define 			DEFAULT_SCRIPT 				"/api/v1/upload/ex"	// server resource to call
#define 			DEFAULT_INTERNET_SSID		"WRM_2.4GHz"			// default WIFI to connect to
#define 			DEFAULT_INTERNET_KEY		"qq_wifi_4929"			// default WIFI key

#define 			DEFAULT_MUTE				1

#define       		DEFAULT_DISABLEAP     		0         // 0 if not used, or number of seconds to disable internal hotspot
#define 			DEFAULT_ENCRYPT				1

#define 			SENSOR 						GEIGER_TUBE_SBM20
#define 			SENSOR_BAUDRATE				9600


#define 			DEFAULT_USEDHCP 			1

#define 			DEBUG



//#define SENSOR_CLASS ZH03B
#define SENSOR_NAME "GEIGER MODULE"

#define DATA_CLASS	 Data_EX

#define				CAL_DEF_TEMPERATURE			0x00648366		// -8.7
#define				CAL_DEF_PRESSURE			0x00640000		// 1*x + 0
#define				CAL_DEF_HUMIDITY			0x006409C4		// +25
