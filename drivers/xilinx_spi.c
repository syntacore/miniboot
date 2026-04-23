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

#include <stdint.h>
#include "xilinx_spi.h"

/**
 * @defgroup Xilinx qspi registers
 *
 */
#define XSPI_SRR_OFFSET			0x40	/* Software Reset register */
#define XSPI_CR_OFFSET				0x60	/* Control register */
#define XSPI_SR_OFFSET				0x64	/* Status Register */
#define XSPI_DTR_OFFSET			0x68	/* Data transmit */
#define XSPI_DRR_OFFSET			0x6C	/* Data receive */
#define XSPI_SSR_OFFSET			0x70	/* 32-bit slave select */

#define XSPI_SSR_DISABLE			~0	/* Reset chip select */
#define XSPI_SRR_RESET_MASK			0x0A	/* Command to reset chip */
/**
 * @defgroup Control register bits
 *
 */
#define XSPI_CR_ENABLE_MASK			0x02	/* System enable */
#define XSPI_CR_MASTER_MODE_MASK		0x04	/* Enable master mode */
#define XSPI_CR_TXFIFO_RESET_MASK		0x20	/* Reset transmit FIFO */
#define XSPI_CR_RXFIFO_RESET_MASK		0x40	/* Reset receive FIFO */
#define XSPI_CR_MANUAL_SS_MASK			0x80	/* Manual slave select assert */
#define XSPI_CR_TRANS_INHIBIT_MASK		0x100	/* Master transaction inhibit */

/**
 * @defgroup Status register bits
 *
 */
#define XSPI_SR_RX_EMPTY_MASK			0x01	/* Receive Reg/FIFO is empty */
#define XSPI_SR_TX_EMPTY_MASK			0x04	/* Transmit Reg/FIFO is empty */
#define XSPI_SR_CPOL_CPHA_ERR_MASK		0x40	/* CPOL/CPHA error */
#define XSPI_SR_SLAVE_MODE_ERR_MASK		0x80	/* Slave mode error */
#define XSPI_SR_MSB_ERR_MASK			0x100	/* MSB Error */
#define XSPI_SR_LOOP_BACK_ERR_MASK		0x200	/* Loop back error */
#define XSPI_SR_CMD_ERR_MASK			0x400	/* 'Invalid cmd' error */

#define XSPI_SR_ERR_MASK (		\
	XSPI_SR_CPOL_CPHA_ERR_MASK  |	\
	XSPI_SR_SLAVE_MODE_ERR_MASK |	\
	XSPI_SR_MSB_ERR_MASK        |	\
	XSPI_SR_LOOP_BACK_ERR_MASK  |	\
	XSPI_SR_CMD_ERR_MASK		\
)

#define XSPI_DUMMY_BYTE 0x00 /* Random number to fill during dummy bit transaction */

static uint32_t xilinx_spi_read32(struct xilinx_spi *xspi, uintptr_t reg_offs)
{
	return *(volatile uint32_t *)(xspi->base_addr + reg_offs);
}

static void xilinx_spi_write32(struct xilinx_spi *xspi, uintptr_t reg_offs, uint32_t reg_value)
{
	*(volatile uint32_t *)(xspi->base_addr + reg_offs) = reg_value;
}

static int xilinx_spi_wait_tx(struct xilinx_spi *xspi)
{
	uint32_t status;

	do {
		status = xilinx_spi_read32(xspi, XSPI_SR_OFFSET);

		if (status & XSPI_SR_ERR_MASK)
			return XILINX_SPI_ESTATUS;

	} while (!(status & XSPI_SR_TX_EMPTY_MASK));

	return XILINX_SPI_OK;
}

static void xilinx_spi_start(struct xilinx_spi *xspi)
{
	uint32_t ctrl_reg = xilinx_spi_read32(xspi, XSPI_CR_OFFSET);

	/* Enable master transactions */
	ctrl_reg &= (~XSPI_CR_TRANS_INHIBIT_MASK);
	/* Enable system */
	ctrl_reg |= XSPI_CR_ENABLE_MASK;

	/* Set chip select */
	xilinx_spi_write32(xspi, XSPI_SSR_OFFSET, ~(xspi->cs_line));

	xilinx_spi_write32(xspi, XSPI_CR_OFFSET, ctrl_reg);
}

static void xilinx_spi_stop(struct xilinx_spi *xspi)
{
	uint32_t ctrl_reg = xilinx_spi_read32(xspi, XSPI_CR_OFFSET);

	/* Disable master transactions */
	ctrl_reg |= XSPI_CR_TRANS_INHIBIT_MASK;

	/* Reset TX/RX fifos */
	ctrl_reg |= XSPI_CR_TXFIFO_RESET_MASK | XSPI_CR_RXFIFO_RESET_MASK;

	/* Reset chip select */
	xilinx_spi_write32(xspi, XSPI_SSR_OFFSET, XSPI_SSR_DISABLE);

	/* Disable system */
	ctrl_reg &= ~(XSPI_CR_ENABLE_MASK);

	xilinx_spi_write32(xspi, XSPI_CR_OFFSET, ctrl_reg);
}

int xilinx_spi_init(struct xilinx_spi *xspi, uintptr_t base, uint8_t cs)
{
	uint32_t ctrl_reg;

	if (!xspi || !base)
		return XILINX_SPI_EBAD_ARG;

	xspi->base_addr = base;
	xspi->cs_line = cs;

	/* Reset core */
	xilinx_spi_write32(xspi, XSPI_SRR_OFFSET, XSPI_SRR_RESET_MASK);

	/* Reset chip select */
	xilinx_spi_write32(xspi, XSPI_SSR_OFFSET, XSPI_SSR_DISABLE);

	/* Configure core */
	ctrl_reg = xilinx_spi_read32(xspi, XSPI_CR_OFFSET);
	ctrl_reg |= XSPI_CR_MASTER_MODE_MASK   |
				XSPI_CR_MANUAL_SS_MASK     |
				XSPI_CR_TXFIFO_RESET_MASK  |
				XSPI_CR_RXFIFO_RESET_MASK  |
				XSPI_CR_TRANS_INHIBIT_MASK |
				XSPI_CR_ENABLE_MASK;

	xilinx_spi_write32(xspi, XSPI_CR_OFFSET, ctrl_reg);

	return XILINX_SPI_OK;
}

int xilinx_spi_receive(struct xilinx_spi *xspi, uint8_t *cmd_buffer, uint32_t cmd_buffer_size,
		       uint8_t dummy_bytes_num, uint8_t *receive_buffer,
		       uint32_t receive_buffer_size)
{
	int ret = XILINX_SPI_OK;

	if (!xspi || !xspi->base_addr)
		return XILINX_SPI_EBAD_ARG;

	/*
	 * First of all TX FIFO have to filled with command data
	 * which is saved in cmd_buffer
	 */
	for (int i = 0; i < cmd_buffer_size; i++)
		xilinx_spi_write32(xspi, XSPI_DTR_OFFSET, cmd_buffer[i]);

	/* Trigger command transmission to flash */
	xilinx_spi_start(xspi);
	ret = xilinx_spi_wait_tx(xspi);
	if (ret != XILINX_SPI_OK)
		return ret;

	if (xilinx_spi_read32(xspi, XSPI_SR_OFFSET) & XSPI_SR_RX_EMPTY_MASK)
		return XILINX_SPI_ENO_RX_DATA;

	/* Skip dummy bytes reception if any */
	for (int i = 0; i < dummy_bytes_num; i++) {
		xilinx_spi_write32(xspi, XSPI_DTR_OFFSET, XSPI_DUMMY_BYTE);
		xilinx_spi_read32(xspi, XSPI_DRR_OFFSET);
	}
	/*
	 * Retrieve data from flash
	 * In order to receive byte in DRR, DTR gotta be filled with random
	 * byte. This action increments RX FIFO
	 */
	for (int i = 0; i < receive_buffer_size; i++) {
		receive_buffer[i] = xilinx_spi_read32(xspi, XSPI_DRR_OFFSET);
		xilinx_spi_write32(xspi, XSPI_DTR_OFFSET, XSPI_DUMMY_BYTE);
	}

	xilinx_spi_stop(xspi);

	return ret;
}

int xilinx_spi_transmit(struct xilinx_spi *xspi, uint8_t *cmd_buffer, uint32_t cmd_buffer_size,
			uint8_t *transmit_buffer, uint32_t transmit_buffer_size)
{
	int ret = XILINX_SPI_OK;

	if (!xspi || !xspi->base_addr)
		return XILINX_SPI_EBAD_ARG;

	for (int i = 0; i < cmd_buffer_size; i++)
		xilinx_spi_write32(xspi, XSPI_DTR_OFFSET, cmd_buffer[i]);

	xilinx_spi_start(xspi);
	ret = xilinx_spi_wait_tx(xspi);
	if (ret != XILINX_SPI_OK)
		return ret;

	for (int i = 0; i < transmit_buffer_size; i++) {
		xilinx_spi_write32(xspi, XSPI_DTR_OFFSET, transmit_buffer[i]);
		ret = xilinx_spi_wait_tx(xspi);
		if (ret != XILINX_SPI_OK)
			break;
	}

	xilinx_spi_stop(xspi);

	return ret;
}

#endif /* XSPI_FLASH_EN */
