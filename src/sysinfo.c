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

#include "arch.h"
#include <stdio.h>
#include <inttypes.h>
#include "cache.h"
#include <string.h>
#include <stdbool.h>
#include "csr.h"
#include "pma.h"
#include "pmp.h"
#include "mrt.h"
#include "utils.h"
#include "boot.h"
#include "sys_smp.h"
#include "drivers/hwinfo/hwinfo.h"

#if PLF_SMP_SUPPORT
#define MINIBOOT_SMP_SUPPORT " SMP"
#else
#define MINIBOOT_SMP_SUPPORT ""
#endif

#define MINIBOOT_VERSION_STR \
	"Miniboot v" STRINGIFY(MINIBOOT_VERSION) "-" STRINGIFY(MINIBOOT_GIT_COMMIT) \
	MINIBOOT_SMP_SUPPORT
#define COPYRIGHT_STR "Copyright (C) 2025 Syntacore, Syntacore Ltd. All rights reserved."

#define CLOCKS_FORMATING_INT(clk)  ((clk) / 1000000)
#define CLOCKS_FORMATING_FRAC(clk) (((clk) / 1000) % 1000)


static void sysinfo_display_version(void)
{
	printf("\n%s\n", MINIBOOT_VERSION_STR);
	printf("%s\n\n", COPYRIGHT_STR);
}

static void sysinfo_display_isa(void)
{
	const char *CPU_MXL[] = {"??", "32", "64", "128"};
	const char *EXTENSIONS = "IEMAFDQLNCBKTPVXHSU";
	unsigned long cpu_id = arch_cpuid();
	/* get two most significant bits (MXL) */
	unsigned char mxl = ((cpu_id >> (sizeof(cpu_id) * 8 - 2)) & 0x3);

	printf("%-15s RV%s", "ISA:", CPU_MXL[mxl]);

	for (const char *ep = EXTENSIONS; *ep; ++ep) {
		if (cpu_id & (1UL << (*ep - 'A')))
			printf("%c", *ep);
	}

	printf(" [%lx]\n", cpu_id);
}

static void sysinfo_display_ids(void)
{
	unsigned long build_id;

	printf("%-15s %lx\n", "IMPID:", arch_impid());
	printf("%-15s %lx\n", "ARCHID:", arch_archid());
	printf("%-15s %lx\n", "VENDORID:", arch_vendorid());

	if (get_system_id())
		printf("%-15s %lx\n", "SYSID:", (unsigned long)get_system_id());

	build_id = scr_hwinfo_get_build_id();
	if (build_id != SCR_HWINFO_ENOVAL)
		printf("%-15s %lx\n", "BUILDID:", build_id);
}

static void sysinfo_display_platform(void)
{
	printf("%-15s %s, running on ", "Platform:", STRINGIFY(MINIBOOT_PLATFORM));

	if (arch_coreid() > 0)
		printf("SCR%lu", arch_coreid());
	else
		printf("unknown core");

	if (pma_is_available())
		printf(", PMA\n");
	else
		printf("\n");
}

static void sysinfo_display_clocks(void)
{
	unsigned long sys_clk = scr_hwinfo_get_sys_clk();
	unsigned long cluster_clk = scr_hwinfo_get_cluster_clk();
	unsigned long mtimer_clk = scr_hwinfo_get_mtimer_clk();
	unsigned long uart_clk = scr_hwinfo_get_uart_clk();

	printf("%-15s sys %lu.%03lu MHz, cluster %lu.%03lu MHz, "
	       "rtc %lu.%03lu MHz, uart %lu.%03lu MHz\n",
	       "Clocks:",
	       CLOCKS_FORMATING_INT(sys_clk),     CLOCKS_FORMATING_FRAC(sys_clk),
	       CLOCKS_FORMATING_INT(cluster_clk), CLOCKS_FORMATING_FRAC(cluster_clk),
	       CLOCKS_FORMATING_INT(mtimer_clk),  CLOCKS_FORMATING_FRAC(mtimer_clk),
	       CLOCKS_FORMATING_INT(uart_clk),    CLOCKS_FORMATING_FRAC(uart_clk));
}

static void display_hart_info(unsigned char hart_id, bool master)
{
	unsigned long hart_clk = scr_hwinfo_get_hart_clk(hart_id);

	printf("Hart %2u%-8s %s, ", hart_id, ":", master ? "master" : "active");

	if (hart_clk == SCR_HWINFO_ENOVAL)
		printf("unknown freq\n");
	else
		printf("%lu.%03lu MHz\n",
		       CLOCKS_FORMATING_INT(hart_clk),
		       CLOCKS_FORMATING_FRAC(hart_clk));
}

static void sysinfo_display_harts(void)
{
	unsigned char active_harts = 1;
#if PLF_SMP_SUPPORT
	volatile void *hart_state;

	active_harts = 0;
	for (int hart_id = 0; hart_id < ARRAY_SIZE(hart_start_table); hart_id++) {
		hart_state = hart_start_table[hart_id];
		if (hart_state != (void *)-1 && hart_state != (void *)1)
			continue;

		display_hart_info(hart_id, hart_id == PLF_SMP_MASTER_HARTID);

		active_harts++;
	}
#else
	display_hart_info(arch_hartid(), false);
#endif
	printf("%-15s Found %d active hart(s)\n", "SMP:", active_harts);
}

static void sysinfo_display_cache(void)
{
	char cacheinfo_buf[128];

	memset(cacheinfo_buf, '\0', sizeof(cacheinfo_buf));
#ifdef PLF_CACHE_CFG
	if (cache_l1i_info(cacheinfo_buf, sizeof(cacheinfo_buf)))
		printf("%-15s %s\n", "L1i:", cacheinfo_buf);
	if (cache_l1d_info(cacheinfo_buf, sizeof(cacheinfo_buf)))
		printf("%-15s %s\n", "L1d:", cacheinfo_buf);
#endif

#ifdef PLF_L2CTL_BASE
	if (cache_l2_info(cacheinfo_buf, sizeof(cacheinfo_buf))) {
		printf("%-15s ", "L2:");
		for (int i = 0; i < ARRAY_SIZE(cacheinfo_buf); i++) {
			if (cacheinfo_buf[i] == '\n')
				break;
			printf("%c", cacheinfo_buf[i]);
		}
		printf(", %sabled\n", plf_l2cache_is_enabled() ? "en" : "dis");
	}
#endif

#ifdef PLF_L3CTL_BASE
	if (cache_l3_info(cacheinfo_buf, sizeof(cacheinfo_buf)))
		printf("%-15s %s\n", "L3:", cacheinfo_buf);
#endif
}

void sysinfo_display_next_address(void)
{
	printf("%-15s %lx\n", "Next Address:", next_stage_addr);
	printf("%-15s %lx\n", "Next Arg1:", fdt_addr);
	printf("%-15s %s-mode\n", "Next mode:", "M");
}

static void sysinfo_display_pmp_map(void)
{
#if defined(PLF_PMP_SUPPORT) && (PLF_PMP_SUPPORT == 1)

#define READ_PMP_ADDR(i)					\
({								\
	unsigned long __addr = 0;				\
	switch (i) {						\
	case 0:							\
		__addr = read_csr(CSR_PMPADDR0); break;		\
	case 1:							\
		__addr = read_csr(CSR_PMPADDR1); break;		\
	case 2:							\
		__addr = read_csr(CSR_PMPADDR2); break;		\
	case 3:							\
		__addr = read_csr(CSR_PMPADDR3); break;		\
	case 4:							\
		__addr = read_csr(CSR_PMPADDR4); break;		\
	case 5:							\
		__addr = read_csr(CSR_PMPADDR5); break;		\
	case 6:							\
		__addr = read_csr(CSR_PMPADDR6); break;		\
	case 7:							\
		__addr = read_csr(CSR_PMPADDR7); break;		\
	case 8:							\
		__addr = read_csr(CSR_PMPADDR8); break;		\
	case 9:							\
		__addr = read_csr(CSR_PMPADDR9); break;		\
	case 10:						\
		__addr = read_csr(CSR_PMPADDR10); break;	\
	case 11:						\
		__addr = read_csr(CSR_PMPADDR11); break;	\
	case 12:						\
		__addr = read_csr(CSR_PMPADDR12); break;	\
	case 13:						\
		__addr = read_csr(CSR_PMPADDR13); break;	\
	case 14:						\
		__addr = read_csr(CSR_PMPADDR14); break;	\
	case 15:						\
		__addr = read_csr(CSR_PMPADDR15); break;	\
	default:						\
		__addr = 0; break;				\
	}							\
	__addr;							\
})

	unsigned long addr_reg, base, size, encoded_addr;
	unsigned char cfg;

	printf("\nPMP regions (%d):\n\n%-2s %-8s %-16s %-16s\n",
	       PMP_ENTRIES, "#", "Cfg", "Base", "Mask");
	printf("---------------------------------------------\n");

	for (int i = 0; i < PMP_ENTRIES; i++) {
		cfg = read_pmp_ctrl(i);
		if ((cfg & PMP_A) == PMP_NAPOT) {
			addr_reg = READ_PMP_ADDR(i);
			encoded_addr = (addr_reg << 2) | 0x3;
			base = encoded_addr & (encoded_addr + 1);
			size = (encoded_addr | (encoded_addr + 1)) - base + 1;
			printf("%02u %08x %016lx %016lx\n", i, cfg, base, ~(size - 1));
		} else if (cfg & PMP_A) {
			printf("%02u %02x - %s\n", i, cfg, "Unsupported region");
		}
	}

#undef READ_PMP_ADDR

#endif /* PLF_PMP_SUPPORT */
}

static void sysinfo_display_pma_map(void)
{
#if defined(PLF_PMP_SUPPORT) && (PLF_PMP_SUPPORT == 1)

	unsigned long addr_reg, base, size, encoded_addr;
	unsigned char cfg;
	int pma_num;
	const unsigned long pma_a = 3UL << PMA_A_SHIFT;

	if (!pma_is_available())
		return;

	pma_num = get_pma_regions();

	printf("\nPMA regions (%d):\n\n%-2s %-8s %-16s %-16s\n",
	       pma_num, "#", "Cfg", "Base", "Mask");
	printf("---------------------------------------------\n");

	for (int i = 0; i < pma_num; i++) {
		cfg = read_pma_attr(i);
		if ((cfg & pma_a) == PMA_A_NAPOT) {
			addr_reg = read_pmaaddr(i);
			encoded_addr = (addr_reg << PMA_ADDR_SHIFT) | 0x3;
			base = encoded_addr & (encoded_addr + 1);
			size = (encoded_addr | (encoded_addr + 1)) - base + 1;
			printf("%02u %08x %016lx %016lx\n", i, cfg, base, ~(size - 1));
		} else if (cfg & pma_a) {
			printf("%02u %02x - %s\n", i, cfg, "Unsupported region");
		}
	}

#endif /* PLF_PMP_SUPPORT */
}

static void sysinfo_display_mrt_map(void)
{
#if defined(PLF_MRT_SUPPORT) && (PLF_MRT_SUPPORT == 1)

	unsigned int entries_max = (*(volatile size_t *)MRT_VID >> 8) & 0xFF;

	printf("\nMRT regions(%d):\n\n%-2s %-8s %-16s %-16s\n",
	       entries_max, "#", "Ctrl", "Base", "Mask");
	printf("---------------------------------------------\n");

	for (unsigned int entry = 0; entry < entries_max; ++entry) {
		if (*(volatile size_t *)MRT_S_ENTRY_N_CTRL(entry) & MRT_ENTRY_VALID) {
			printf("%02u %08lx %016lx %016lx\n",
			       entry,
			       *(volatile size_t *)MRT_S_ENTRY_N_CTRL(entry),
			       *(volatile size_t *)MRT_S_ENTRY_N_ADDR(entry),
			       *(volatile size_t *)MRT_S_ENTRY_N_MASK(entry));
		}
	}

#endif /* PLF_MRT_SUPPORT */
}

static void sysinfo_display_mpu_map(void)
{
#if PLF_MPU_SUPPORT
#define ADDR_DIGITS (__riscv_xlen / 4)

	uint16_t rmax;
	uintptr_t ctrl, base, mask;

	write_csr(SCR_CSR_MPU_SEL, ~0);
	rmax = read_csr(SCR_CSR_MPU_SEL);
	printf("\nMPU regions(%u):\n\n%-2s %-8s %-*s %-*s\n",
	       rmax + 1, "#", "Ctrl", ADDR_DIGITS, "Base", ADDR_DIGITS, "Mask");
	printf("---------------------------------------------\n");

	for (uint16_t rn = 0; rn <= rmax; rn++) {
		write_csr(SCR_CSR_MPU_SEL, rn);
		ctrl = read_csr(SCR_CSR_MPU_CTRL);
		if (ctrl & SCR_MPU_CTRL_VALID) {
			base = read_csr(SCR_CSR_MPU_ADDR);
			mask = read_csr(SCR_CSR_MPU_MASK);
			printf("%02u %08" PRIxPTR " %0*" PRIxPTR " %0*" PRIxPTR "\n",
			       rn, ctrl, ADDR_DIGITS, base << 2, ADDR_DIGITS, mask << 2);
		}
	}
#undef ADDR_DIGITS
#endif
}

void sysinfo_display_minimum(void)
{
	sysinfo_display_version();
	sysinfo_display_isa();
	sysinfo_display_ids();
	sysinfo_display_platform();
	sysinfo_display_clocks();
	sysinfo_display_harts();
	sysinfo_display_cache();
	sysinfo_display_next_address();
}

void sysinfo_display_extended(void)
{
	sysinfo_display_minimum();
	sysinfo_display_pma_map();
	sysinfo_display_pmp_map();
	sysinfo_display_mrt_map();
	sysinfo_display_mpu_map();
}
