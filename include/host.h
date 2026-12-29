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


#ifndef _HOST_H_
#define _HOST_H_

#include "semihosting.h"

/**
 * @brief Loads a file from the host system into memory.
 *
 * This function opens the specified file, reads its contents into the specified memory address,
 * and performs safety checks to ensure the operation is valid. It verifies that the target
 * address range is accessible and that the file does not overlap with the miniboot code.
 *
 * @param path[in] Path to the file to load.
 * @param addr[in] Target memory address where the file contents will be loaded.
 * @return struct semihost_retcode See struct semihost_retcode for details.
 */
struct semihost_retcode host_load_file(const char *path, uintptr_t addr);

#if defined(SEMIHOSTING_EN) && defined(SEMIHOSTING_PRINT_EN)
/**
 * @brief Prints a formatted string to the debug channel.
 *
 * This function formats a string using printf-style formatting and writes it to the debug
 * channel using semihosting. The output is limited to DEBUG_PRINT_SIZE characters.
 *
 * @param fmt[in] Printf-style format string.
 * @param ...     Variable arguments for the format string.
 */
void host_print(const char *fmt, ...);

/**
 * @brief va_list version of host_print().
 *
 * @param fmt[in] Printf-style format string
 * @param va[in]  Variable argument list associated with @p fmt.
 */
void host_vprint(const char *fmt, va_list va);
#else
#define host_print(fmt, ...)
#define host_vprint(fmt, va)
#endif

#endif /* _HOST_H_ */
