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


#include <stdio.h>
#include "host.h"
#include "log.h"

/**
 * @todo: Move it to hal
 */
extern unsigned int con_ready;

static const char *color_list[] = {
	[LOG_COLOR_NONE]   = "",
	[LOG_COLOR_RED]    = "\033[31m",
	[LOG_COLOR_GREEN]  = "\033[32m",
	[LOG_COLOR_YELLOW] = "\033[33m",
	[LOG_COLOR_BLUE]   = "\033[34m",
	[LOG_COLOR_RESET]  = "\033[0m"
};

void log_write(enum log_color color, const char *prefix, const char *fmt, ...)
{
	va_list va;

#ifndef LOG_COLOR_EN
	color = LOG_COLOR_NONE;
#endif
	while (*fmt == '\n') {
		if (con_ready)
			printf("\n");
		host_print("\n");
		fmt++;
	}

	va_start(va, fmt);

	if (con_ready) {
		printf("%s%s", color_list[color], prefix);
		vprintf(fmt, va);
		if (color != LOG_COLOR_NONE)
			printf("%s", color_list[LOG_COLOR_RESET]);
	}

	host_print("%s%s", color_list[color], prefix);
	host_vprint(fmt, va);
	if (color != LOG_COLOR_NONE)
		host_print("%s", color_list[LOG_COLOR_RESET]);

	va_end(va);
}
