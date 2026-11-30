/* ----------------------------------------------------------------------------
 * Copyright (c) HiSilicon (Shanghai) Technologies Co., Ltd. 2013-2020. All rights reserved.
 * Description: Tick
 * Author: Huawei LiteOS Team
 * Create: 2013-01-01
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 * conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 * of conditions and the following disclaimer in the documentation and/or other materials
 * provided with the distribution.
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 * to endorse or promote products derived from this software without specific prior written
 * permission.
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
 * --------------------------------------------------------------------------- */

#include "los_typedef.h"
#include "los_hwi_pri.h"
#ifdef LOSCFG_SYSTEM_MONITOR
#include "los_monitor_pri.h"
#endif
#include "los_printf_pri.h"
#include "los_box_pri.h"
#include "los_task_pri.h"
#include "los_exc.h"

/* written at run time: must stay in R2 (kernel-W/user-RO) */
LITE_OS_SEC_USER_RO_DATA UINT32  g_sysMode = SYS_MODE_DEFAULT_KERNEL;
LITE_OS_SEC_USER_RO_DATA UINTPTR g_boxLocalPool[OS_BOX_MEM_LAYOUT_NUM] = {0};
LITE_OS_SEC_USER_RO_DATA volatile UINT32 g_curBoxId = OS_KERNEL_BOX;
LITE_OS_SEC_USER_RO_DATA UINTPTR g_curPerBoxData = 0;

#ifdef __GNUC__
LITE_OS_SEC_USRROM_TEXT VOID __stack_chk_fail(VOID)
{
#ifdef LOSCFG_SYSTEM_MONITOR
    if (LOS_IN_KERNEL) {
        OsMonitorExcHook(OS_EXC_TYPE_STACK_FAULT);
    } else {
        (VOID)LOS_MonitorRaiseException(MONITOR_EXCEPTION_TYPE_STACK_FAULT);
    }
#endif
    if (LOS_IN_KERNEL) {
        LOS_PANIC("stack-protector: function stack is corrupted in: %p\n",
              __builtin_return_address(0));
    } else {
        PRINT_EXC("stack-protector: function stack is corrupted in: %p\n",
              __builtin_return_address(0));
    }
    for(;;) {

    }
}
#endif