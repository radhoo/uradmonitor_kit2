/**
 *  File:           misc.h
 *  Version:        1.0
 *  Date:           2026
 *  License:        Apache License 2.0
 *  Copyright:
 *    (C) 2009 - 2014 Radu Motisan, radu.motisan@gmail.com
 *    (C) 2014 - 2026 MAGNASCI SRL, www.magnasci.com
 *
 *  Description:    Miscellaneous helper routines for the uRADMonitor
 *                  KIT2: byte packing, fixed-point encoding, CRC
 *                  checksums, string/JSON parsing and IPv4 handling.
 *                  Part of the uRADMonitor KIT2 open source project.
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

#define MIN(x,y) (x<y)?x:y

uint16_t copyBytes(void *dst, uint16_t dst_size, uint16_t dst_offset, void *src, uint8_t src_bytes);

uint16_t di(double val);
double id(uint16_t val);

uint16_t coordToInt16(double latlong, uint16_t multiplier);

uint8_t crc8(const uint8_t *buffer, uint8_t length);

uint32_t crc32(uint8_t *buffer, uint16_t length, uint32_t seed = 0xFFFFFFFFUL);

bool find(char *response,  char *key,  char *startwith,  char *stopwith, char *value, uint8_t size) ;

bool jsonKeyFind(char *response, const char *key, const char *delimiter, char *value,  uint8_t size, uint8_t offset = 2);

uint32_t hex2int(char *hex);


bool ipv4_parse (  char * string, uint8_t ip[4]);