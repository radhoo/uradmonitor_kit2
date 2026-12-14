/**
 *  File:           detectors.h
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

#pragma once

#include <stdint.h>

// define Radiation DETECTORS
#define GEIGER_TUBE_UNKNOWN 	0x0
#define GEIGER_TUBE_SBM20 		0x1
#define GEIGER_TUBE_SI29BG 		0x2
#define GEIGER_TUBE_SBM19 		0x3
#define GEIGER_TUBE_LND712 		0x4
#define GEIGER_TUBE_SBM20M 		0x5
#define GEIGER_TUBE_SI22G 		0x6
#define GEIGER_TUBE_STS5 		0x7
#define GEIGER_TUBE_SI3BG 		0x8
#define GEIGER_TUBE_SBM21 		0x9
#define GEIGER_TUBE_SBT9 		0xA
#define GEIGER_TUBE_SI1G 		0xB
#define GEIGER_TUBE_SI8B 		0xC
#define GEIGER_TUBE_SBT10A 		0xD
#define GEIGER_TUBE_J305 		0xE
#define GEIGER_TUBE_M4011		0xF

const char *aux_detectorName(uint8_t param);
float aux_detectorFactor(uint8_t param);
// dose equivalent linear approximative conversion from CPM
float aux_CPM2uSVh(uint8_t tube, uint32_t cpm);

