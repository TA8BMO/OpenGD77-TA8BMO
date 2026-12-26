/*
 * Copyright (C) 2026 TA8BMO
 * License: LICENSE-TA8BMO.txt (SPDX-License-Identifier: LicenseRef-TA8BMO-1.0). Every firmware with this code, or a part of it,
 * shows "Based on TA8BMO All Mode - github.com/TA8BMO/OpenGD77-TA8BMO" on its Credits screen
 *
 * Redistribution and use in source and binary forms, with or without modification, are permitted provided that the
 * following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following
 *    disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the
 *    following disclaimer in the documentation and/or other materials provided with the distribution.
 * 3. Use of this source code or binary releases for commercial purposes is strictly forbidden. This includes, without
 *    limitation, incorporation in a commercial product or incorporation into a product or project which allows
 *    commercial use.
 *
 * THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED
 * TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL
 * THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING,
 * BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 */
#ifndef _OPENGD77_MEMGUARD_H_
#define _OPENGD77_MEMGUARD_H_

#include <stdbool.h>
#include <stdint.h>

// Memory guard (RAM plan, stage 0). Implemented in Core/Src/freertos.c, beside FreeRTOS's hooks:
//  - a task that runs out of stack (configCHECK_FOR_STACK_OVERFLOW 2) is recorded and the radio restarts, rather
//    than running on with the memory below that stack overwritten;
//  - a failed FreeRTOS allocation is recorded (the caller gets NULL, as before);
//  - the record is in CCM that a restart does not clear, and the Radio Infos Memory page shows it.
// The interrupt stack (the main stack) is painted at start-up; the free part of the gap between the end of .bss and
// the top of RAM is what neither it nor newlib's heap has reached.

typedef enum
{
	MEM_GUARD_FAULT_NONE = 0,
	MEM_GUARD_FAULT_STACK,   // a task's stack overflowed (the radio restarted)
	MEM_GUARD_FAULT_HEAP     // a FreeRTOS allocation failed
} memGuardFaultKind_t;

#define MEM_GUARD_NAME_LEN 16

void memGuardPaintMsp(void);              // main(), first thing
uint32_t memGuardGapFreeBytes(void);      // the largest run of the gap never written since start-up
memGuardFaultKind_t memGuardGetFault(char name[MEM_GUARD_NAME_LEN], uint32_t *count);   // the last one, and how many
void memGuardClearFault(void);

#endif
