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

#include <stddef.h>
#include <inttypes.h>
#include <stdio.h>
#include "xxd.h"
#include "rwsafe.h"

static void print_cropped(uint64_t v, size_t chunk, size_t cropped)
{
	size_t limit = chunk < cropped ? chunk : cropped;

	for (int j = (int)limit - 1; j >= 0; --j)
		printf("%02x", (uint8_t)(v >> (8 * j)));
}

static void print_full(uint64_t v, size_t chunk)
{
	switch (chunk) {
	case 1:
		printf("%02x", (uint8_t)v);
		break;
	case 2:
		printf("%04x", (uint16_t)v);
		break;
	case 4:
		printf("%08" PRIx32, (uint32_t)v);
		break;
	case 8:
		printf("%016" PRIx64, v);
		break;
	}
}

static int xxd_puts_cropped(const void *data, size_t offset, size_t cropped, size_t chunk)
{
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
	for (size_t j = 2 * (chunk - cropped); j; --j)
		printf(" ");
#endif

	uint64_t v;
	struct ma_safe_error error =
		mem_access_safe(&v, (uint8_t const *)data + offset * chunk, chunk);

	if (error.mcause != 0) {
		dump_ma_safe_error(&error);
		return 1;
	}

	print_cropped(v, chunk, cropped);

#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
	for (size_t j = 2 * (chunk - cropped); j; --j)
		printf(" ");
#endif
	return 0;
}

static int xxd_puts_data(const void *data, size_t len, size_t cols, size_t chunk)
{
	size_t cropped_in_data = len % chunk;
	size_t cropped_in_line = cols % chunk;
	size_t elemcount_in_data = len / chunk + (cropped_in_data ? 1 : 0);
	size_t elemcount_in_line = cols / chunk + (cropped_in_line ? 1 : 0);

	for (size_t i = 0; i < elemcount_in_line; ++i) {
		if (i < elemcount_in_data) {
			int cropped_and_last_in_line = cropped_in_line &&
				(i == elemcount_in_line - 1);
			int cropped_and_last_in_data = cropped_in_data &&
				(i == elemcount_in_data - 1);
			if (cropped_and_last_in_line && cropped_and_last_in_data) {
				/* put the cropped data for the last element in the line and data */
				if (xxd_puts_cropped(data, i,
						     cropped_in_line < cropped_in_data ?
						     cropped_in_line : cropped_in_data,
						     chunk))
					return 1;
			} else if (cropped_and_last_in_line) {
				/* put the cropped data for the last element in the line */
				if (xxd_puts_cropped(data, i, cropped_in_line, chunk))
					return 1;
			} else if (cropped_and_last_in_data) {
				/* put the cropped data for the last element in the data */
				if (xxd_puts_cropped(data, i, cropped_in_data, chunk))
					return 1;
			} else {
				/* put the full element */
				uint64_t v;
				struct ma_safe_error error =
					mem_access_safe(&v, (uint8_t const *)data +
						i * chunk, chunk);
				if (error.mcause != 0) {
					dump_ma_safe_error(&error);
					return 1;
				}
				print_full(v, chunk);
			}
		} else {
			/* there are no elements in the data, put spaces */
			for (size_t j = 2 * chunk; j; --j)
				printf(" ");
		}
		/* put the group element separator */
		printf(" ");
	}
	return 0;
}

static int xxd_puts_text(const void *data, size_t len, size_t cols)
{
	printf("|");
	for (size_t i = 0; i < cols; ++i) {
		if (i < len) {
			uint8_t ch;

			struct ma_safe_error error =
				mem_access_safe(&ch, (uint8_t const *)data + i, 1);
			if (error.mcause != 0) {
				dump_ma_safe_error(&error);
				return 1;
			}

			if (ch >= ' ' && ch < '\x7f')
				printf("%c", ch);
			else
				printf(".");
		} else {
			printf(" ");
		}
	}
	printf("|");
	return 0;
}

static void xxd_puts_addr(const void *data)
{
	printf("%p: ", data);
}

/*
 * Print a hex dump of a given memory address
 * <data>  - start address to get data for printing
 * <len>   - stop after printing <len> octets
 * <cols>  - format <cols> octets per line
 * <chunk> - read by <chunk> bytes and separate the output of every
 *           <chunk> bytes (two hex characters each) by a whitespace
 */
int xxd(const void *data, size_t len, size_t cols, size_t chunk)
{
	if (cols == 0)
		return 1;
	if (chunk != 1 && chunk != 2 && chunk != 4 && chunk != 8)
		return 1;
	for (; len; len -= cols, data = (const uint8_t *)data + cols) {
		xxd_puts_addr(data);
		if (xxd_puts_data(data, len, cols, chunk))
			return 1;
		if (xxd_puts_text(data, len, cols))
			return 1;
		printf("\n");
		if (len <= cols)
			break;
	}
	return 0;
}
