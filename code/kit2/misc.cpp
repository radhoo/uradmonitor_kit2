/**
 *  File:           misc.cpp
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

#include "misc.h"
#include <string.h>
#include <math.h>
#include <ctype.h>

/**
 * copyBytes
 * Copies src_bytes from src into dst at dst_offset, reversing byte
 * order in the process — the most significant source byte lands first
 * (big-endian packing into the destination buffer). This is how
 * multi-byte fields are serialized into the payload in a fixed,
 * platform-independent order regardless of the host's endianness.
 *
 * Guards against overflow: if dst/src_bytes are invalid or the write
 * would exceed dst_size, nothing is copied and the original offset is
 * returned. If src is NULL, src_bytes zero bytes are written instead
 * (used to reserve/zero-fill a field).
 *
 * Returns the new offset (dst_offset + src_bytes on success), so calls
 * can be chained to pack consecutive fields.
 */
uint16_t copyBytes(void *dst, uint16_t dst_size, uint16_t dst_offset, void *src, uint8_t src_bytes) {
  if (!dst || !src_bytes || dst_size < dst_offset + src_bytes) return dst_offset;

  for (int i=0; i< src_bytes;i++)
    ((uint8_t *)dst)[dst_offset + i] = !src? 0 : ((uint8_t *)src)[src_bytes - i - 1]; // either 0 if empty source or most significant bytes go first
  return dst_offset + src_bytes;
}

/**
 * di  (double -> int, fixed-point encode)
 * Packs a real value into a 16-bit fixed-point field: bit 15 is the
 * sign, bits 0..14 hold the magnitude scaled so the value is stored
 * with 2 decimals (i.e. the stored integer is value*100). Usable range
 * is roughly -327.00 .. +327.00; out-of-range inputs return 0.
 *
 * The intermediate scaling multiplies by 1000 and divides by 10 rather
 * than multiplying by 100 directly — this compensates for floating
 * point rounding so values like 25.00 don't get truncated to 24.99.
 * Inverse of id().
 */
uint16_t di(double val) {
  uint16_t res = 0;
  uint16_t mask = 1<<15;
  if (val > 327 || val < -327) return res;
  if (val < 0) {
    val *= -1000;
    res = val / 10; // fix double approximation issue
    res |= mask;
  } else {
    val *= 1000;
    res = val / 10; // fix double approximation issue
  }
  return res;
}

/**
 * id  (int -> double, fixed-point decode)
 * Reverses di(): reads bit 15 as the sign, treats the low 15 bits as
 * an integer scaled by 100, and returns the real value with its 2
 * decimals restored. Inverse of di().
 */
double id(uint16_t val) {
  double res = 0;
  uint16_t mask = 1<<15;
  // check negative number
  if (val & mask) {
    val &= ~mask; // remove sign bit
    res = val;
    res = -res;
  } else {
    res = val;
  }
  res /= 100.0; // restore the 2 decimals
  return res;
}

/**
 * coordToInt16
 * Encodes a latitude or longitude into 16 bits: the absolute value is
 * scaled by 'multiplier' and truncated to the low 16 bits, with bit 15
 * (0x8000) set to mark a negative coordinate (south / west). This is a
 * compact, lossy encoding used to fit a coordinate into the payload;
 * the multiplier sets the retained precision and the caller must decode
 * with the same convention.
 *
 * Note: because only 16 bits are kept, the sign bit (0x8000) shares
 * space with the magnitude — the multiplier must be chosen so the
 * scaled magnitude stays within 15 bits to avoid collision.
 */
uint16_t coordToInt16(double latlong, uint16_t multiplier) {
  uint32_t res = fabs(latlong) * multiplier;
  if (latlong < 0) res |= 0x8000;
  return res & 0xFFFF;
}

/**
 * crc8  (CRC-8/MAXIM, Dallas/Maxim 1-Wire polynomial)
 * Computes an 8-bit checksum over 'length' bytes using the reflected
 * polynomial 0x8C (0x31 reflected). Processes each byte LSB-first,
 * shifting right and XOR-ing the polynomial when the low bit is set.
 * The result is returned uncomplemented. Used for short integrity
 * checks where a full CRC32 would be overkill.
 */
uint8_t crc8(const uint8_t *buffer, uint8_t length) {
  uint8_t crc = 0x00;
  for (int i=0;i<length;i++) {
    crc = crc ^ *(buffer++);
    for (int j=0;j<8;j++) {
      if (crc & 1)
          crc = (crc >> 1) ^ 0x8C;
      else
          crc = crc >> 1;
    }
  }
  return crc; // not-complemented!
}

/**
 * crc32  (standard CRC-32, reflected 0xEDB88320 polynomial)
 * Computes a 32-bit checksum over 'length' bytes, seeded with 'seed'
 * and finalized by XOR with 0xFFFFFFFF, matching the common zlib/PKZIP
 * CRC-32. The seed lets a checksum be continued across chunks; note the
 * caveat below.
 *
 * Caveat (as noted in the original): CRC-32 relies on the accumulator
 * starting "full" (all bits set) so the first input bytes influence the
 * result. If 'seed' is passed as a small/zero value instead of the
 * usual 0xFFFFFFFF, the leading bytes of the buffer have little to no
 * effect on the checksum — pass 0xFFFFFFFF for a standard, robust CRC.
 */
uint32_t crc32(uint8_t *buffer, uint16_t length, uint32_t seed) {
  uint32_t crc = seed;
  uint16_t i, j;
  for (i=0; i<length; i++) {
        crc = crc ^ *(buffer++);
    for (j=0; j<8; j++) {
      if (crc & 1)
            crc = (crc>>1) ^ 0xEDB88320UL ;
      else
            crc = crc >>1 ;
        }
    }
  return crc ^ 0xFFFFFFFFUL;
}

/**
 * find
 * Extracts a delimited substring from 'response'. First locates 'key',
 * then — searching only after it — finds the opening delimiter
 * 'startwith' and the closing delimiter 'stopwith', and copies whatever
 * lies between them into 'value' (bounded by 'size', always
 * NUL-terminated). Returns true only if all three markers are found in
 * order; false otherwise. Used to pull fields out of textual server
 * or modem responses without a full parser.
 */
bool find(char *response,  char *key,  char *startwith,  char *stopwith, char *value, uint8_t size) {
  memset(value, 0, size);
  char *s1 = strstr(response, key);
  uint8_t len1 = strlen(key);
  if (s1 && len1) {
    char *s2 = strstr(s1 + len1, startwith);
    uint8_t len2 = strlen(startwith);
    if (s2) {
      char *s3 = strstr(s2 + len2, stopwith);
      if (s3) {
        strncpy(value, s2 + len2, MIN(s3 - s2 - len2, size - 1) );
        return true;
      }
    }
  }
  return false;
}

/**
 * jsonKeyFind
 * Lightweight key/value extractor for flat JSON-ish or AT-command text.
 * Finds 'key', skips 'offset' characters past it (to step over e.g. a
 * ":" or quote), then copies everything up to the next 'delimiter' into
 * 'value' (bounded by 'size', NUL-terminated). Returns true if the key
 * and a following delimiter are found.
 *
 * Examples it handles:
 *   {"success":"ok"}          key="success", offset skips ":\"", delim="\""
 *   +CIFSR:STAIP,"192.168.2.106"
 *
 * This is a minimal parser for constrained firmware — it does not
 * validate JSON structure, only locates one value by textual position.
 */
bool jsonKeyFind(char *response, const char *key, const char *delimiter, char *value,  uint8_t size, uint8_t offset) {
  memset(value, 0, size);

  char *s1 = strstr(response, key);
  uint8_t len = strlen(key);
  if (s1 && len) {
    char *s2 = strstr(s1 + len + offset, delimiter);
    if (s2) {
      memset(value,0, size);
      strncpy(value, s1 + len + offset, MIN(s2 - s1 - len - offset, size - 1) );
      return true;
    }
  }
  return false;
}

/**
 * hexdigit
 * Converts a single ASCII hex character ('0'-'9', 'a'-'f', 'A'-'F')
 * to its 0..15 numeric value. Returns 0 on any invalid character —
 * note this collides with a legitimate '0' input, so callers that need
 * to detect malformed input must validate separately.
 */
uint8_t hexdigit(uint8_t digit) {
  if (digit >= '0' && digit <= '9') return digit  - '0';
    else if (digit >= 'a' && digit <='f') return digit - ('a' - 10);
    else if (digit >= 'A' && digit <='F') return digit - ('A' - 10);
    else return 0; //error
}

/**
 * hex2int
 * Parses a NUL-terminated hex string into a 32-bit unsigned integer,
 * consuming up to 8 hex digits (more will overflow silently). Each
 * digit shifts the accumulator left by 4 bits and OR-s in the new
 * nibble. No "0x" prefix is expected; invalid characters decode as 0
 * via hexdigit().
 */
uint32_t hex2int(char *hex) {
    uint32_t val = 0;
     while (*hex) {
      // shift 4 to make space for new digit, and add the 4 bits of the new digit
      val = (val << 4) | (hexdigit(*hex++) & 0xF);
    }
    return val;
}

/**
 * ipv4_parse
 * Parses a dotted-decimal IPv4 string (e.g. "192.168.2.106") into a
 * 4-byte array. Walks the string character by character, accumulating
 * each octet and committing it on every '.'; rejects malformed input —
 * octets above 255 (overflow), missing octets ("127.0..1"), too many
 * or too few octets, and any non-digit/non-dot character. Returns 1 on
 * success with ip[0..3] filled, 0 on any error.
 *
 * (Original ERROR_IPV4_* codes are preserved as comments at each
 * failure point for reference, though the function collapses them all
 * to a 0 return.)
 */
bool ipv4_parse (  char * string, uint8_t ip[4]) {
    bool at_least_one_symbol = false;
    uint8_t symbol, string_index = 0, result_index = 0;
    uint16_t data = 0;
    while ( string_index < strlen(string) ) {
        symbol = string[string_index];
        if ( isdigit ( symbol ) != 0 ) {
            symbol -= '0';
            data   = data * 10 + symbol;
            if ( data > UINT8_MAX ) {
                // 127.0.0.256
                return 0;//ERROR_IPV4_DATA_OVERFLOW;
            }
            at_least_one_symbol = true;
        } else if ( symbol == '.' ) {
            if ( result_index < 3 ) {
                if ( at_least_one_symbol ) {
                    ip[result_index] = data;
                    data = 0;
                    result_index ++;
                    at_least_one_symbol = false;
                } else {
                    // 127.0..1
                    return 0;//ERROR_IPV4_NO_SYMBOL;
                }
            } else {
                // 127.0.0.1.2
                return 0;//ERROR_IPV4_INPUT_OVERFLOW;
            }
        } else {
            // 127.*
            return 0;//ERROR_IPV4_INVALID_SYMBOL;
        }
        string_index ++;
    }
    if ( result_index == 3 ) {
        if ( at_least_one_symbol ) {
            ip[result_index] = data;
            return 1; //success
        } else {
            // 127.0.0.
            return 0;//ERROR_IPV4_NOT_ENOUGH_INPUT;
        }
    } else {
        // result_index will be always less than 3
        // 127.0
        return 0;//ERROR_IPV4_NOT_ENOUGH_INPUT;
    }
}