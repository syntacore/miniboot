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

#ifndef _CORES_SYNC_H_
#define _CORES_SYNC_H_

#include <stdint.h>
#include "atomic.h"

#define CORES_SYNC_POINT_INIT(ev) { .sync_done = ARCH_ATOMIC_INIT(0), .event = (ev) }

/**
 * @brief Representing a synchronization point for multiple cores.
 *
 * Use `CORES_SYNC_POINT_INIT(ev)` to initialize sync point.
 */
struct cores_sync_point {
	arch_atomic_t sync_done;	/* Indicates whether the synchronization is complete */
	uint8_t event;			/* Identifier of the synchronization event */
};

/**
 * @brief Synchronize all participating harts at a defined sync point
 *
 * This function is used to synchronize all CPU cores that reach the
 * synchronization point in execution. It ensures that no core proceeds
 * beyond the sync point until all others have arrived.
 *
 * Master (PLF_SMP_MASTER_HARTID) is responsible for monitoring cores participation.
 * It repeatedly polls the number of cores that have reached the given event
 * and breaks out of the loop either when:
 *    - All expected harts have arrived, or
 *    - A timeout (`CORES_SYNC_TIMEOUT`) has expired.
 *
 * The remaining cores enter a wait loop until the leader sets `sync_done`.
 *
 * @param sync_point[in] ptr to `struct cores_sync_point` that tracks
 *                       synchronization state and participating event.
 */
void cores_sync(struct cores_sync_point *sync_point);

#endif /* _CORES_SYNC_H_ */
