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

#include <stdio.h>
#include <inttypes.h>

int mem_test(uintptr_t addr, size_t size)
{
	uintptr_t *beg = (uintptr_t *)addr;
	uintptr_t *end = (uintptr_t *)(addr + size);
	uintptr_t val;
	uintptr_t expected;
	volatile uintptr_t *p;

	/* Direct address test */
	for (p = beg; p < end; ++p)
		*p = (uintptr_t)p;
	for (p = beg; p < end; ++p) {
		val = *p;
		expected = (uintptr_t)p;
		if (val != expected) {
			printf("*FAIL* %#" PRIxPTR ": read %#" PRIxPTR
			       " != expected %#" PRIxPTR "\n",
			       (uintptr_t)p, val, expected);
			return 1;
		}
	}

	/* Inverted address test */
	for (p = beg; p < end; ++p)
		*p = ~(uintptr_t)p;
	for (p = beg; p < end; ++p) {
		val = *p;
		expected = ~(uintptr_t)p;
		if (val != expected) {
			printf("*FAIL* %#" PRIxPTR ": read %#" PRIxPTR
			       " != expected %#" PRIxPTR "\n",
			       (uintptr_t)p, val, expected);
			return 1;
		}
	}

	return 0;
}
