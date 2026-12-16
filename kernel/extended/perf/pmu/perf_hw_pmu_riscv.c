/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of
 *    conditions and the following disclaimer in the documentation and/or other materials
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

#include <stdarg.h>
#include <stddef.h>

#include "los_typedef.h"
#include "los_perf_pri.h"
#include "perf_pmu_pri.h"
#include "arch/pmu.h"

/*
 * The RISC-V hardware PMU driver (OsHwPmuInit / OsPerfCheckEventCount / ...) is the closed
 * pmu.c.obj of the fbb SDK. It reads the structures below at fixed offsets baked in when it
 * was built, so any layout change here must be checked against that object.
 */
_Static_assert((sizeof(Pmu) == 24) && (offsetof(Pmu, current) == 4), "perf Pmu layout mismatch");
_Static_assert(sizeof(HwPmu) == 64, "perf HwPmu layout mismatch");
_Static_assert(sizeof(Event) == 40, "perf Event layout mismatch");
_Static_assert(offsetof(PerfEvent, nr) == 280, "perf PerfEvent layout mismatch");
_Static_assert(offsetof(LosTaskCB, pc) == 108, "LosTaskCB.pc offset mismatch");
_Static_assert(offsetof(LosTaskCB, fp) == 112, "LosTaskCB.fp offset mismatch");

#if !defined(LOSCFG_LIB_LIBC)
extern VOID LkDprintf(const CHAR *fmt, va_list ap);

/* The closed driver logs through the fbb-style dprintf(fmt, ...). */
__attribute__((weak)) int dprintf(const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    LkDprintf(fmt, ap);
    va_end(ap);
    return 0;
}
#endif
