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

#ifndef _IT_LOS_BOX_H
#define _IT_LOS_BOX_H

#include "osTest.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */

VOID ItLosBox001(VOID);
VOID ItLosBox002(VOID);
VOID ItLosBox003(VOID);
VOID ItLosBox004(VOID);
VOID ItLosBox005(VOID);
VOID ItLosBox006(VOID);
VOID ItLosBox007(VOID);
VOID ItLosBox008(VOID);
VOID ItLosBox009(VOID);
VOID ItLosBox010(VOID);
VOID ItLosBox011(VOID);
VOID ItLosBox012(VOID);
VOID ItLosBox013(VOID);
#ifdef LOSCFG_BASE_MEM_NODE_SIZE_CHECK
VOID ItLosBox014(VOID);
#endif
#if defined(LOSCFG_FS_VFS)
/* fs syscall backends, kernel-context direct (RISCV 分发表无 FS 条目): fs/It_los_box_019.c */
VOID ItLosBox019(VOID);
#endif

/* arch/risc-v/box glue cases (BoxMpuSwitch dispatch-asm 镜像路径 + OsBoxOffsetsEmit 发射器), kernel-context direct: arch/It_los_box_020/021.c */
VOID ItLosBox020(VOID);
VOID ItLosBox021(VOID);

/* Board box lifecycle cases (M6Z-BB, ported from the demo): churn first,
 * then destroy/restart - the restart re-creates the box entry, so the usr
 * phase still finds boxB parked and ready. */
VOID ItLosBox015(VOID);
VOID ItLosBox016(VOID);

#if (LOSCFG_TEST_BOX_USR_EXT == 1)
/* Extension cases: 017 is called by osTest.c after the usr phase (the decoy task must first exist), 018 by ItSuiteLosBox(). */
VOID ItLosBox017(VOID);
VOID ItLosBox018(VOID);
#endif

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */

#endif /* _IT_LOS_BOX_H */
