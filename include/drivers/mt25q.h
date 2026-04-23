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

#ifndef _MT25Q_H_
#define _MT25Q_H_

#include <stdint.h>

/**
 * @defgroup Error codes
 *
 */
#define MT25Q_OK			0
#define MT25Q_EBAD_ARG			-1
#define MT25Q_EINTERFACE		-2
#define MT25Q_ENOT_INITIALIZED		-3
#define MT25Q_EFAILED_WRITE_EN		-4
#define MT25Q_EOUT_OF_RANGE		-5
#define MT25Q_EWRITE_FAIL		-6
#define MT25Q_ERASE_FAIL		-7
#define MT25Q_ENOT_SUBSECTOR_ALIGNED	-8

/**
 * @brief Initialize flash - enable interface (xilinx spi),
 * read id and determine flash size
 *
 * @param xspi_base[in]       Base address of Xilinx spi
 * @param xspi_chipselect[in] Chip select
 * @return int                Operation status
 */
int mt25q_init(uintptr_t xspi_base, uint8_t xspi_chipselect);

/**
 * @brief Read data from flash
 *
 * @param flash_addr[in]     Flash start address
 * @param data_size[in]      Number of bytes to read
 * @param output_buffer[out] Ptr to buffer that will be filled with requested data
 * @return int               Operation status
 */
int mt25q_flash_read(uint32_t flash_addr, uint32_t data_size, uint8_t *output_buffer);

/**
 * @brief Write data to flash
 * Flash address must be aligned with sub-sector size (4KB),
 * because it is the smallest erasable data area
 *
 * @param flash_addr[in]   Flash start address
 * @param data_size[in]    Number of bytes to write
 * @param input_buffer[in] Ptr to buffer with write data
 * @return int             Operation status
 */
int mt25q_flash_write(uint32_t flash_addr, uint32_t data_size, uint8_t *input_buffer);

/**
 * @brief Enable pretty printing to track the progress of ongoing operations.
 *
 * @return int Operation status
 */
int mt25q_progress_visuals_enable(void);

/**
 * @brief Disable printing
 *
 * @return int Operation status
 */
int mt25q_progress_visuals_disable(void);

/**
 * @brief Get flash info
 *
 * @param flash_size[out]     Total flash size
 * @param subsector_size[out] Size of the smallest erasable data area (aka sub-sector 4KB)
 * @return int                Operation status
 */
int mt25q_get_flash_info(uint32_t *flash_size, uint32_t *subsector_size);

#endif /* _MT25Q_H_ */
