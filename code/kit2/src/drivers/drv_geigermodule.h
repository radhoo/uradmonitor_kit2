/**
 *  File:           drv_geigermodule.ch
 *  Version:        1.0
 *  Date:           Apr 14, 2024
 *  License:        Apache License 2.0
 *  Copyright:
 *    (C) 2009 - 2014 Radu Motisan, radu.motisan@gmail.com
 *    (C) 2014 - 2026 MAGNASCI SRL, www.magnasci.com
 *
 *  Description:    Driver for the uRADMonitor Geiger Module — reads the
 *                  UART payload (radiation counts / dose data) from the
 *                  module and exposes it to the firmware. Part of the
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
#include <stdint.h>


class GEIGERMODULE {

	uint8_t buffer[17];
	uint8_t index;
	uint32_t timelocal, cpm;
	uint16_t voltage, duty, freq;


public:
	GEIGERMODULE() {
		timelocal = 0;
		cpm = 0;
		voltage = 0;
		duty = 0;
		freq = 0;
		index = 0;
	}

	uint8_t fusedata(char c);
	bool checksum();
	void parsedata();
	

	uint32_t getTime();


	uint32_t getCPM() { return cpm; }
	uint16_t getDuty() { return duty; }
	uint16_t getVoltage() { return voltage; }
	uint16_t getFrequency() { return freq; }
};
