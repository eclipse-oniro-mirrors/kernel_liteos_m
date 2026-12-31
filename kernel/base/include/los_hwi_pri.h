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

#ifndef _LOS_HWI_PRI_H
#define _LOS_HWI_PRI_H

#include "los_interrupt.h"
#include "los_list.h"
#include "los_spinlock.h"
#include "los_percpu_pri.h"
#ifdef LOSCFG_HWI_BOTTOM_HALF
#include "los_task.h"
#include "los_event.h"
#endif

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/**
 * @ingroup los_hwi_private
 * Per-IRQ interrupt handle form.
 *
 * Each IRQ has one HwiHandleInfo as the dispatch-table node. The table is
 * kernel-owned (kernel/base/los_hwi.c); per-arch vector entries (HalInterrupt
 * / IrqEntry, or the controller driver's HwiControllerOps.handleIrq) call
 * OsIntHandle(hwiNum) which operates on
 * this table, so the dispatch body (g_intCount bookkeeping, hooks, pre/post,
 * handler call, respCount increment) lives once in the kernel instead of
 * being copy-pasted across ~17 per-variant HalInterrupt files.
 *
 * @par Attention:
 * <ul>
 * <li>hook: the interrupt handler (NULL when the IRQ is not created).</li>
 * <li>registerInfo: handler arg (pDevId, or the HWI_IRQ_PARAM_S * under
 *     LOSCFG_HWI_ARG_TWO, not copied, valid until LOS_HwiDelete); 0 if none.
 *     0 always dispatches the no-arg hook(), so arg-form handlers must
 *     register a non-NULL irqParam (the != 0 anchor).</li>
 * <li>respCount: number of times this IRQ has been dispatched
 *     (read via LOS_HwiRespCntGet, cleared on create; only present when
 *     LOSCFG_IRQ_RESP_COUNT is 1).</li>
 * <li>shareMode: reserved (currently always 0). Union'd with registerInfo:
 *     it must stay 0 or the registerInfo != 0 anchor misfires.</li>
 * </ul>
 */
typedef struct HwiHandleInfo {
    HWI_PROC_FUNC hook;
    union {
        HWI_ARG_T shareMode;
        HWI_ARG_T registerInfo;
    };
#ifdef LOSCFG_SHARED_IRQ
    struct HwiHandleInfo *next;                /* next handler in shared IRQ chain */
#endif
#ifdef LOSCFG_IRQ_RESP_COUNT
    UINT32 respCount;
#endif
} HwiHandleInfo;

#ifdef LOSCFG_SHARED_IRQ
STATIC INLINE VOID OsHwiShareNextReset(HwiHandleInfo *hwiForm)
{
    hwiForm->next = NULL;
}
#else
STATIC INLINE VOID OsHwiShareNextReset(HwiHandleInfo *hwiForm)
{
    (VOID)hwiForm;
}
#endif

/**
 * @ingroup los_hwi_private
 * The kernel-owned interrupt handle form table.
 *
 * Defined by the arch port (risc-v: arch/risc-v/common/los_common_interrupt.c)
 * and indexed by hwiNum. Per-arch dispatch entries call OsIntHandle to
 * dispatch against this table; archs with a hardware vector table keep it
 * separately as g_hwiForm.
 */
extern HwiHandleInfo g_hwiHandleForm[];

extern UINT32 g_intCount[LOSCFG_KERNEL_CORE_NUM];

#ifdef LOSCFG_KERNEL_SMP
extern SPIN_LOCK_S g_hwiSpin;
#define HWI_LOCK(state)       LOS_SpinLockSave(&g_hwiSpin, &(state))
#define HWI_UNLOCK(state)     LOS_SpinUnlockRestore(&g_hwiSpin, (state))
#else
#define HWI_LOCK(state)       ((state) = LOS_IntLock())
#define HWI_UNLOCK(state)     LOS_IntRestore(state)
#endif

#ifdef LOSCFG_HWI_BOTTOM_HALF
#define HWI_BH_EVENT_MASK  0x01

#ifdef LOSCFG_KERNEL_SMP
extern SPIN_LOCK_S g_hwiBottomHalfSpin;
#define HWI_BH_LOCK(state)    LOS_SpinLockSave(&g_hwiBottomHalfSpin, &(state))
#define HWI_BH_UNLOCK(state)  LOS_SpinUnlockRestore(&g_hwiBottomHalfSpin, (state))
#else
#define HWI_BH_LOCK(state)    ((state) = LOS_IntLock())
#define HWI_BH_UNLOCK(state)  LOS_IntRestore(state)
#endif

typedef struct {
    LOS_DL_LIST entry;
    HWI_BOTTOM_HALF_FUNC workFunc;
    VOID *data;
} HwiBhworkItem;

/**
 * @ingroup los_hwi_private
 * @brief Initialize the interrupt bottom half subsystem.
 *
 * Creates the bottom half task + work list + event. Registered via
 * LOS_SYS_INIT(LEVEL_KERNEL, SYNC_3) in los_hwi.c.
 */
extern UINT32 OsHwiBottomHalfInit(VOID);
#endif

extern UINT32 OsHwiInit(VOID);

/**
 * @ingroup los_hwi_private
 * @brief Kernel-level interrupt dispatch entry.
 *
 * @par Description:
 * Called by the per-arch vector entry (e.g. arm/csky/xtensa HalInterrupt,
 * riscv32: the controller driver's HwiControllerOps.handleIrq) with the active IRQ number and the already
 * resolved per-IRQ dispatch node. The arch entry resolves the node out of
 * its own g_hwiHandleForm (indexed consistently with its vector-table
 * convention) and passes it in, so the kernel never bare-indexes the
 * dispatch table itself (kernel-owned). Performs the arch-independent
 * dispatch body: ISR enter/exit hooks, pre/post interrupt hooks,
 * handler call, and respCount increment (read via LOS_HwiRespCntGet).
 * Implementation in kernel/base/los_hwi.c.
 *
 * @par Attention:
 * Per-arch quirks (e.g. xtensa HwiClear before the handler, csky
 * HalIrqEndCheckNeedSched, arm RUNSTOP SCR scrub) stay in the per-arch
 * vector entry around the OsIntHandle call.
 *
 * @param hwiNum      [IN] The hardware interrupt number.
 * @param handleForm  [IN] Pointer to the per-IRQ HwiHandleInfo dispatch node.
 */
extern VOID OsIntHandle(HWI_HANDLE_T hwiNum, HwiHandleInfo *handleForm);

extern VOID OsIntEntry(VOID);

#ifdef LOSCFG_DEBUG_TOOLS
extern UINT32 OsGetHwiFormCnt(UINT32 index);
extern CHAR *OsGetHwiFormName(UINT32 index);
extern BOOL OsHwiIsCreated(UINT32 index);
#endif

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* _LOS_HWI_PRI_H */
