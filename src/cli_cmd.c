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
#include <string.h>
#include <inttypes.h>
#include <stdlib.h>
#include <limits.h>
#ifdef XMODEM_SUPPORT
#include "drivers/console.h"
#include "drivers/cache.h"
#include "xmodem.h"
#endif
#include "boot.h"
#include "sysinfo.h"
#include "memtest.h"
#include "timer_test.h"
#include "xxd.h"
#include "memmodify.h"
#include "mt25q.h"
#include "utils.h"
#include "host.h"
#include "log.h"

#define CMD_OK		0
#define CMD_ERROR	-1

#define MEMDUMP_DEFAULT_ADDR	PLF_MEM_BASE
#define MEMDUMP_DEFAULT_LEN	(128)
#define MEMDUMP_DEFAULT_CHUNK	(1)
#define MEMDUMP_DEFAULT_COLS	(16)

#define MEMMODIFY_DEFAULT_COUNT	(1)

#ifdef XMODEM_SUPPORT
/* xmodem max size 1G */
#define XMODEM_MAX_RX_LEN				\
	((PLF_MEM_SIZE > 1 * 1024 * 1024 * 1024UL) ?	\
	(1 * 1024 * 1024 * 1024) :			\
	(unsigned int)PLF_MEM_SIZE)
#endif

# define fallthrough __attribute__((__fallthrough__))

typedef int (*cli_cmd_handler)(int argc, char *argv[]);

struct cli_command {
	const char	*name;
	const char	*alias;
	cli_cmd_handler	handler;
	const char	*description;
	unsigned char	args_num;
	struct {
		const char *format;
		const char *description;
	} args[];

};

static int cmd_sysinfo_handler(int argc, char *argv[])
{
	int ret = CMD_ERROR;

	if (argc == 1) {
		sysinfo_display_extended();
		ret = CMD_OK;
	}

	return ret;
}

static int cmd_timertest_handler(int argc, char *argv[])
{
	int ret = CMD_ERROR;

	if (argc == 1) {
		timer_test_mtime_rdtime_sync();
		ret = CMD_OK;
	}

	return ret;
}

int strtoul_check_assign(const char *str, unsigned long *val)
{
	unsigned long tmp;

	tmp = strtoul(str, NULL, 16);
	if (tmp == ULONG_MAX) {
		log_err("\n'%s' >= ULONG_MAX (%#lx)", str, ULONG_MAX);
		return -1;
	}
	*val = tmp;
	return 0;
}

static int cmd_boot_handler(int argc, char *argv[])
{
	int ret = CMD_ERROR;

	switch (argc) {
	case 4:
		if (strtoul_check_assign(argv[3], &second_stage_addr))
			return ret;
		fallthrough;
	case 3:
		if (strtoul_check_assign(argv[2], &fdt_addr))
			return ret;
		fallthrough;
	case 2:
		if (strtoul_check_assign(argv[1], &next_stage_addr))
			return ret;
		fallthrough;
	case 1:
		start_next_stage();
		ret = CMD_OK;
	}

	return ret;
}

static int cmd_jump_handler(int argc, char *argv[])
{
	int ret = CMD_ERROR;

	switch (argc) {
	case 3:
		if (strtoul_check_assign(argv[2], &fdt_addr))
			return ret;
		fallthrough;
	case 2:
		if (strtoul_check_assign(argv[1], &next_stage_addr))
			return ret;
		fallthrough;
	case 1:
		jump_next_stage();
		ret = CMD_OK;
	}

	return ret;
}

#ifdef XSPI_FLASH_EN
static int xspi_parse_operation_status(int xspi_ret)
{
	int ret = CMD_ERROR;

	const char *error_responses[] = {
		"Operation completed", "Bad input arguments",
		"Smth went wrong with transfer interface", "Flash is not initialized",
		"Failed to toggle write enable", "Requested data is out of range",
		"Failed to write", "Failed to erase", "Start address is not subsector aligned"
	};

	if (xspi_ret == MT25Q_OK) {
		log_info("\n%s\n", error_responses[0]);
		ret = CMD_OK;
	} else {
		log_err("\n%s\n", error_responses[xspi_ret * (-1)]);
	}

	return ret;
}

static int xspi_read_write_handler(int argc, char *argv[],
				   int (*func)(uint32_t, uint32_t, uint8_t *))
{
	int xspi_ret, ret = CMD_ERROR;
	uint32_t flash_addr, data_size;
	uintptr_t mem_addr;

	if (argc != 4) {
		log_err("\nWrong number of arguments");
		return ret;
	}

	flash_addr = strtoul(argv[1], NULL, 16);
	data_size = strtoul(argv[2], NULL, 16);
	mem_addr = strtoul(argv[3], NULL, 16);

	xspi_ret = func(flash_addr, data_size, (uint8_t *)mem_addr);

	return xspi_parse_operation_status(xspi_ret);
}

static int xspi_info_handler(int argc, char *argv[])
{
	int xspi_ret, ret = CMD_ERROR;
	uint32_t flash_size, subsector_size;

	if (argc != 1) {
		log_err("\nWrong number of arguments");
		return ret;
	}

	xspi_ret = mt25q_get_flash_info(&flash_size, &subsector_size);
	ret = xspi_parse_operation_status(xspi_ret);
	if (ret == CMD_OK)
		log("\nFlash size = %#" PRIx32 "\nSubsector size = %#" PRIx32 "\n",
		    flash_size, subsector_size);

	return ret;
}
#endif /* XSPI_FLASH_EN */

static int cmd_xspi_handler(int argc, char *argv[])
{
#ifdef XSPI_FLASH_EN
	int ret = CMD_ERROR;

	if (argc < 2) {
		log_err("\nWrong number of arguments");
		return ret;
	}

	log("\nProcessing flash operation ...");

	if (!strcmp(argv[1], "read")) {
		ret = xspi_read_write_handler((argc - 1), (argv + 1), mt25q_flash_read);
	} else if (!strcmp(argv[1], "write")) {
		ret = xspi_read_write_handler((argc - 1), (argv + 1), mt25q_flash_write);
	} else if (!strcmp(argv[1], "info")) {
		ret = xspi_info_handler((argc - 1), (argv + 1));
	} else {
		log_err("\nUnknown `xspi` subcommand `%s`", argv[1]);
		return ret;
	}

	return ret;

#else
	log_warn("\nSorry, miniboot was built without spi flash support");
	return CMD_OK;
#endif /* XSPI_FLASH_EN */
}

#ifdef SEMIHOSTING_EN
int semihost_load_file_handler(int argc, char *argv[])
{
	int ret = CMD_ERROR;
	uintptr_t load_addr;
	struct semihost_retcode retcode;

	if (argc != 3) {
		log_err("\nWrong number of arguments");
		return ret;
	}

	if (strtoul_check_assign(argv[2], &load_addr))
		return ret;

	retcode = host_load_file((const char *)argv[1], load_addr);
	if (retcode.internal != SEMIHOST_OK || retcode.external)
		return ret;

	return CMD_OK;
}
#endif /* SEMIHOSTING_EN */

int cmd_semihost_handler(int argc, char *argv[])
{
#ifdef SEMIHOSTING_EN

	int ret = CMD_ERROR;

	if (argc < 2) {
		log_err("\nWrong number of arguments");
		return ret;
	}

	if (!strcmp(argv[1], "load_file"))
		ret = semihost_load_file_handler((argc - 1), (argv + 1));
	else
		log_err("\nUnknown subcommand: %s\n", argv[1]);

	return ret;

#else
	log_warn("\nSorry, miniboot was built without semihosting support\n");
	return CMD_OK;
#endif /* SEMIHOSTING_EN */
}

static int cmd_help_handler(int argc, char *argv[]);

static const struct cli_command help = {
	.name		= "help",
	.alias		= "h",
	.handler	= cmd_help_handler,
	.description	= "Display help message",
	.args_num	= 2,
	.args = {
		{
			.format = "",
			.description = "General help"
		},
		{
			.format = "command",
			.description = "Help with specific command"
		}
	}
};

static const struct cli_command boot = {
	.name		= "boot",
	.alias		= "b",
	.handler	= cmd_boot_handler,
	.description	= "Boot to next stage to boot Linux",
	.args_num	= 1,
	.args = {
		{
			.format = "[boot_addr] [fdt_addr] [second_stage_addr]",
			.description = "Type 'boot' to immediately jump to"
				" next stage with preparation of memory"
				" regions. You can optionally adjust boot_addr"
				" or/and fdt_addr and second_stage_addr,"
				" if you wish. second_stage_addr applies"
				" with fw_dynamic.bin only"
		}
	}
};

static const struct cli_command jump = {
	.name		= "jump",
	.alias		= "j",
	.handler	= cmd_jump_handler,
	.description	= "Jump directly to the next stage for noMMU Linux or baremetal",
	.args_num	= 1,
	.args = {
		{
			.format = "[boot_addr] [fdt_addr]",
			.description = "Type 'jump' to immediately jump to"
				" next stage without any preparation of memory"
				" regions. You can optionally adjust boot_addr"
				" or/and fdt_addr, if you wish"
		}
	}
};

static const struct cli_command sysinfo = {
	.name		= "sysinfo",
	.alias		= "i",
	.handler	= cmd_sysinfo_handler,
	.description	= "Show system information",
	.args_num	= 1,
	.args = {
		{
			.format = "",
			.description = "Displays full system information"
		}
	}
};

static const struct cli_command timertest = {
	.name		= "timertest",
	.alias		= "tt",
	.handler	= cmd_timertest_handler,
	.description	= "Test mtimer synchronization",
	.args_num	= 1,
	.args = {
		{
			.format = "",
			.description = "Run verification test to check mtimer time"
				" and time CSR synchronization"
		}
	}
};

static const struct cli_command xspi = {
	.name		= "xspi",
	.alias		= "xs",
	.handler	= cmd_xspi_handler,
	.description	= "Operations on spi flash",
	.args_num	= 3,
	.args = {
		{
			.format = "read  [flash addr] [num of bytes] [output addr]",
			.description = "Read from spi flash"
		},
		{
			.format = "write [flash addr] [num of bytes] [input addr]",
			.description = "Write to spi flash"
		},
		{
			.format = "info",
			.description = "Get basic flash info"
		}
	}
};

static const struct cli_command semihost = {
	.name		= "semihost",
	.alias		= "s",
	.handler	= cmd_semihost_handler,
	.description	= "Semihosting operations",
	.args_num	= 1,
	.args = {
		{
			.format = "load_file [path] [addr]",
			.description = "Load host file specified in [path] into target memory "
					"by [addr]"
		}
	}
};

static int cmd_memtest_handler(int argc, char *argv[])
{
	uintptr_t addr;
	size_t size;

	if (argc == 3) {
		addr = strtoul(argv[1], NULL, 16);
		size = strtoul(argv[2], NULL, 16);
		log("\n"); /* caller don't do this */
		log("Memory test: addr=%#" PRIxPTR ", size=%#zx\n", addr, size);
		if (mem_test(addr, size))
			log_err("ERROR\n");
		else
			log_info("OK\n");
		return CMD_OK;
	}

	return CMD_ERROR;
}

static const struct cli_command memtest = {
	.name		= "memtest",
	.alias		= "t",
	.handler	= cmd_memtest_handler,
	.description	= "Memory test",
	.args_num	= 1,
	.args = {
		{
			.format = "<addr> <size>",
			.description = "Memory test with addr <addr> and size <size>"
		}
	}
};

static int cmd_memdump_handler(int argc, char *argv[])
{
	static uintptr_t addr = MEMDUMP_DEFAULT_ADDR;
	static size_t len = MEMDUMP_DEFAULT_LEN;
	static size_t chunk = MEMDUMP_DEFAULT_CHUNK;
	static size_t cols = MEMDUMP_DEFAULT_COLS;

	switch (argc) {
	case 5:
		cols = strtoul(argv[4], NULL, 16);
		fallthrough;
	case 4:
		chunk = strtoul(argv[3], NULL, 16);
		fallthrough;
	case 3:
		len = strtoul(argv[2], NULL, 16); /* do we need decimal? */
		fallthrough;
	case 2:
		addr = strtoul(argv[1], NULL, 16); /* do we need decimal? */
		fallthrough;
	case 1:
		log("\n"); /* caller don't do this */
		if (xxd((const void *)addr, len, cols, chunk))
			return CMD_ERROR;
		addr += len;
		return CMD_OK;
	}

	return CMD_ERROR;
}

static const struct cli_command memdump = {
	.name		= "memdump",
	.alias		= "d",
	.handler	= cmd_memdump_handler,
	.description	= "Show memory dump",
	.args_num	= 1,
	.args = {
		{
			.format = "[addr] [len] [chunk] [cols]",
			.description = "Show memory dump with address <addr>,"
				" <len> bytes size, <chunk> bytes read (1,2,4,8),"
				" <cols> octets per line (>0)"
		}
	}
};

static int cmd_memmodify_handler(int argc, char *argv[])
{
	uintptr_t addr;
	size_t chunk;
	uint64_t value;
	size_t count = MEMMODIFY_DEFAULT_COUNT;

	switch (argc) {
	case 5:
		count = strtoul(argv[4], NULL, 16);
		fallthrough;
	case 4:
		value = strtoull(argv[3], NULL, 16);
		chunk = strtoul(argv[2], NULL, 16);
		addr = strtoul(argv[1], NULL, 16);
		log("\n"); /* caller don't do this */
		if (mem_modify((void *)addr, chunk, value, count))
			return CMD_ERROR;
		return CMD_OK;
	}

	return CMD_ERROR;
}

static const struct cli_command memmodify = {
	.name		= "memmodify",
	.alias		= "m",
	.handler	= cmd_memmodify_handler,
	.description	= "Modify memory",
	.args_num	= 1,
	.args = {
		{
			.format = "<addr> <chunk> <value> [count]",
			.description = "Write <value> to memory starting at address <addr>"
			" with <chunk> bytes write (1,2,4,8). Do this <count> times with"
			" incrementing <addr> after each write to <chunk> bytes"
		}
	}
};

#ifdef XMODEM_SUPPORT
static int cmd_xmodem_handler(int argc, char *argv[])
{
	uintptr_t addr;
	int bytes;

	if (argc == 2) {
		addr = strtoul(argv[1], NULL, 16);
		log("\n"); /* caller don't do this */
		bytes = xmodem_receive((void *)addr, XMODEM_MAX_RX_LEN);
		con_flush();
		if (bytes >= 0) {
			cache_l1_flush((void *)addr, bytes);
			log_info("\nXMODEM successfully received %d bytes\n", bytes);
			return CMD_OK;
		}
		log_err("\nXMODEM receive error: %d\n", -bytes);
		return CMD_ERROR;
	}

	return CMD_ERROR;
}

static const struct cli_command xmodem = {
	.name		= "xmodem",
	.alias		= "xm",
	.handler	= cmd_xmodem_handler,
	.description	= "XMODEM file receive",
	.args_num	= 1,
	.args = {
		{
			.format = "<addr>",
			.description = "Receives a file to <addr> with XMODEM or XMODEM-1k protocol"
		}
	}
};
#endif

static const struct cli_command *cli_cmd_set[] = {
	&help, &boot, &jump, &sysinfo, &memtest, &timertest, &memdump,
	&memmodify, &xspi, &semihost,
#ifdef XMODEM_SUPPORT
	&xmodem,
#endif
};

static void show_general_help(void)
{
	char display_name[32];
	const char *name;
	const char *alias;

	log("\n\nAvailable commands:\n\n");
	for (int i = 0; i < ARRAY_SIZE(cli_cmd_set); i++) {
		name = cli_cmd_set[i]->name;
		alias = cli_cmd_set[i]->alias;

		snprintf(display_name, sizeof(display_name), "%s (%s)", name, alias);
		log("%-16s - %s\n",
		       display_name,
		       cli_cmd_set[i]->description ? cli_cmd_set[i]->description : "-");
	}

	log("\nType 'help <command>' for more details on specific command\n");
}

static int show_command_help(const char *command)
{
	int ret = CMD_ERROR;

	for (int i = 0; i < ARRAY_SIZE(cli_cmd_set); i++) {
		if (strcmp(command, cli_cmd_set[i]->name) == 0 ||
		    strcmp(command, cli_cmd_set[i]->alias) == 0) {
			log("\n\n%s (%s) - %s\n\nUsage:\n",
			       cli_cmd_set[i]->name,
			       cli_cmd_set[i]->alias,
			       cli_cmd_set[i]->description);
			for (int j = 0; j < cli_cmd_set[i]->args_num; j++)
				log("%s %-11s - %s\n",
				       cli_cmd_set[i]->name,
				       cli_cmd_set[i]->args[j].format,
				       cli_cmd_set[i]->args[j].description);

			ret = CMD_OK;
		}
	}

	return ret;
}

static int cmd_help_handler(int argc, char *argv[])
{
	int ret = CMD_OK;

	if (argc == 1)
		show_general_help();
	else if (argc == 2)
		ret = show_command_help(argv[1]);
	else
		ret = CMD_ERROR;

	return ret;
}

void cli_execute_cmd(int argc, char *argv[])
{
	int ret = CMD_ERROR;
	unsigned char cmd_num = ARRAY_SIZE(cli_cmd_set);
	int i = 0;

	if (argc == 0)
		return;

	for (; i < cmd_num; i++) {
		if (strcmp(argv[0], cli_cmd_set[i]->name) == 0 ||
		    strcmp(argv[0], cli_cmd_set[i]->alias) == 0) {
			ret = cli_cmd_set[i]->handler(argc, argv);
			break;
		}
	}

	if (i == cmd_num) {
		log_err("\nUnknown command '%s'\n", argv[0]);
		show_general_help();
	} else if (ret != CMD_OK) {
		show_command_help(cli_cmd_set[i]->name);
	}
}

#endif /* INSTANT_BOOT */
