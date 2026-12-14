/**
 *  File:           detectors.cpp
 *  Version:        1.1
 *  Date:           2015 - 2026
 *  License:        Apache License 2.0
 **
 ** Copyright:   
 **	(C) 2009 - 2014 Radu Motisan, radu.motisan@gmail.com
 ** (C) 2014 - 2026 MAGNASCI SRL, www.magnasci.com
 *
 *  Description:    Define Geiger tubes and conversion factors for
 *                  CPM to equivalent dose. Part of the uRADMonitor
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

#include "detectors.h"

// not more than 10 chars!
const char *aux_detectorName(uint8_t param) {
	switch (param) {
		case GEIGER_TUBE_SBM20:	return "SBM20";
		case GEIGER_TUBE_SI29BG:	return "SI29BG";
		case GEIGER_TUBE_SBM19:	return "SBM19";
		case GEIGER_TUBE_LND712:	return "LND712";
		case GEIGER_TUBE_SBM20M:	return "SBM20M";
		case GEIGER_TUBE_SI22G:	return "SI22G";
		case GEIGER_TUBE_STS5:		return "STS5";
		case GEIGER_TUBE_SI3BG:	return "SI3BG";
		case GEIGER_TUBE_SBM21:	return "SBM21";
		case GEIGER_TUBE_SBT9:		return "SBT9";
		case GEIGER_TUBE_SI1G:		return "SI1G";
		case GEIGER_TUBE_SI8B:		return "SI8B";
		case GEIGER_TUBE_SBT10A:	return "SBT10A";
		case GEIGER_TUBE_J305:		return "J305";
		case GEIGER_TUBE_M4011:	return "M4011";
		default:			return "unknown";
	}
}

uint8_t getDetector(uint8_t param) {
	switch (param) {
		case 0x11: return GEIGER_TUBE_SBM20;
		case 0x12: return GEIGER_TUBE_SI29BG;
		case 0x41: return GEIGER_TUBE_SBM20;
		case 0x51: return GEIGER_TUBE_SBM20;
		case 0x82: return GEIGER_TUBE_SI29BG;
		default: return GEIGER_TUBE_UNKNOWN;
	}
}

float aux_detectorFactor(uint8_t param) {
	switch (param) {
		case GEIGER_TUBE_SBM20: 	return 0.006315; // CPM 19
		case GEIGER_TUBE_SI29BG: 	return 0.010000; // CPM 12
		case GEIGER_TUBE_SBM19: 	return 0.001500; // CPM 80
		case GEIGER_TUBE_LND712: 	return 0.005940; // CPM 20.20
		case GEIGER_TUBE_SBM20M:	return 0.013333; // CPM 9
		case GEIGER_TUBE_SI22G: 	return 0.001714; // CPM 70
		case GEIGER_TUBE_STS5: 		return 0.006666; // CPM 18
		case GEIGER_TUBE_SI3BG: 	return 0.631578; // CPM 0.19
		case GEIGER_TUBE_SBM21: 	return 0.048000; // CPM 2.5
		case GEIGER_TUBE_SBT9: 		return 0.010900; // CPM 11
		case GEIGER_TUBE_SI1G:		return 0.006000; // CPM 20
		case GEIGER_TUBE_SI8B:		return 0.001108; // 
		case GEIGER_TUBE_SBT10A:	return 0.001105; // 
		case GEIGER_TUBE_J305:		return 0.008120;
		case GEIGER_TUBE_M4011:		return 0.006623; 
		default: return 0;
	}
}

// dose equivalent linear approximative conversion from CPM
float aux_CPM2uSVh(uint8_t tube, uint32_t cpm) {
	return aux_detectorFactor(tube) * cpm;
}
