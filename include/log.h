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


#ifndef _LOG_H_
#define _LOG_H_

/**
 * @defgroup logging Logging Macros
 * @brief Macros for logging messages with different severity levels.
 */
#define LOG_INFO_PREFIX   "[INFO]: "   /* Prefix for informational log messages */
#define LOG_WARN_PREFIX   "[WARN]: "   /* Prefix for warning log messages */
#define LOG_ERR_PREFIX    "[ERR ]: "   /* Prefix for error log messages */
#define LOG_DBG_PREFIX    "[DBG ]: "   /* Prefix for debug log messages */


/**
 * @brief Regular logging macro.
 *
 * Logs a message without special prefix.
 */
#define log(fmt, ...) \
	log_write(LOG_COLOR_NONE, "", fmt,  ##__VA_ARGS__)

/**
 * @brief Information logging macro.
 *
 * Logs an informational message with the [INFO]: prefix.
 */
#define log_info(fmt, ...) \
	log_write(LOG_COLOR_GREEN, LOG_INFO_PREFIX, fmt, ##__VA_ARGS__)

/**
 * @brief Warning logging macro.
 *
 * Logs a warning message with the [WARN]: prefix.
 */
#define log_warn(fmt, ...) \
	log_write(LOG_COLOR_YELLOW, LOG_WARN_PREFIX, fmt, ##__VA_ARGS__)

/**
 * @brief Error logging macro.
 *
 * Logs an error message with the [ERR ]: prefix.
 */
#define log_err(fmt, ...) \
	log_write(LOG_COLOR_RED, LOG_ERR_PREFIX, fmt, ##__VA_ARGS__)

/**
 * @brief Debug logging macro.
 *
 * Logs a debug message with the [DBG ]: prefix.
 */
#define log_debug(fmt, ...) \
	log_write(LOG_COLOR_BLUE, LOG_DBG_PREFIX, fmt, ##__VA_ARGS__)


enum log_color {
	LOG_COLOR_NONE,
	LOG_COLOR_RED,
	LOG_COLOR_GREEN,
	LOG_COLOR_YELLOW,
	LOG_COLOR_BLUE,
	LOG_COLOR_RESET
};

/**
 * @brief Write a log message to all active outputs.
 *
 * The message is emitted to both the serial console and the semihosting
 * console. Leading newline characters are printed before the log prefix so
 * that messages such as "\nHello" keep the severity prefix attached to the
 * actual message text.
 *
 * @param prefix[in] Log severity prefix.
 * @param fmt[in]    Printf-style format string.
 * @param ...        Variable arguments for the format string.
 */
void log_write(enum log_color color, const char *prefix, const char *fmt, ...);

#endif /* _LOG_H_ */
