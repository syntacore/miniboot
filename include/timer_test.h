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

#ifndef _TIMER_TEST_H_
#define _TIMER_TEST_H_

/**
 * @brief Measures the synchronization between mtime and rdtime
 * over multiple samples. Function calculates the average delta and
 * checks if it falls within an acceptable range. Result are presented
 * in form of printed table and test summary.
 *
 */
void timer_test_mtime_rdtime_sync(void);

#endif /* _TIMER_TEST_H_ */
