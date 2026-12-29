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

#include <stdio.h>
#include "host.h"
#include "rwsafe.h"
#include "log.h"


#define DEBUG_PRINT_SIZE 256  /* Maximum size of debug print buffer in bytes. */

/**
 * @brief Macro for trying a semihosting operation with error handling.
 *
 * This macro executes a semihosting expression and checks for errors. If an error occurs,
 * it logs an error message and jumps to the specified exit label.
 *
 * @param retvar[out] Variable to store the return code from the expression.
 * @param expr[in]    Semihosting expression to execute.
 * @param exit[in]    Label to jump to if an error occurs.
 */
#define HOST_TRY(retvar, expr, exit)                               \
	do {                                                       \
		(retvar) = (expr);                                 \
		if (host_iserror(&(retvar))) {                     \
			log_err("Failed to complete %s\n", #expr); \
			goto exit;                                 \
		}                                                  \
	} while (0)


/**
 * @brief Checks if a semihosting return code indicates an error.
 *
 * This function examines both the internal and external status codes in a
 * semihosting return code structure. If either indicates an error, it logs an
 * appropriate error message and returns 1. If both indicate success, it returns 0.
 *
 * @param retcode[in] Pointer to the semihosting return code structure to check.
 * @return int 1 if an error occurred, 0 if the operation was successful.
 */
static inline int host_iserror(struct semihost_retcode *retcode)
{
	if (retcode->internal != SEMIHOST_OK) {
		log_err("Failed to invoke semihosting operation! Retcode = %d\n",
			retcode->internal);
		return 1;
	}

	if (retcode->external < 0) {
		*retcode = semihost_errno();
		log_err("Semihosting operation returned error! Errno = %d\n",
			retcode->external);
		return 1;
	}

	return 0;
}

struct semihost_retcode host_load_file(const char *path, uintptr_t addr)
{
	int fd = -1;
	size_t fsize;
	struct semihost_retcode retcode = {0};
	struct ma_safe_error error;
	uint8_t test_access;
	uintptr_t end_addr;

	log("\nLoading file %s to addr %#lx\n", path, addr);

	HOST_TRY(retcode, semihost_open(path, SEMIHOST_OPEN_R_B), out);
	fd = retcode.external;

	HOST_TRY(retcode, semihost_flen(fd), out);
	fsize = retcode.external;
	log("File size is %lu B\n", fsize);

	/* Now that we know the file size, verify that entire address range is accessible */
	end_addr = addr + fsize - 1;

	retcode.internal = SEMIHOST_EBADADDR;

	/* Check start address accessibility */
	error = mem_access_safe(&test_access, (uint8_t const *)addr, 1);
	if (error.mcause != 0) {
		log_err("Cannot load file. Start address (%#lx) is not accessible\n", addr);
		dump_ma_safe_error(&error);
		goto out;
	}

	/* Check end address accessibility */
	error = mem_access_safe(&test_access, (uint8_t const *)end_addr, 1);
	if (error.mcause != 0) {
		log_err("Cannot load file. Address range (%#lx - %#lx) is not "
			"fully accessible\n", addr, end_addr);
		dump_ma_safe_error(&error);
		goto out;
	}

	HOST_TRY(retcode, semihost_read(fd, addr, fsize), out);

	log_info("File is loaded\n");

out:
	if (fd > 0)
		semihost_close(fd);

	return retcode;
}

#ifdef SEMIHOSTING_PRINT_EN
void host_vprint(const char *fmt, va_list va)
{
	char buf[DEBUG_PRINT_SIZE];
	vsnprintf(buf, sizeof(buf), fmt, va);
	semihost_write0(buf);
}

void host_print(const char *fmt, ...)
{
	va_list va;

	va_start(va, fmt);
	host_vprint(fmt, va);
	va_end(va);

}
#endif /* SEMIHOSTING_PRINT_EN */

#endif /* SEMIHOSTING_EN */
