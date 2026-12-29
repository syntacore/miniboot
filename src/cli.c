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

#ifndef INSTANT_BOOT

#include <stdio.h>
#include "drivers/console.h"
#include "utils.h"
#include "log.h"

#define CLI_MAX_ARGS	6
#define CLI_BUFFER_SIZE	256

#ifndef CLI_PROMPT
#define CLI_PROMPT ">"
#endif

static void cli_collect_input(char *buffer, unsigned int buffer_size)
{
	int indx = 0;
	char input_char;

	while (1) {
		input_char = con_getc();

		if (input_char == '\n' || input_char == '\r') {		/* Enter key */
			buffer[indx] = '\0';
			break;
		} else if (input_char == 0x7F || input_char == 0x8) {	/* Delete key */
			if (indx > 0) {
				indx--;
				/*
				 * moves cursor one character back, places 'space' instead to
				 * make a look that symbol is deleted and than moves cursor on space
				 */
				printf("\b \b");
			}
			continue;
		} else if (input_char >= 0x1 && input_char < 0x20) {
			continue;
		}

		if (indx < buffer_size - 1) {
			buffer[indx++] = input_char;
			putchar(input_char);
		}
	}
}

static void cli_parse_input(char *buffer, char *argv[],
			    unsigned int argv_size,
			    unsigned int *argc)
{
	int indx = 0;
	*argc = 0;

	while (buffer[indx] != '\0' && *argc < argv_size) {
		if (buffer[indx] != ' ' && (!indx || buffer[indx - 1] == '\0')) {
			argv[*argc] = &buffer[indx];
			(*argc)++;
		} else if (buffer[indx] == ' ') {
			buffer[indx] = '\0';
		}

		indx++;
	}
}

__attribute__((weak)) void cli_execute_cmd(int argc, char *argv[]) { }

void cli_handler(void)
{
	char input[CLI_BUFFER_SIZE];
	char *argv[CLI_MAX_ARGS];
	unsigned int argc;

	log("\n%s ", CLI_PROMPT);
	cli_collect_input(input, ARRAY_SIZE(input));
	cli_parse_input(input, argv, ARRAY_SIZE(argv), &argc);
	cli_execute_cmd(argc, argv);
}

#endif /* INSTANT_BOOT */
