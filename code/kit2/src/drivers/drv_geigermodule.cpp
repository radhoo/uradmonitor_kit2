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

#include "drv_geigermodule.h"



uint8_t GEIGERMODULE::fusedata(char c) {
	buffer[index] = c;
	
	if ((index == 0 && c != 0xB0) || (index == 1 && c != 0xB1)) {
		index = 0; return 0;
	}

	// check if ready
	if (checksum()) {
		parsedata();

	}

	index ++;

	// active reportng
	if (index >= 17) index = 0; // start over
	
	return index;
}

bool GEIGERMODULE::checksum() {
	if (index != 16) return false;
  	uint8_t checksum = 0xFF;
  	for (uint8_t i = 0; i < 16; i++)
    	checksum -= buffer[i];
  	return ((checksum +1) == buffer[16]) ;
}

void GEIGERMODULE::parsedata() {
	timelocal = (buffer[2] << 24) |  (buffer[3] << 16) |  (buffer[4] << 8) | buffer[5];
	cpm = (buffer[6] << 24) |  (buffer[7] << 16) |  (buffer[8] << 8) | buffer[9];
	voltage =  (buffer[10] << 8) | buffer[11];
	duty =  (buffer[12] << 8) | buffer[13];
	freq =  (buffer[14] << 8) | buffer[15];
}

