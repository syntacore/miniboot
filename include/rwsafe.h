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

#ifndef _RWSAFE_H_
#define _RWSAFE_H_

#include <stddef.h>

struct ma_safe_error {
	unsigned long mcause;
	unsigned long mepc;
	unsigned long mtval;
};

/* the function does nothing if `access_size` is incorrect */
struct ma_safe_error mem_access_safe(void *dst, void const *src,
				     size_t access_size);

void dump_ma_safe_error_(char const *where,
			 struct ma_safe_error const *error);

#define dump_ma_safe_error(p_error) \
	dump_ma_safe_error_(__func__, p_error)

#endif /* _RWSAFE_H_ */
