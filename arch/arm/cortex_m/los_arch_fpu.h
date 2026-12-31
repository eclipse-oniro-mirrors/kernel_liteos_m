/*
 * Copyright (c) 2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 *    of conditions and the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 *    to endorse or promote products derived from this software without specific prior written
 *    permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#ifndef _LOS_ARCH_FPU_H
#define _LOS_ARCH_FPU_H

/* LOS_ARCH_FPU_LAZY_STACK: PendSV saves the callee-saved FP registers only for tasks with FP state. */

#if defined(__ARMCC_VERSION) && (__ARMCC_VERSION < 6000000)
#if defined(__TARGET_FPU_VFP)
#define LOS_ARCH_FPU_USED 1
#endif
#elif defined(__ICCARM__) || defined(__IASMARM__)
#if defined(__ARMVFP__) || defined(__ARM_FP__)
#define LOS_ARCH_FPU_USED 1
#endif
#else /* GNU as / Clang / armclang v6+ */
#if defined(__ARM_FP)
#define LOS_ARCH_FPU_USED 1
#endif
#endif

#if defined(LOS_ARCH_FPU_USED) && defined(LOSCFG_ARCH_FPU_LAZY_STACK)
#define LOS_ARCH_FPU_LAZY_STACK 1
#endif

#endif /* _LOS_ARCH_FPU_H */
