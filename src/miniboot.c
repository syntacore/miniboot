/*
 * Copyright (C) 2024, Syntacore Ltd.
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

#include "csr.h"
#include "drivers/pmp.h"
#include "drivers/pma.h"
#include "drivers/mrt.h"
#include "utils.h"
#include "drivers/console.h"
#include "drivers/rtc.h"
#include "drivers/aia.h"
#include <stdio.h>
#include "sysinfo.h"
#include "boot.h"
#include "cli.h"
#include "mt25q.h"
#include "cores_sync.h"
#include "sys_smp.h"

#define PMP_OCRAM_ENTRY_NUM	13
#define PMP_MCFG_ENTRY_NUM	14
#define PMP_DRAM_ENTRY_NUM	15

#define ALL_MEMORY_BASE		(0x0UL)
#define ALL_MEMORY_SIZE		(0x0UL)	/* covers all address space */
#define CLUSTER_CFG_SIZE	(0x4000000UL)
#define AIA_GATEWAY_BASE	(0x10000000UL)
#define AIA_GATEWAY_SIZE	(0x4000000UL)

#define MS_GAP			1000

#ifndef AUTOBOOT_TIMEOUT
#define AUTOBOOT_TIMEOUT	3	/* in seconds */
#endif

#ifdef CORES_SYNC
#define CORES_SYNC_EVENT_MAIN	1
#endif

#if defined(PLF_SMP_SUPPORT) && (PLF_SMP_SUPPORT == 1)
#define SLAVES_WAIT			0
#define SLAVES_CONTINUE			1
#define SLAVES_CONTINUE_AND_PREPARE	2
static volatile uint8_t slaves_exit_now = SLAVES_WAIT;

#ifdef CORES_SYNC
static struct cores_sync_point sync_point_main = CORES_SYNC_POINT_INIT(CORES_SYNC_EVENT_MAIN);
#endif

#endif

unsigned long next_stage_addr = NEXT_BOOT_STAGE_ADDR;
unsigned long fdt_addr = FDT_ADDR;

#if PLF_PMP_SUPPORT
static void pmp_early_init_mcfg(void)
{
	create_pmp_region(PMP_MCFG_ENTRY_NUM, PLF_MMCFG_BASE,
			  ~(PLF_MMCFG_SIZE - 1), PLF_MMCFG_ATTR);
	ifence();
}

static void pmp_disable_mcfg(void)
{
	write_csr(CSR_PMPCFG2, read_csr(CSR_PMPCFG2) &
	 ~(0xffUL << ((PMP_MCFG_ENTRY_NUM % 8) * 8)));
	write_csr(CSR_PMPADDR14, 0x0);
}

static void pmp_early_init_dram(void)
{
	create_pmp_region(PMP_DRAM_ENTRY_NUM, PLF_MEM_BASE, ~(PLF_MEM_SIZE - 1), PLF_MEM_ATTR);
	ifence();
}

static void pmp_early_init_ocram(void)
{
	create_pmp_region(PMP_OCRAM_ENTRY_NUM, PLF_OCRAM_BASE,
			  ~(PLF_OCRAM_SIZE - 1), PLF_OCRAM_ATTR);
	ifence();
}
#endif

#if PLF_MPU_SUPPORT

/**
 * Before jumping to next stage set #0 MPU entry to weakly-ordered,
 * cacheable and reset remaining entries. This is done in order to
 * give OpenSBI a chance to configure MPU however it wants.
 * From this point and before OpenSBI can set up MPU only OCRAM and
 * DRAM are going to be used, that's why region #0 is updated to WO/C
 * for all address space.
 *
 */
static void mpu_reset_prior_next_stage(void)
{
	uint16_t rmax;
	/* Region #0 - WO/C */
	scr_mpu_region_setup(0, 0, 0, SCR_MPU_CTRL_MA |
		SCR_MPU_CTRL_MT_WEAKLY | SCR_MPU_CTRL_VALID);
	ifence();

	write_csr(SCR_CSR_MPU_SEL, ~0);
	rmax = read_csr(SCR_CSR_MPU_SEL);

	for (int rn = 1; rn <= rmax; rn++) {
		write_csr(SCR_CSR_MPU_SEL, rn);
		write_csr(SCR_CSR_MPU_CTRL, 0);
		ifence();
	}
}
#endif

/**
 *  Jump to the beginning of next stage. It only happens
 *  once, at the first run. Also pass device tree address.
 *
 */
static inline void jump_to_next_stage_cold(void)
{
	register unsigned long a1 asm ("a1") = fdt_addr;
	register unsigned long t0 asm ("t0") = next_stage_addr;

	asm volatile ("jr t0\n"
		::"r" (t0), "r" (a1)
	);

	__builtin_unreachable();
}

static void prepare_to_next_stage(void)
{
#if PLF_PMP_SUPPORT
	pmp_disable_mcfg();
#elif PLF_MPU_SUPPORT
	mpu_reset_prior_next_stage();
#endif
}

void start_next_stage(void)
{
	printf("\n");
	sysinfo_display_next_address();
	printf("\n\nStarting OpenSBI ...\n\n");

#if defined(PLF_SMP_SUPPORT) && (PLF_SMP_SUPPORT == 1)
	slaves_exit_now = SLAVES_CONTINUE_AND_PREPARE;
#endif

	prepare_to_next_stage();
	jump_to_next_stage_cold();
}

void jump_next_stage(void)
{
	printf("\n");
	sysinfo_display_next_address();
	printf("\n\n");

#if defined(PLF_SMP_SUPPORT) && (PLF_SMP_SUPPORT == 1)
	slaves_exit_now = SLAVES_CONTINUE;
#endif

	jump_to_next_stage_cold();
}

/**
 *  Wait 10 sec until user presses space key to stop booting
 *  otherwise boot to next stage immediately.
 *
 */
#ifndef INSTANT_BOOT
static void launch_autoboot(void)
{
	uint32_t current_time = 0;
	uint32_t next_time_stamp = 0;
	uint8_t autoboot_time_left = AUTOBOOT_TIMEOUT;

	printf("\nPress space key to stop autoboot\n");
	next_time_stamp = rtc_ticks2ms(rtc_now()) + MS_GAP;

	printf("\nRemaining time: %d", autoboot_time_left);
	while (autoboot_time_left > 0) {
		if (con_getc_nowait() == ' ')
			return;

		current_time = rtc_ticks2ms(rtc_now());
		if (current_time >= next_time_stamp) {
			next_time_stamp = rtc_ticks2ms(rtc_now()) + MS_GAP;
			autoboot_time_left--;
			printf("\b\b  \b\b");
			printf(" %d", autoboot_time_left);
		}
	}

	/* key was not pressed, prepare to start opensbi or raw jump */
#ifndef JUMP_NEXT_STAGE
	start_next_stage();
#else
	jump_next_stage();
#endif
}
#endif

int main(void)
{
#if PLF_SMP_SUPPORT
	plf_smp_hart_finit();

#ifdef CORES_SYNC
	cores_sync(&sync_point_main);
#else
	plf_smp_wait_finit();
#endif /* CORES_SYNC */

#endif /* PLF_SMP_SUPPORT */

#ifdef XSPI_FLASH_EN
	mt25q_init(XSPI_FLASH_BASE, XSPI_FLASH_CS);
	mt25q_progress_visuals_enable();
#endif

#ifndef PLF_PRINT_DISABLE
	sysinfo_display_minimum();
#endif

#ifndef INSTANT_BOOT
	launch_autoboot();

	while (1)
		cli_handler();
#else
#ifndef JUMP_NEXT_STAGE
	start_next_stage();
#else
	jump_next_stage();
#endif
#endif
}

#if defined(PLF_SMP_SUPPORT) && (PLF_SMP_SUPPORT == 1)
void smp_slave_entry(void)
{
	plf_smp_hart_finit();

#ifdef CORES_SYNC
	cores_sync(&sync_point_main);
#endif

	while (!slaves_exit_now)
		continue;
	if (slaves_exit_now == SLAVES_CONTINUE_AND_PREPARE)
		prepare_to_next_stage();
	jump_to_next_stage_cold();
}
#endif

#if PLF_PMA_SUPPORT
void pma_early_init(void) { }

void pma_init(void) { }
#endif

#if PLF_PMP_SUPPORT
static void pmp_early_init_pma(void)
{
	size_t pma_num = get_pma_regions();

	if (pma_num < 2) {
		/* Too early to print something */
		exit(-1);
	}

	/* L2 registers must be configured as IO */
	set_pma_region(pma_num - 2, PLF_MMCFG_BASE, PLF_MMCFG_SIZE, PMA_MEM_REGION_IO);
}

static void pmp_init_pma(void)
{
	size_t pma_num = get_pma_regions();

	if (pma_num < 3) {
		/* Too early to print something */
		exit(-1);
	}

	set_pma_region(pma_num - 3, PLF_OCRAM_BASE, PLF_OCRAM_SIZE, PMA_MEM_REGION_C_WO);
	set_pma_region(pma_num - 2, PLF_MEM_BASE, PLF_MEM_SIZE, PMA_MEM_REGION_C_WO);
	set_pma_region(pma_num - 1, ALL_MEMORY_BASE, ALL_MEMORY_SIZE, PMA_MEM_REGION_IO);
}

void pmp_early_init(void)
{
	if (pma_is_available()) {
		pmp_early_init_pma();
		return;
	}

	pmp_early_init_mcfg();
}

void pmp_init(void)
{
	if (pma_is_available()) {
		pmp_init_pma();
		return;
	}

	pmp_early_init_ocram();
	pmp_early_init_dram();
}
#endif

#if PLF_MRT_SUPPORT

void mrt_init(void)
{
	scr_mem_region_info mrt_regions[] = {
		{
			.base = ALL_MEMORY_BASE,
			.size = ALL_MEMORY_SIZE,
			.attr = 0,
			.name = NULL,
			.mrt_attr = PLF_DEFAULT_MPORT
		},
		{
			.base = PLF_CLUSTER_CFG_BASE,
			.size = CLUSTER_CFG_SIZE,
			.attr = 0,
			.name = NULL,
			.mrt_attr = CLUSTER_CSR_MPORT
		},
#if defined(PLF_IMSIC_BASE_M) && defined(PLF_IMSIC_BASE_S)
		{
			.base = PLF_IMSIC_BASE_M,
			.size = PLF_IMSIC_SIZE_M,
			.attr = 0,
			.name = NULL,
			.mrt_attr = CLUSTER_CSR_MPORT
		},
		{
			.base = PLF_IMSIC_BASE_S,
			.size = PLF_IMSIC_SIZE_S,
			.attr = 0,
			.name = NULL,
			.mrt_attr = CLUSTER_CSR_MPORT
		},
#else
		/*
		 * Temporary: we must avoid hard coding AIA gateway base and size.
		 */
		{
			.base = AIA_GATEWAY_BASE,
			.size = AIA_GATEWAY_SIZE,
			.attr = 0,
			.name = NULL,
			.mrt_attr = CLUSTER_CSR_MPORT
		}
#endif
	};

	uint8_t mrt_regions_cnt = ARRAY_SIZE(mrt_regions);

	/*
	 * Temporary: see comment above
	 */
	if (!aia_is_available())
		mrt_regions_cnt--;

	setup_mrt_regions(mrt_regions, mrt_regions_cnt);
}

#endif /* PLF_MRT_SUPPORT */
