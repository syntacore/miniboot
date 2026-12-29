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

#if defined(CORES_SYNC) && (PLF_SMP_SUPPORT == 1)

#include "cores_sync.h"
#include "drivers/rtc.h"
#include "drivers/hwinfo/hwinfo.h"
#include "utils.h"

#define CORES_SYNC_MAX_NUM PLF_SMP_HART_NUM

#ifndef CORES_SYNC_TIMEOUT
#define CORES_SYNC_TIMEOUT 100 /* milliseconds */
#endif

uint32_t cores_sync_timeout = CORES_SYNC_TIMEOUT;

static arch_atomic_t cores_state[CORES_SYNC_MAX_NUM];

static void core_enter_event(uint8_t hartid, uint8_t event)
{
	uint8_t hart_indx = hartid - PLF_SMP_HARTID_BASE;

	if (hart_indx < ARRAY_SIZE(cores_state))
		atomic_set(&cores_state[hart_indx], event);
}

static uint8_t cores_get_sync_num(uint8_t event)
{
	uint8_t count = 0;

	for (int i = 0; i < ARRAY_SIZE(cores_state); i++) {
		if (atomic_read(&cores_state[i]) == event)
			count++;
	}

	return count;
}

void cores_sync(struct cores_sync_point *sync_point)
{
	uint32_t start_time, current_time;
	uint8_t hart_prev_cnt = 0, hart_current_cnt = 0;
	uint8_t hartid = arch_hartid();

	core_enter_event(hartid, sync_point->event);

	if (hartid == PLF_SMP_MASTER_HARTID) {
		start_time = rtc_ticks2ms(rtc_now());

		while (1) {
			current_time = rtc_ticks2ms(rtc_now());
			if (current_time - start_time >= cores_sync_timeout)
				break;

			hart_current_cnt = cores_get_sync_num(sync_point->event);
			if (hart_current_cnt == scr_hwinfo_get_harts_count())
				break;

			if (hart_prev_cnt != hart_current_cnt) {
				hart_prev_cnt = hart_current_cnt;
				start_time = current_time;
			}
		}

		atomic_set(&sync_point->sync_done, 1);

	} else {
		while (!atomic_read(&sync_point->sync_done))
			cpu_relax();
	}
}

#endif
