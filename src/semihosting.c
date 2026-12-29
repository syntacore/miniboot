/*
 * Copyright (C) 2026, Syntacore Ltd.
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


#ifdef SEMIHOSTING_EN

#include "semihosting.h"
#include "arch.h"
#include <string.h>

/**
 * @defgroup semihosting_opcodes Semihosting Instruction Opcodes
 * @brief RISC-V semihosting instruction opcodes used to distinguish semihosting
 *        EBREAK from debugger-inserted EBREAK.
 */
#define SEMIHOST_SLLI_OPCODE   0x01f01013  /* slli x0, x0, 0x1f - First instruction */
#define SEMIHOST_EBREAK_OPCODE 0x00100073  /* ebreak - Triggers debugger */
#define SEMIHOST_SRAI_OPCODE   0x40705013  /* srai x0, x0, 7 - Third instruction */
#define SEMIHOST_INSTR_LEN 4               /* Length of each instruction in bytes */

/**
 * @defgroup semihosting_ops Semihosting Operation Numbers
 * @brief Semihosting operation numbers used to specify the type of operation
 *        to perform on the host system.
 */
#define SYS_OPEN   0x01  /* Opens a file on the host system */
#define SYS_CLOSE  0x02  /* Closes a file on the host system */
#define SYS_WRITE0 0x04  /* Writes a null-terminated string to the debug channel */
#define SYS_WRITE  0x05  /* Writes the contents of a buffer to a specified file */
#define SYS_READ   0x06  /* Reads the contents of a file into a buffer */
#define SYS_SEEK   0x0A  /* Seeks to a specified position in a file */
#define SYS_FLEN   0x0C  /* Returns the length of a specified file */
#define SYS_ERRNO  0x13  /* Returns the value of the C library errno variable */


/**
 * @brief Trap handler for semihosting operations when debugger is not connected.
 *
 * If the core enters this handler when a semihosting operation is invoked, then
 * something went wrong. Either ebreakm = 0 or the debugger is disconnected. This
 * handler sets the return code to SEMIHOST_ENOCON and returns to the caller.
 */
asm (
	".section .text\n\t"
	".align 2\n\t"
	".local semihost_trap_handler\n\t"
	"semihost_trap_handler:\n\t"
	"csrr t0, mepc\n\t"
	"addi t0, t0, " STRINGIFY(SEMIHOST_INSTR_LEN) "\n\t"
	"csrw mepc, t0\n\t"
	"li   a2, " STRINGIFY(SEMIHOST_ENOCON) "\n\t"
	"mret\n\t"
);

void semihost_trap_handler(void);

/**
 * @brief Executes a semihosting operation using the RISC-V semihosting instruction
 *        sequence.
 *
 * RISC-V semihosting uses a special sequence of instructions to distinguish a
 * semihosting EBREAK from a debugger inserted EBREAK. Instructions must be
 * 32-bit wide.
 *
 * The OPERATION NUMBER is specified in the a0 register, and the PARAMETER is
 * specified in the a1 register, whereas the RETURN VALUE is available in the a0
 * register. All registers and data block fields are XLEN wide.
 *
 * This function temporarily disables interrupts and sets up a trap handler to
 * handle cases where the debugger is not connected or semihosting is not properly
 * configured.
 *
 * @param op_num[in] The semihosting operation number (e.g., SYS_OPEN, SYS_READ,
 *                   etc.).
 * @param param[in]  The parameter for the semihosting operation (typically a
 *                   pointer to an argument block).
 * @return struct semihost_retcode See struct semihost_retcode for details.
 */
static struct semihost_retcode semihost_sequence(uintptr_t op_num, uintptr_t param)
{
	struct semihost_retcode retcode = {0};

	uintptr_t mstatus_old = swap_csr(mstatus, 0);
	uintptr_t mie_old     = swap_csr(mie, 0);
	uintptr_t mtvec_old   = swap_csr(mtvec, (uintptr_t)semihost_trap_handler);

	register uintptr_t a0 asm("a0") = op_num;
	register uintptr_t a1 asm("a1") = param;
	register uintptr_t a2 asm("a2") = SEMIHOST_OK;

	asm volatile (
		".4byte " STRINGIFY(SEMIHOST_SLLI_OPCODE) "\n\t"
		".4byte " STRINGIFY(SEMIHOST_EBREAK_OPCODE) "\n\t"
		".4byte " STRINGIFY(SEMIHOST_SRAI_OPCODE) "\n\t"
		: "+r"(a0), "+r"(a2)
		: "r"(a1)
		: "memory"
	);

	write_csr(mtvec, mtvec_old);
	write_csr(mie, mie_old);
	write_csr(mstatus, mstatus_old);

	retcode.internal = a2;
	retcode.external = a0;

	return retcode;
}

/**
 * @brief Executes a semihosting operation with a single parameter.
 *
 * This function wraps semihost_sequence() for operations that require a single
 * argument. The argument is passed by reference to comply with the semihosting
 * calling convention.
 *
 * @param op_num[in] The semihosting operation number.
 * @param arg1[in]   The first argument for the semihosting operation.
 * @return struct semihost_retcode See struct semihost_retcode for details.
 */
static struct semihost_retcode semihost_param1(uintptr_t op_num, uintptr_t arg1)
{
	return semihost_sequence(op_num, (uintptr_t)&arg1);
}

/**
 * @brief Executes a semihosting operation with two parameters.
 *
 * This function wraps semihost_sequence() for operations that require two arguments.
 * The arguments are packed into a structure and passed by reference to comply with
 * the semihosting calling convention.
 *
 * @param op_num[in] The semihosting operation number.
 * @param arg1[in]   The first argument for the semihosting operation.
 * @param arg2[in]   The second argument for the semihosting operation.
 * @return struct semihost_retcode See struct semihost_retcode for details.
 */
static struct semihost_retcode semihost_param2(uintptr_t op_num, uintptr_t arg1, uintptr_t arg2)
{
	struct {
		uintptr_t field1;
		uintptr_t field2;
	} arg_block = {
		.field1 = arg1,
		.field2 = arg2
	};

	return semihost_sequence(op_num, (uintptr_t)&arg_block);
}

/**
 * @brief Executes a semihosting operation with three parameters.
 *
 * This function wraps semihost_sequence() for operations that require three arguments.
 * The arguments are packed into a structure and passed by reference to comply with
 * the semihosting calling convention.
 *
 * @param op_num[in] The semihosting operation number.
 * @param arg1[in]   The first argument for the semihosting operation.
 * @param arg2[in]   The second argument for the semihosting operation.
 * @param arg3[in]   The third argument for the semihosting operation.
 * @return struct semihost_retcode See struct semihost_retcode for details.
 */
static struct semihost_retcode semihost_param3(uintptr_t op_num, uintptr_t arg1, uintptr_t arg2,
					       uintptr_t arg3)
{
	struct {
		uintptr_t field1;
		uintptr_t field2;
		uintptr_t field3;
	} arg_block = {
		.field1 = arg1,
		.field2 = arg2,
		.field3 = arg3
	};

	return semihost_sequence(op_num, (uintptr_t)&arg_block);
}


struct semihost_retcode semihost_open(const char *path, enum open_mode mode)
{
	struct semihost_retcode retcode = { .internal = SEMIHOST_EINVAL, .external = 0 };
	size_t len;

	if (!path)
		return retcode;

	len = strlen(path);
	if (!len)
		return retcode;

	return semihost_param3(SYS_OPEN, (uintptr_t)path, (uintptr_t)mode, (uintptr_t)len);
}

struct semihost_retcode semihost_read(int fd, uintptr_t buf, size_t len)
{
	struct semihost_retcode retcode = { .internal = SEMIHOST_EINVAL, .external = 0 };

	if (fd < 0 || !len)
		return retcode;

	return semihost_param3(SYS_READ, (uintptr_t)fd, buf, (uintptr_t)len);
}

struct semihost_retcode semihost_flen(int fd)
{
	struct semihost_retcode retcode = { .internal = SEMIHOST_EINVAL, .external = 0 };

	if (fd < 0)
		return retcode;

	return semihost_param1(SYS_FLEN, fd);
}

struct semihost_retcode semihost_close(int fd)
{
	struct semihost_retcode retcode = { .internal = SEMIHOST_EINVAL, .external = 0 };

	if (fd < 0)
		return retcode;

	return semihost_param1(SYS_CLOSE, fd);
}

struct semihost_retcode semihost_write0(const char *s)
{
	struct semihost_retcode retcode = { .internal = SEMIHOST_EINVAL, .external = 0 };

	if (!s)
		return retcode;

	return semihost_sequence(SYS_WRITE0, (uintptr_t)s);
}

struct semihost_retcode semihost_errno(void)
{
	return semihost_sequence(SYS_ERRNO, 0);
}

struct semihost_retcode semihost_seek(int fd, uintptr_t pos)
{
	struct semihost_retcode retcode = { .internal = SEMIHOST_EINVAL, .external = 0 };

	if (fd < 0)
		return retcode;

	return semihost_param2(SYS_SEEK, fd, pos);
}

struct semihost_retcode semihost_write(int fd, uintptr_t buf, size_t len)
{
	struct semihost_retcode retcode = { .internal = SEMIHOST_EINVAL, .external = 0 };

	if (!fd || !len)
		return retcode;

	return semihost_param3(SYS_WRITE, fd, buf, (uintptr_t)len);
}

#endif /* SEMIHOSTING_EN */
