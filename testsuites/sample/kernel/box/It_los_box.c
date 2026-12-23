/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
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

#include "osTest.h"
#include "It_los_box.h"

VOID ItSuiteLosBox(VOID)
{
#ifdef LOSCFG_TEST_KERNEL_BOX
    ItLosBox001();
    ItLosBox002();
    ItLosBox003();
    ItLosBox004();
    ItLosBox005();
    ItLosBox006();
    ItLosBox007();
    ItLosBox008();
    ItLosBox009();
    ItLosBox010();
    ItLosBox011();
    ItLosBox012();
    ItLosBox013();
#ifdef LOSCFG_BASE_MEM_NODE_SIZE_CHECK
    ItLosBox014();
#endif
#endif
#if (LOSCFG_TEST_BOX_USR_EXT == 1)
    /* ItLosBox017 is run by osTest.c after the usr phase. */
    ItLosBox018();
#endif
#if defined(LOSCFG_FS_VFS)
    /* fs syscall backends, kernel-context direct (RISCV 分发表无 FS 条目): fs/It_los_box_019.c，置于 015/016 生命周期对之前 */
    ItLosBox019();
#endif
    /* arch/risc-v/box glue (BoxMpuSwitch C else-arm + offsets emitter), kernel-context direct: arch/It_los_box_020/021.c */
    ItLosBox020();
    ItLosBox021();
#ifdef LOSCFG_TEST_KERNEL_BOX
    /* Board box lifecycle (M6Z-BB): churn, then destroy/restart. LAST on
     * purpose - the restart re-creates the boxB entry; anything after this
     * that creates a boxB task would share its stack with the re-parked
     * entry (g_boxbTestStack is single). */
    ItLosBox015();
    ItLosBox016();
#endif
}
