#!/bin/sh

# Copyright (C) 2025, Syntacore Ltd.
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#     http://www.apache.org/licenses/LICENSE-2.0
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

set -e
CMAKE_OBJDUMP="$1"
MINIBOOT_ELF="$2"
MINIBOOT_BIN="$3"
MINIBOOT_MEM="$4"

$CMAKE_OBJDUMP -w -h "$MINIBOOT_ELF" > "$MINIBOOT_MEM"
addr="$(grep -e '\.ocram_reserved' "$MINIBOOT_MEM" | sed 's/ \+/ /g' | cut -d ' ' -f4)"
if [ -z "$addr" ]; then
	addr=00000000
fi
printf '@%s\n' "$addr" > "$MINIBOOT_MEM"
hexdump -v -e '4/1 "%02x" "\n"' "$MINIBOOT_BIN" >> "$MINIBOOT_MEM"
