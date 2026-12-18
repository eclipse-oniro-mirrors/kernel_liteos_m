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

#ifndef _LOS_LD_DLLIB_PRI_H
#define _LOS_LD_DLLIB_PRI_H

#include "los_ld_type_pri.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

#define MIN_ALIGN 4
extern INT32 LD_DlLoad(const SrcInfo *srcInfo, DlInfo *dlInfo, const VOID *args);
extern INT32 LD_ZipDlLoad(const SrcInfo *srcInfo, DlInfo *dlInfo, const VOID *args);
extern INT32 LD_DlMemLoad(const SrcInfo *srcInfo, DlInfo *dlInfo, const VOID *args);
extern VOID *LD_DynLoadModule(const SrcInfo *srcInfo, const CHAR *realPath,
                              const LD_MEM_CFG_S *cfg, DYN_LOAD_MODE mode);
#ifdef LOSCFG_DYNLOAD_DYN_FROM_MEM_STATIC
extern UINT32 LD_DynSizeGet(const CHAR *elfFileBuf, UINT32 bufLen, LD_MEM_CFG_S *cfg);
#endif
extern UINT32 ArchDynloadPrepare(VOID);
#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
extern UINT32 ArchDynloadFinish(DynModuleInfo *moduleHandle);
#endif
#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
extern UINT32 LD_BoxDlInfoPrepare(const LD_MEM_CFG_S *cfg);
extern VOID LD_UpdateDlStatus(UINT32 status);
#endif
#ifdef LOSCFG_DYNLOAD_SPLIT_LOAD
extern VOID LD_DlGotBaseSet(UINTPTR gotBase);
extern VOID LD_DlGotBaseClear(VOID);
extern UINTPTR LD_DlGotBaseGet(VOID);
#endif
typedef VOID (*InitFunc)(VOID);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* _LOS_LD_DLLIB_PRI_H */
