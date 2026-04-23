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

#include <stdio.h>
#include <inttypes.h>
#include "rtc.h"
#include "utils.h"

#ifdef PLF_MTIMER_BASE

#define SAMPLES_NUM		20
#define RTC_WAIT_TICKS		100
#define TIME_MAX_DEVIATION	5

#if __riscv_xlen == 32
#define TIMER_MTIME ((*(volatile sys_tick_t *)SCR_RTC_MTIMEH << 32) | \
	(*(volatile sys_tick_t *)SCR_RTC_MTIME))
#else
#define TIMER_MTIME (*(volatile sys_tick_t *)SCR_RTC_MTIME)
#endif

/**
 * @brief Used to hold measurement data
 *
 */
struct time_measurement {
	sys_tick_t mtime;	/* mtimer time value */
	sys_tick_t rdtime;	/* time CSR value */
	int32_t    delta;	/* difference between params above */

};

/**
 * @brief Displays a table of timing measurements for mtime, rdtime, and their deltas.
 * This function prints a formatted table to the console, showing the measurement index,
 * the value of mtime, value of rdtime, and their delta.
 *
 * @param table[in] ptr to measurement array
 * @param table_entries_num[in] size of measurement array
 */
static void timer_test_display_table(struct time_measurement *table, uint32_t table_entries_num)
{
	printf("\nMeasurement table\n\n%2s  %16s  %16s  %8s\n", "#", "mtime", "rdtime", "delta");
	printf("------------------------------------------------\n");

	for (int i = 0; i < table_entries_num; i++)
		printf("%2u  %16" PRIx64 "  %16" PRIx64 "  %8" PRId32 "\n", i + 1,
		       table[i].mtime, table[i].rdtime, table[i].delta);
}

/**
 * @brief Waits for at least one tick of either the mtime peripheral or the time CSR.
 * This function ensures that the mtime time and time CSR have advanced by at least one tick
 * from their previous values. It is used to synchronize measurements and avoid reading
 * identical values in consecutive iterations
 *
 * @param prev_mtime[in] mtimer previous time value
 * @param prev_rdtime[in] time CSR previous value
 */
static void timer_test_wait_tick(sys_tick_t prev_mtime, sys_tick_t prev_rdtime)
{
	sys_tick_t mtime = 0, rdtime = 0;
	sys_tick_t timeout = PLF_CPU_CLK / PLF_RTC_TIMEBASE * RTC_WAIT_TICKS;

	for (int i = 0; i < timeout; i++) {
		mtime = TIMER_MTIME;
		rdtime = scr_mtimer_current();

		if (mtime != prev_mtime || rdtime != prev_rdtime)
			break;
	}
}

void timer_test_mtime_rdtime_sync(void)
{
	struct time_measurement measurement_table[SAMPLES_NUM];
	size_t table_entries_num = ARRAY_SIZE(measurement_table);
	int32_t average_delta = 0;

	printf("\n\nChecking the synchronization between mtimer time and time CSR\n");

	for (int i = 0; i < table_entries_num; i++) {
		measurement_table[i].mtime = TIMER_MTIME;
		measurement_table[i].rdtime = scr_mtimer_current();
		measurement_table[i].delta =
			measurement_table[i].mtime - measurement_table[i].rdtime;

		average_delta += measurement_table[i].delta;
		timer_test_wait_tick(measurement_table[i].mtime, measurement_table[i].rdtime);
	}

	average_delta /= (int32_t)table_entries_num;
	timer_test_display_table(measurement_table, table_entries_num);

	printf("\nCalculated average delta = %" PRId32 "\n"
	       "Acceptable deviation = +-%d\n\nVerification %s\n",
	       average_delta,
	       TIME_MAX_DEVIATION,
	       (average_delta > TIME_MAX_DEVIATION ||
	       average_delta < -TIME_MAX_DEVIATION) ? "FAILED" : "PASSED");
}

#else

void timer_test_mtime_rdtime_sync(void)
{
	printf("\nNo mtimer detected in current hw configuration\n");
}

#endif /* PLF_MTIMER_BASE */
