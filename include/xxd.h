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

#ifndef _XXD_H_
#define _XXD_H_

/*
 * Print a hex dump of a given memory address
 * <data>  - start address to get data for printing
 * <len>   - stop after printing <len> octets
 * <cols>  - format <cols> octets per line
 * <chunk> - read by <chunk> bytes and separate the output of every
 *           <chunk> bytes (two hex characters each) by a whitespace
 */
int xxd(const void *data, size_t len, size_t cols, size_t chunk);

#endif /* _XXD_H_ */
