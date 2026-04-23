/*
 * Copyright (C) 2025, Syntacore Ltd.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *     http://www.apache.org/licenses/LICENSE-2.0
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#ifndef _CRC_H_
#define _CRC_H_

/*
 * CRC routines
 */

#include <stdint.h>

/*
 * Name  : CRC-16 CCITT
 * Poly  : 0x1021    x^16 + x^12 + x^5 + 1
 * Init  : 0xFFFF
 * Revert: false
 * XorOut: 0x0000
 * Check : 0x29B1 ("123456789")
 * MaxLen: 4095 bytes (32767 bit)
 */
static inline uint16_t crc16_ccitt_update(uint16_t crc, uint8_t data)
{
	int i;

	crc ^= (uint16_t)data << 8;
#if 1
	for (i = 0; i < 8; i++) {
		if (crc & 0x8000)
			crc = (crc << 1) ^ 0x1021;
		else
			crc <<= 1;
	}
#else
	for (i = 0; i < 8; ++i) {
		uint32_t tmp = (uint32_t)crc << 1;
		uint16_t sgn = ~((uint16_t)(tmp >> 16) - 1) & 0x1021;

		crc = (tmp & 0xffff) ^ sgn;
	}
#endif

	return crc;
}

#endif /* _CRC_H_ */
