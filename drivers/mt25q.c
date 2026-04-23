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

#ifdef XSPI_FLASH_EN

#include <stdio.h>
#include <inttypes.h>
#include "xilinx_spi.h"
#include "mt25q.h"
#include "utils.h"

#define MT25Q_FILL_ADDR(arr, addr)					\
	do {								\
		for (int i = 0; i < 4; i++) {				\
			arr[i] = ((addr) >> (24 - 8 * i)) & 0xFF;	\
		}							\
	} while (0)

/**
 * @defgroup Flash generic info
 *
 */
#define MT25Q_PAGE_SIZE					0x100		/* 256 B */
#define MT25Q_SUBSECTOR_4KB_SIZE			0x1000		/* 4 KB */
#define MT25Q_SUBSECTOR_32KB_SIZE			0x8000		/* 32 KB */
#define MT25Q_SECTOR_SIZE				0x10000		/* 64 KB */

/**
 * @defgroup Flash state
 *
 */
#define MT25Q_STATUS_WRITE_IN_PROGRESS			0x01
#define MT25Q_STATUS_WRITE_ENABLE_LATCH			0x02

#define MT25Q_FLAG_STATUS_ERASE_FAILED			0x20
#define MT25Q_FLAG_STATUS_PROGRAM_FAILED		0x10

/**
 * @defgroup Commands definitions and related macros
 *
 */

/* Jedec Id */
#define MT25Q_READ_JEDEC_ID_CMD				0x9F
#define MT25Q_READ_JEDEC_ID_CMD_DUMMY_BYTES		0x01
#define MT25Q_JEDEC_ID_SIZE				0x06
#define MT25Q_JEDEC_ID_MEM_SIZE_INDX			0x02
#define MT25Q_SIZE_CODES_START				0x17

/* Address mode */
#define MT25Q_ENTER_4BYTE_ADDR_MODE_CMD			0xB7

/* Erase */
/* Erase sub-sector 4KB */
#define MT25Q_ERASE_SUBSECTOR_4KB_CMD			0x20

/* Erase sub-sector 32KB */
#define MT25Q_ERASE_SUBSECTOR_32KB_CMD			0x52

/* Erase sector */
#define MT25Q_ERASE_SECTOR_CMD				0xD8

#define MT25Q_ERASE_CMD_SIZE				0x05

/* Read status register */
#define MT25Q_READ_STATUS_REG_CMD			0x05
#define MT25Q_READ_STATUS_REG_CMD_DUMMY_BYTES		0x01

/* Read status flag register */
#define MT25Q_READ_FLAG_STATUS_REG_CMD			0x70
#define MT25Q_READ_FLAG_STATUS_REG_CMD_DUMMY_BYTES	0x01

/* Fast read */
#define MT25Q_4BYTE_FAST_READ_CMD			0x0C
#define MT25Q_4BYTE_FAST_READ_CMD_SIZE			0x05
#define MT25Q_4BYTE_FAST_READ_CMD_DUMMY_BYTES		0x06

/* Program page */
#define MT25Q_PAGE_PROGRAM_CMD				0x02
#define MT25Q_PAGE_PROGRAM_CMD_SIZE			0x05

/* Write enable */
#define MT25Q_SET_WRITE_EN_CMD				0x06

/**
 * @defgroup Visuals related
 *
 */
#define PROGRESS_BAR_SIZE				0x19

struct mt25q_flash {
	xilinx_spi xspi;
	uint32_t flash_size;
	uint8_t printing_en;

};

static struct mt25q_flash mt25q = {.flash_size = 0, .printing_en = 0};

static void show_progress_bar(uint32_t total_bytes, uint32_t processed_bytes)
{
	uint8_t complete = (uint64_t)processed_bytes * 100 / total_bytes; /* as a percentage */
	/* find how many hashes need to be filled */
	uint8_t hash_num = PROGRESS_BAR_SIZE * complete / 100;
	char symbol;

	printf("\r[");
	for (int i = 0; i < PROGRESS_BAR_SIZE; i++) {
		if (i < hash_num)
			symbol = '#';
		else
			symbol = ' ';

		printf("%c", symbol);
	}
	printf("] %" PRIu8 " %%  | %" PRIu32 " B / %" PRIu32 " B",
	       complete, processed_bytes, total_bytes);
}

static int mt25q_read_jedec_id(uint8_t *jedec_id, uint8_t jedec_id_size)
{
	int ret = MT25Q_OK;
	uint8_t cmd = MT25Q_READ_JEDEC_ID_CMD;

	if (!jedec_id || !jedec_id_size)
		return MT25Q_EBAD_ARG;

	ret = xilinx_spi_receive(&mt25q.xspi, &cmd, sizeof(cmd),
				 MT25Q_READ_JEDEC_ID_CMD_DUMMY_BYTES, jedec_id, jedec_id_size);

	if (ret != XILINX_SPI_OK)
		ret = MT25Q_EINTERFACE;

	return ret;
}

static uint32_t mt25q_decode_flash_size(uint8_t code)
{
	switch (code) {
	case 0x17: return 0x800000;	/* 8MB */
	case 0x18: return 0x1000000;	/* 16MB */
	case 0x19: return 0x2000000;	/* 32MB */
	case 0x20: return 0x4000000;	/* 64MB */
	case 0x21: return 0x8000000;	/* 128MB */
	case 0x22: return 0x10000000;	/* 256MB */
	default: return 0x0;
	}
}

static int mt25q_get_status_reg(uint8_t *status)
{
	int ret;
	uint8_t cmd = MT25Q_READ_STATUS_REG_CMD;

	if (!status)
		return MT25Q_EBAD_ARG;

	*status = 0;
	ret = xilinx_spi_receive(&mt25q.xspi, &cmd, sizeof(cmd),
				 MT25Q_READ_STATUS_REG_CMD_DUMMY_BYTES, status, sizeof(*status));

	if (ret != XILINX_SPI_OK)
		return MT25Q_EINTERFACE;

	return MT25Q_OK;
}

static int mt25q_poll_status_bits(uint8_t bit_mask, uint8_t expected_value, uint32_t timeout)
{
	int ret;
	uint8_t status;
	uint32_t counter = 0;

	ret = mt25q_get_status_reg(&status);

	while (((status & bit_mask) != expected_value) && (ret == MT25Q_OK)) {
		/* just in case */
		if (timeout && counter > timeout)
			break;

		ret = mt25q_get_status_reg(&status);
		counter++;
	}

	return ret;
}

static int mt25q_get_flag_status_reg(uint8_t *flag)
{
	int ret;
	uint8_t cmd = MT25Q_READ_FLAG_STATUS_REG_CMD;

	if (!flag)
		return MT25Q_EBAD_ARG;

	ret = xilinx_spi_receive(&mt25q.xspi, &cmd, sizeof(cmd),
				 MT25Q_READ_FLAG_STATUS_REG_CMD_DUMMY_BYTES, flag, sizeof(*flag));

	if (ret != XILINX_SPI_OK)
		return MT25Q_EINTERFACE;

	return MT25Q_OK;
}

static int mt25q_enter_4byte_addr_mode(void)
{
	int ret;
	uint8_t cmd = MT25Q_ENTER_4BYTE_ADDR_MODE_CMD;

	ret = xilinx_spi_transmit(&mt25q.xspi, &cmd, sizeof(cmd), NULL, 0);
	if (ret != XILINX_SPI_OK)
		return MT25Q_EINTERFACE;

	return MT25Q_OK;
}

static int mt25q_set_write_enable(void)
{
	int ret;
	uint8_t cmd = MT25Q_SET_WRITE_EN_CMD, status;

	ret = xilinx_spi_transmit(&mt25q.xspi, &cmd, sizeof(cmd), NULL, 0);
	if (ret != XILINX_SPI_OK)
		return MT25Q_EINTERFACE;

	/* check if write enable bit is set */
	ret = mt25q_get_status_reg(&status);
	if (ret == MT25Q_OK && !(status & MT25Q_STATUS_WRITE_ENABLE_LATCH))
		ret = MT25Q_EFAILED_WRITE_EN;

	return ret;
}

static int mt25q_erase_one_unit(uint8_t command, uint32_t page_addr)
{
	int ret;
	uint8_t flag_status;
	uint8_t erase_cmd[MT25Q_ERASE_CMD_SIZE];

	/* fill command buffer */
	erase_cmd[0] = command;
	MT25Q_FILL_ADDR((erase_cmd + 1), page_addr);

	ret = mt25q_set_write_enable();
	if (ret != MT25Q_OK)
		return ret;

	/* send erase command */
	ret = xilinx_spi_transmit(&mt25q.xspi, erase_cmd, ARRAY_SIZE(erase_cmd), NULL, 0);
	if (ret != XILINX_SPI_OK)
		return MT25Q_EINTERFACE;

	/* wait until erase is activated */
	ret = mt25q_poll_status_bits(MT25Q_STATUS_WRITE_IN_PROGRESS,
				     MT25Q_STATUS_WRITE_IN_PROGRESS, 100);
	if (ret != MT25Q_OK)
		return ret;

	/* now wait until erase is finished */
	ret = mt25q_poll_status_bits(MT25Q_STATUS_WRITE_IN_PROGRESS, 0, 0);
	if (ret != MT25Q_OK)
		return ret;

	ret = mt25q_get_flag_status_reg(&flag_status);
	if (ret == MT25Q_OK && (flag_status & MT25Q_FLAG_STATUS_ERASE_FAILED))
		ret = MT25Q_ERASE_FAIL;

	return ret;
}

static int mt25q_erase_mem_region(uint32_t start_addr, uint32_t total_bytes)
{
	int ret = MT25Q_OK;
	uint32_t remaining_bytes, current_addr, mid_bytes, erase_cmd;

	if (start_addr % MT25Q_SUBSECTOR_4KB_SIZE)
		return MT25Q_ENOT_SUBSECTOR_ALIGNED;

	remaining_bytes = total_bytes;
	current_addr = start_addr;

	if (mt25q.printing_en)
		printf("\nErasing specified region\n");

	while (remaining_bytes > 0) {
		if (remaining_bytes >= MT25Q_SECTOR_SIZE &&
		    (current_addr % MT25Q_SECTOR_SIZE) == 0) {
			erase_cmd = MT25Q_ERASE_SECTOR_CMD;
			mid_bytes = MT25Q_SECTOR_SIZE;

		} else if (remaining_bytes >= MT25Q_SUBSECTOR_32KB_SIZE &&
			   (current_addr % MT25Q_SUBSECTOR_32KB_SIZE) == 0) {
			erase_cmd = MT25Q_ERASE_SUBSECTOR_32KB_CMD;
			mid_bytes = MT25Q_SUBSECTOR_32KB_SIZE;

		} else {
			erase_cmd = MT25Q_ERASE_SUBSECTOR_4KB_CMD;
			mid_bytes = MT25Q_SUBSECTOR_4KB_SIZE;
		}

		ret = mt25q_erase_one_unit(erase_cmd, current_addr);
		if (ret != MT25Q_OK)
			break;

		if (remaining_bytes < mid_bytes)
			remaining_bytes = 0;
		else
			remaining_bytes -= mid_bytes;

		current_addr += mid_bytes;

		if (mt25q.printing_en)
			show_progress_bar(total_bytes, (total_bytes - remaining_bytes));
	}

	return ret;
}

static int mtq25q_program_page(uint32_t flash_addr, uint32_t total_bytes, uint8_t *write_buffer)
{
	int ret;
	uint8_t write_cmd[MT25Q_PAGE_PROGRAM_CMD_SIZE];
	uint8_t flag_status;

	if (!total_bytes)
		return MT25Q_EBAD_ARG;

	write_cmd[0] = MT25Q_PAGE_PROGRAM_CMD;
	MT25Q_FILL_ADDR((write_cmd + 1), flash_addr);

	ret = mt25q_set_write_enable();
	if (ret != MT25Q_OK)
		return ret;

	ret = xilinx_spi_transmit(&mt25q.xspi, write_cmd, ARRAY_SIZE(write_cmd),
				  write_buffer, total_bytes);
	if (ret != XILINX_SPI_OK)
		return MT25Q_EINTERFACE;

	/* wait until write is activated */
	ret = mt25q_poll_status_bits(MT25Q_STATUS_WRITE_IN_PROGRESS,
				     MT25Q_STATUS_WRITE_IN_PROGRESS, 100);
	if (ret != MT25Q_OK)
		return ret;

	/* now wait until write is finished */
	ret = mt25q_poll_status_bits(MT25Q_STATUS_WRITE_IN_PROGRESS, 0, 0);
	if (ret != MT25Q_OK)
		return ret;

	ret = mt25q_get_flag_status_reg(&flag_status);
	if (ret == MT25Q_OK && (flag_status & MT25Q_FLAG_STATUS_PROGRAM_FAILED))
		ret = MT25Q_EWRITE_FAIL;

	return ret;
}

static int mt25q_fast_read(uint32_t flash_addr, uint32_t data_size, uint8_t *output_buffer)
{
	int ret;
	uint8_t read_cmd[MT25Q_4BYTE_FAST_READ_CMD_SIZE];

	read_cmd[0] = MT25Q_4BYTE_FAST_READ_CMD;
	MT25Q_FILL_ADDR((read_cmd + 1), flash_addr);

	ret = xilinx_spi_receive(&mt25q.xspi, read_cmd, ARRAY_SIZE(read_cmd),
				 MT25Q_4BYTE_FAST_READ_CMD_DUMMY_BYTES, output_buffer, data_size);
	if (ret != XILINX_SPI_OK)
		ret = MT25Q_EINTERFACE;

	return ret;
}

int mt25q_init(uintptr_t xspi_base, uint8_t xspi_chipselect)
{
	int ret = MT25Q_OK;
	uint8_t jedec_id[MT25Q_JEDEC_ID_SIZE];

	if (!xspi_base)
		return MT25Q_EBAD_ARG;

	if (xilinx_spi_init(&mt25q.xspi, xspi_base, xspi_chipselect) != XILINX_SPI_OK)
		return MT25Q_EINTERFACE;

	/* Read jedec id to determine flash size */
	ret = mt25q_read_jedec_id(jedec_id, ARRAY_SIZE(jedec_id));
	if (ret != MT25Q_OK)
		return ret;

	/* 3-rd byte contains code for flash size */
	mt25q.flash_size = mt25q_decode_flash_size(jedec_id[MT25Q_JEDEC_ID_MEM_SIZE_INDX]);
	if (!mt25q.flash_size)
		return MT25Q_ENOT_INITIALIZED;

	ret = mt25q_enter_4byte_addr_mode();

	return ret;
}

int mt25q_flash_read(uint32_t flash_addr, uint32_t data_size, uint8_t *output_buffer)
{
	int ret = MT25Q_OK;
	uint32_t bytes_read = 0, read_size = 0;

	if (!mt25q.flash_size)
		return MT25Q_ENOT_INITIALIZED;

	if (!data_size)
		return MT25Q_EBAD_ARG;

	if (flash_addr + data_size > mt25q.flash_size)
		return MT25Q_EOUT_OF_RANGE;

	if (mt25q.printing_en) {
		printf("\nReading from flash\n");

		while (bytes_read < data_size) {
			read_size = (data_size - bytes_read) < MT25Q_SECTOR_SIZE ?
				    (data_size - bytes_read) : MT25Q_SECTOR_SIZE;

			ret = mt25q_fast_read(flash_addr, read_size, (output_buffer + bytes_read));
			if (ret != MT25Q_OK)
				break;

			flash_addr += read_size;
			bytes_read += read_size;

			show_progress_bar(data_size, bytes_read);
		}
	} else {
		ret = mt25q_fast_read(flash_addr, data_size, output_buffer);
	}

	return ret;
}

int mt25q_flash_write(uint32_t flash_addr, uint32_t data_size, uint8_t *input_buffer)
{
	int ret = MT25Q_OK;
	uint32_t bytes_written = 0, rest_bytes_in_page = 0, write_size = 0;

	if (!mt25q.flash_size)
		return MT25Q_ENOT_INITIALIZED;

	if (!data_size)
		return MT25Q_EBAD_ARG;

	if (flash_addr + data_size > mt25q.flash_size)
		return MT25Q_EOUT_OF_RANGE;

	ret = mt25q_erase_mem_region(flash_addr, data_size);
	if (ret != MT25Q_OK)
		return ret;

	if (mt25q.printing_en)
		printf("\nWriting to flash\n");

	while (bytes_written < data_size) {
		rest_bytes_in_page = MT25Q_PAGE_SIZE - (flash_addr % MT25Q_PAGE_SIZE);
		write_size = (data_size - bytes_written) < rest_bytes_in_page ?
			     (data_size - bytes_written) : rest_bytes_in_page;

		ret = mtq25q_program_page(flash_addr, write_size, (input_buffer + bytes_written));
		if (ret != MT25Q_OK)
			break;

		flash_addr += write_size;
		bytes_written += write_size;

		if (mt25q.printing_en)
			show_progress_bar(data_size, bytes_written);
	}

	return ret;
}

int mt25q_progress_visuals_enable(void)
{
	if (!mt25q.flash_size)
		return MT25Q_ENOT_INITIALIZED;

	mt25q.printing_en = 1;

	return MT25Q_OK;
}

int mt25q_progress_visuals_disable(void)
{
	if (!mt25q.flash_size)
		return MT25Q_ENOT_INITIALIZED;

	mt25q.printing_en = 0;

	return MT25Q_OK;
}

int mt25q_get_flash_info(uint32_t *flash_size, uint32_t *subsector_size)
{
	if (!mt25q.flash_size)
		return MT25Q_ENOT_INITIALIZED;

	*flash_size = mt25q.flash_size;
	*subsector_size = MT25Q_SUBSECTOR_4KB_SIZE;

	return MT25Q_OK;
}

#endif /* XSPI_FLASH_EN */
