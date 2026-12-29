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

#ifndef _BOOT_H_
#define _BOOT_H_

#include "arch.h"

#ifndef NEXT_BOOT_STAGE_ADDR
#define NEXT_BOOT_STAGE_ADDR PLF_MEM_BASE
#endif

#ifndef SECOND_BOOT_STAGE_OFFSET
#define SECOND_BOOT_STAGE_OFFSET (0x200000)
#endif

#ifndef SECOND_BOOT_STAGE_ADDR
#define SECOND_BOOT_STAGE_ADDR 	(NEXT_BOOT_STAGE_ADDR + SECOND_BOOT_STAGE_OFFSET)
#endif

#ifndef FDT_ADDR_OFFSET
#define FDT_ADDR_OFFSET	(0x2200000)
#endif

#ifndef FDT_ADDR
#define FDT_ADDR		(NEXT_BOOT_STAGE_ADDR + FDT_ADDR_OFFSET)
#endif

extern unsigned long next_stage_addr;
extern unsigned long second_stage_addr;
extern unsigned long fdt_addr;

void start_next_stage(void);
void jump_next_stage(void);

#endif /* _BOOT_H_ */
