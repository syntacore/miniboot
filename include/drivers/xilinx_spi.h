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

#ifndef _XILINX_SPI_H_
#define _XILINX_SPI_H_

#include <stdint.h>

/**
 * @defgroup Error codes
 *
 */
#define XILINX_SPI_OK		0
#define XILINX_SPI_EBAD_ARG	-1
#define XILINX_SPI_ESTATUS	-2
#define XILINX_SPI_ENO_RX_DATA	-3

/**
 * @brief Xilinx spi struct
 *
 */
struct xilinx_spi {
	uintptr_t base_addr;	/* Base address of Xilinx spi */
	uint8_t   cs_line;	/* Chip select */

};

/**
 * @brief Fill in Xilinx spi base addr and cs.
 * Then reset and configuration procedures are performed
 *
 * @param xspi[in] Ptr to xilinx_spi struct
 * @param base[in] Base address of Xilinx spi
 * @param cs[in]   Chip select
 * @return int     Operation status
 */
int xilinx_spi_init(struct xilinx_spi *xspi, uintptr_t base, uint8_t cs);

/**
 * @brief Receive data from connected spi flash
 *
 * @param xspi[in]                Ptr to xilinx_spi struct
 * @param cmd_buffer[in]          Ptr to command buffer. Fill this according to cmd requirements
 * @param cmd_buffer_size[in]     Command buffer size
 * @param dummy_bytes_num[in]     Garbage bytes to skip during read. Number depends on used command
 * @param receive_buffer[out]    Ptr to buffer that stores read data
 * @param receive_buffer_size[in] Size of receive buffer
 * @return int                    Operation status
 */
int xilinx_spi_receive(struct xilinx_spi *xspi, uint8_t *cmd_buffer, uint32_t cmd_buffer_size,
		       uint8_t dummy_bytes_num, uint8_t *receive_buffer,
		       uint32_t receive_buffer_size);

/**
 * @brief Send data to connected spi flash
 *
 * @param xspi[in]                 Ptr to xilinx_spi struct
 * @param cmd_buffer[in]           Ptr to command buffer. Fill this according to cmd requirements
 * @param cmd_buffer_size[in]      Command buffer size
 * @param transmit_buffer[in]      Ptr to buffer with data to be transmitted
 * @param transmit_buffer_size[in] Size of transmit buffer
 * @return int                     Operation status
 */
int xilinx_spi_transmit(struct xilinx_spi *xspi, uint8_t *cmd_buffer, uint32_t cmd_buffer_size,
			uint8_t *transmit_buffer, uint32_t transmit_buffer_size);

#endif /* _XILINX_SPI_H_ */
