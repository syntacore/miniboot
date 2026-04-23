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
#include <stdint.h>
#include "rwsafe.h"
#include "memmodify.h"

/*
 * Write value to memory starting at specified address with given chunk
 * bytes. The write process is repeated specified count with incrementing
 * address after each write to chunk bytes.
 */
int mem_modify(void *addr, size_t chunk, uint64_t value, size_t count)
{
	for (size_t i = 0; i < count; ++i) {
		struct ma_safe_error error =
			mem_access_safe((uint8_t *)addr + i * chunk, &value, chunk);
		if (error.mcause != 0) {
			dump_ma_safe_error(&error);
			return 1;
		}
	}
	return 0;
}
