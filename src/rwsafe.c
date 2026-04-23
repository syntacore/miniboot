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

#include "arch.h"
#include <stdio.h>
#include "stringify.h"
#include "rwsafe.h"

struct ma_safe_state {
	unsigned long mie;
	unsigned long mstatus;
	unsigned long mtvec;
};

#define MA_SIZE_8 "b"
#define MA_SIZE_16 "h"
#define MA_SIZE_32 "w"
#define MA_SIZE_64 "d"

#define trap_safe_ma(access_size, p_dst, p_src, p_error)		\
	do {								\
		struct ma_safe_state trap_safe_ma_state;		\
		asm volatile(						\
			"li %[mcause], 0\n\t"				\
			"li %[mepc], 0\n\t"				\
			"li %[mtval], 0\n\t"				\
									\
			"la %[mtvec], 1f\n\t"				\
			"csrrw %[mie], mie, zero\n\t"			\
			"csrrw %[mtvec], mtvec, %[mtvec]\n\t"		\
			"csrr  %[mstatus], mstatus\n\t"			\
									\
			"l" access_size " t0, 0(%[src])\n\t"		\
			"s" access_size " t0, 0(%[dst])\n\t"		\
			"j 2f\n\t"					\
									\
		".p2align " STRINGIFY(MTVEC_BASE_ADDR_P2ALIGN) "\n\t"	\
		"1:\n\t"						\
			"csrr %[mcause], mcause\n\t"			\
			"csrr %[mepc], mepc\n\t"			\
			"csrr %[mtval], mtval\n\t"			\
									\
		"2:\n\t"						\
			"csrw mtvec, %[mtvec]\n\t"			\
			"csrw mstatus, %[mstatus]\n\t"			\
			"csrw mie, %[mie]\n\t"				\
		:							\
			[mtvec] "=&r" (trap_safe_ma_state.mtvec),	\
			[mstatus] "=&r" (trap_safe_ma_state.mstatus),	\
			[mie] "=&r" (trap_safe_ma_state.mie),		\
									\
			[mcause] "=&r" ((p_error)->mcause),		\
			[mepc] "=&r" ((p_error)->mepc),			\
			[mtval] "=&r" ((p_error)->mtval)		\
		:							\
			[src] "r" ((p_src)),				\
			[dst] "r" ((p_dst))				\
		:							\
			"t0"						\
		);							\
	} while (0)

static struct ma_safe_error mem_access_safe_8(void *dst, void const *src)
{
	struct ma_safe_error error;

	trap_safe_ma(MA_SIZE_8, dst, src, &error);
	return error;
}

static struct ma_safe_error mem_access_safe_16(void *dst, void const *src)
{
	struct ma_safe_error error;

	trap_safe_ma(MA_SIZE_16, dst, src, &error);
	return error;
}

static struct ma_safe_error mem_access_safe_32(void *dst, void const *src)
{
	struct ma_safe_error error;

	trap_safe_ma(MA_SIZE_32, dst, src, &error);
	return error;
}

#if __riscv_xlen == 64
static struct ma_safe_error mem_access_safe_64(void *dst, void const *src)
{
	struct ma_safe_error error;

	trap_safe_ma(MA_SIZE_64, dst, src, &error);
	return error;
}
#endif

struct ma_safe_error mem_access_safe(void *dst, void const *src,
				     size_t access_size)
{
	struct ma_safe_error error = {};

	switch (access_size) {
	case 1:
		return mem_access_safe_8(dst, src);

	case 2:
		return mem_access_safe_16(dst, src);

	case 4:
		return mem_access_safe_32(dst, src);

	case 8:
#if __riscv_xlen == 64
		return mem_access_safe_64(dst, src);
#elif __riscv_xlen == 32
		error = mem_access_safe_32(dst, src);
		if (!error.mcause)
			error = mem_access_safe_32((char *)dst + 4, (char const *)src + 4);

		return error;
#else
#   error "Welcome to the XLEN=128 and add support yourself!"
#endif
	}

	return error;
}

void dump_ma_safe_error_(char const *where,
			 struct ma_safe_error const *error)
{
	printf("%s: failed to access memory at 0x%lx,\n"
		"mcause = %lu, mepc = 0x%lx\n",
		where, error->mtval, error->mcause, error->mepc);
}
