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

#ifndef _SEMIHOSTING_H_
#define _SEMIHOSTING_H_

#include <stdint.h>
#include <stddef.h>

/**
 * @defgroup semihosting_status Semihosting Status Codes
 * @brief Status codes returned by semihosting internal operations.
 */
#define SEMIHOST_OK       0  /* Success return code */
#define SEMIHOST_EINVAL   -1 /* Invalid input parameter error */
#define SEMIHOST_ENOCON   -2 /* No connection to debugger error */
#define SEMIHOST_EBADADDR -3 /* Invalid address */

/**
 * @brief Describes return code of semihosting operation.
 *
 * This structure contains both the internal status code from the miniboot API
 * and the external status code returned by the debugger after a semihosting call.
 */
struct semihost_retcode {
	int internal;  /* Internal status code from miniboot API */
	int external;  /* External status code returned by debugger */
};

/**
 * @brief File opening modes for semihosting operations.
 *
 * These modes correspond to standard C file opening modes and are used
 * with semihost_open() function to specify how a file should be accessed.
 */
enum open_mode {
	SEMIHOST_OPEN_R,           /* Open for reading */
	SEMIHOST_OPEN_R_B,         /* Open for reading in binary mode */
	SEMIHOST_OPEN_R_PLUS,      /* Open for reading and writing */
	SEMIHOST_OPEN_R_PLUS_B,    /* Open for reading and writing in binary mode */
	SEMIHOST_OPEN_W,           /* Open for writing (create/truncate) */
	SEMIHOST_OPEN_W_B,         /* Open for writing in binary mode */
	SEMIHOST_OPEN_W_PLUS,      /* Open for reading and writing (create/truncate) */
	SEMIHOST_OPEN_W_PLUS_B,    /* Open for reading and writing in binary mode */
	SEMIHOST_OPEN_A,           /* Open for appending (create if not exists) */
	SEMIHOST_OPEN_A_B,         /* Open for appending in binary mode */
	SEMIHOST_OPEN_A_PLUS,      /* Open for reading and appending (create) */
	SEMIHOST_OPEN_A_PLUS_B     /* Open for reading and appending in binary mode */
};

/**
 * @brief Writes a null-terminated string to the debug channel.
 *
 * This function writes the specified null-terminated string to the debug channel.
 *
 * @param s[in] Pointer to null-terminated string to write.
 * @return struct semihost_retcode See struct semihost_retcode for details.
 *                                 External retcode is corrupted, treat as garbage.
 */
struct semihost_retcode semihost_write0(const char *s);

/**
 * @brief Opens a file on the host system.
 *
 * The file path is specified either as relative to the current directory of the host process,
 * or absolute, using the path conventions of the host operating system.
 *
 * @param path[in] A pointer to a null-terminated string containing a file path on the host system.
 * @param mode[in] File opening mode (one of the enum open_mode values).
 * @return struct semihost_retcode See struct semihost_retcode for details.
 *                                 Possible external retcode values:
 *                                 - A nonzero file handle if the semihosting call is successful;
 *                                 - (–1) otherwise. Use semihost_errno() to get value of the C
 *                                   library errno variable.
 */
struct semihost_retcode semihost_open(const char *path, enum open_mode mode);

/**
 * @brief Reads the contents of a file into a buffer.
 *
 * The file position is at the start of the file when it is opened, and is lost when the file is
 * closed. Perform the file operation as a single action whenever possible. For example, do not
 * split a read of 16KB into four 4KB chunks unless there is no alternative.
 *
 * @param fd[in]  Contains a handle for a file previously opened with semihost_open().
 * @param buf[in] Address of a buffer to store the read data.
 * @param len[in] Contains the number of bytes to read from the file into the buffer.
 * @return struct semihost_retcode See struct semihost_retcode for details.
 *                                 External retcode contains the number of bytes not filled in
 *                                 the buffer (buffer_length - bytes_read) as follows:
 *                                 - (0) - the entire buffer was successfully filled;
 *                                 - the same as @param len - no bytes were read (EOF can be
 *                                   assumed);
 *                                 - value smaller than @param len - the read succeeded but the
 *                                   buffer was only partly filled.
 */
struct semihost_retcode semihost_read(int fd, uintptr_t buf, size_t len);

/**
 * @brief Returns the length of a specified file.
 *
 * @param fd[in] A handle for a previously opened, seekable file object.
 * @return struct semihost_retcode See struct semihost_retcode for details.
 *                                 Possible external retcode values:
 *                                 - The current length of the file object, if the semihosting
 *                                   call is successful;
 *                                 - (–1) if an error occurs.
 */
struct semihost_retcode semihost_flen(int fd);

/**
 * @brief Closes a file on the host system.
 *
 * @param fd[in] Contains a handle for a file opened with semihost_open().
 * @return struct semihost_retcode See struct semihost_retcode for details.
 *                                 Possible external retcode values:
 *                                 - (0) if the semihosting call is successful;
 *                                 - (–1) otherwise.
 */
struct semihost_retcode semihost_close(int fd);

/**
 * @brief Returns the value of the C library errno variable associated with the
 * semihosting implementation.
 *
 * Whether errno is set or not, and to what value, is entirely host-specific.
 *
 * @return struct semihost_retcode See struct semihost_retcode for details.
 *                                 External retcode contains the value of the C
 *                                 library errno variable.
 */
struct semihost_retcode semihost_errno(void);

/**
 * @brief Seeks to a specified position in a file using an offset specified from the
 * start of the file.
 *
 * The file is assumed to be a byte array and the offset is given in bytes.
 *
 * @param fd[in]  Contains a handle for a file previously opened with semihost_open().
 * @param pos[in] Specifies the offset from the start of the file where the seek should occur.
 * @return struct semihost_retcode See struct semihost_retcode for details.
 *                                 Possible external retcode values:
 *                                 - (0) if the request is successful;
 *                                 - A negative value if the request is not successful.
 *                                   Use semihost_errno() to read the value of the host errno
 *                                   variable describing the error.
 */
struct semihost_retcode semihost_seek(int fd, uintptr_t pos);

/**
 * @brief Writes the contents of a buffer to a specified file.
 *
 * @param fd[in]  Contains a handle for a file opened with semihost_open().
 * @param buf[in] Address of a buffer containing data to write.
 * @param len[in] Contains the number of bytes to write from the buffer to the file.
 * @return struct semihost_retcode See struct semihost_retcode for details.
 *                                 Possible external retcode values:
 *                                 - (0) if the call is successful;
 *                                 - The number of bytes that are not written, if there
 *                                   is an error.
 */
struct semihost_retcode semihost_write(int fd, uintptr_t buf, size_t len);

#endif /* _SEMIHOSTING_H_ */
