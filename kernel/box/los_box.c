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

#include "los_typedef.h"
#include "los_task_pri.h"
#include "los_memory.h"
#include "los_memory_pri.h"
#include "securec.h"
#include "los_debug.h"
#include "los_box_pri.h"
#include "los_box_param.h"
#ifdef LOSCFG_DYNLOAD_XIP
#include "asm/memmap_config.h"
#endif
#if defined(LOSCFG_BOX) && defined(LOSCFG_BASE_CORE_SWTMR)
#include "los_swtmr.h"
#include "los_swtmr_usr_pri.h"
#endif
#if defined(LOSCFG_BOX) && (LOSCFG_BASE_IPC_EVENT == 1)
#include "los_event_sid.h"
#endif
#if defined(LOSCFG_BOX) && defined(LOSCFG_BASE_IPC_CONDVAR)
#include "los_condvar_pri.h"
#endif
#include "los_sec_pri.h"
#if defined(LOSCFG_FS_VFS)
#include "vfs_files.h"          /* OsVfsBoxFilesReset（box 销毁时清理 fd 表） */
#endif
#include "los_interrupt.h"
#include "los_exc.h"
#ifdef LOSCFG_BASE_IPC_MUX
#include "los_mux_pri.h"
#endif
#ifdef LOSCFG_BASE_IPC_SEM
#include "los_sem_pri.h"
#include "los_queue_pri.h"
#endif
#ifdef LOSCFG_BASE_IPC_SHMEM
#include "los_shmem_pri.h"
#endif

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

LITE_OS_SEC_USER_RO_DATA volatile UINT64 g_usrTickCount = 0;

LosBoxCB *g_boxCBArr = NULL;
SysMemLayout *g_sysMemLayout = NULL;

LosBoxCB *OsGetCurBoxCB(VOID)
{
    if ((g_curBoxId & OS_KERNEL_BOX) == OS_KERNEL_BOX) {
        return NULL;
    }
    LOS_ASSERT(g_curBoxId < LOSCFG_BASE_BOX_MAX_LIMIT);
    return &g_boxCBArr[g_curBoxId];
}

STATIC UINT32 OsBoxResTaskInit(const LosBoxCB *box);

STATIC UINT32 OsBoxDataBssInit(const LosBoxCB *box)
{
    const BoxMemLayout *ptr = NULL;
    UINT32 idx;

    for (idx = 0; idx < OS_BOX_MEM_LAYOUT_NUM; idx++) {
        ptr = &box->layout[idx];
        if ((ptr->boxDataLoadStartAddr != 0) && (ptr->boxDataLoadSize != 0)) {
            if (memcpy_s((VOID *)ptr->boxDataStartAddr,
                (UINT32)(((UINTPTR)ptr->boxDataEndAddr - (UINTPTR)ptr->boxDataStartAddr) -
                    (UINTPTR)ptr->boxBssSize - (UINTPTR)ptr->boxMemPoolSize),
                (const VOID *)ptr->boxDataLoadStartAddr, ptr->boxDataLoadSize) != EOK) {
                return LOS_ERRNO_BOX_MEMCPY_ERR;
            }
        }
        if ((ptr->boxBssSize != 0) &&
            (ptr->boxBssStartAddr >= ptr->boxDataStartAddr) &&
            ((UINTPTR)ptr->boxBssSize <= ptr->boxDataEndAddr) &&
            (ptr->boxBssStartAddr <= (ptr->boxDataEndAddr - ptr->boxBssSize))) {
            (VOID)memset_s((VOID *)ptr->boxBssStartAddr, ptr->boxBssSize, 0, ptr->boxBssSize);
        }
    }
    return LOS_OK;
}

STATIC UINT32 OsBoxEnvBuild(LosBoxCB *boxCB, UINT32 *taskId)
{
    TSK_INIT_PARAM_S tskInitParam = {0};
    UINT32 ret;
    VOID *stack = NULL;

    if (!BOX_IS_NOLOAD(boxCB->boxStatus)) {
        ret = OsBoxDataBssInit(boxCB);
        if (ret != LOS_OK) {
            return ret;
        }
    }
    ret = OsBoxResInit(boxCB);
    if (ret != LOS_OK) {
        return ret;
    }
    LOS_ListInit(&boxCB->taskCBList);
    tskInitParam.pfnTaskEntry = boxCB->boxEntryTask;
    tskInitParam.pcName = boxCB->entryTaskName;
    tskInitParam.uwStackSize = boxCB->entryTaskStackSize;
    tskInitParam.usTaskPrio = boxCB->entryTaskPrio;
    stack = (VOID *)boxCB->stack;
    ret = OsFirstBoxTaskCreate(taskId, &tskInitParam, stack, boxCB);
    if (ret != LOS_OK) {
        BOX_SET_INIT_STATUS(boxCB->boxStatus, OS_BOX_UNINIT);
        return LOS_ERRNO_BOX_TSK_INIT_ERR;
    }
    return LOS_OK;
}

STATIC UINT32 OsBoxResAddrCheck(UINTPTR address, UINTPTR size, UINTPTR start, UINTPTR end)
{
    if ((address < start) || (address > end) || (end <= size) || (address > (end - size))) {
        return LOS_NOK;
    }
    return LOS_OK;
}

STATIC_INLINE BOOL OsBoxResParmChk(const LosBoxCB *box)
{
    return ((UINTPTR)(box->boxResStackList) == 0) || ((UINTPTR)(box->boxResTaskList) == 0) ||
           (box->boxResTaskNum == 0);
}

STATIC UINT32 OsBoxResTaskInit(const LosBoxCB *box)
{
    if (OsBoxResParmChk(box)) {
        return LOS_ERRNO_BOX_INVALID_ADDR;
    }
    if (OsBoxResAddrCheck((UINTPTR)(box->boxResTaskList), sizeof(LosTaskCB) * box->boxResTaskNum,
        box->boxResStartAddr, box->boxResEndAddr) != LOS_OK) {
        return LOS_ERRNO_BOX_INVALID_ADDR;
    }
    if (OsBoxResAddrCheck((UINTPTR)(box->boxResStackList), sizeof(LosTaskStack) * box->boxResTaskNum,
        box->boxResStartAddr, box->boxResEndAddr) != LOS_OK) {
        return LOS_ERRNO_BOX_INVALID_ADDR;
    }
    (VOID)memset(box->boxResStackList, 0, sizeof(LosTaskStack) * box->boxResTaskNum);
    (VOID)memset(box->boxResTaskList, 0, sizeof(LosTaskCB) * box->boxResTaskNum);
    return OsBoxTaskInit(box->boxId, (LosTaskCB *)(box->boxResTaskList),
        (LosTaskStack *)(box->boxResStackList), box->boxResTaskNum);
}

UINT32 OsBoxInit(LosBoxCB * const userBoxArr, SysMemLayout * const sysMemLayoutArr)
{
    UINT32 i;
    UINT32 ret;

    if ((userBoxArr == NULL) || (sysMemLayoutArr == NULL)) {
        return LOS_NOK;
    }

    g_boxCBArr = userBoxArr;
    g_sysMemLayout = sysMemLayoutArr;

    for (i = 0; i < LOSCFG_BASE_BOX_MAX_LIMIT; i++) {
        LosBoxCB *boxCB = &userBoxArr[i];
        UINT32 taskID;
        UINT32 idx;

        if (boxCB->boxEntryTask == NULL) {
            continue;
        }

        ret = OsGetBoxAndSetStatus(boxCB->boxId, &boxCB);
        if (ret != LOS_OK) {
            return ret;
        }

        for (idx = 0; idx < OS_BOX_MEM_LAYOUT_NUM; idx++) {
            BoxMemLayout *ptr = &boxCB->layout[idx];
            ptr->boxDataLoadSize = (UINT32)(ptr->boxDataLoadEndAddr - ptr->boxDataLoadStartAddr);
            ptr->boxBssSize = (UINT32)(ptr->boxBssEndAddr - ptr->boxBssStartAddr);
            ptr->boxMemPoolSize =
                (UINT32)((UINTPTR)ptr->boxMemPoolEndAddr - (UINTPTR)ptr->boxMemPoolAddr);
        }

        ret = OsBoxEnvBuild(boxCB, &taskID);
        if (ret != LOS_OK) {
            return ret;
        }
    }

    return LOS_OK;
}


STATIC_INLINE UINT32 OsCheckValidTextWithBox(UINTPTR address, UINT32 len, const LosBoxCB *boxCB)
{
    const BoxMemLayout *boxMem = NULL;
    const SysMemLayout *sysMem = NULL;
    UINT32 idx;

    for (idx = 0; idx < OS_BOX_MEM_LAYOUT_NUM; idx++) {
        boxMem = &boxCB->layout[idx];
        sysMem = &g_sysMemLayout[idx];
        if ((address >= boxMem->boxTextStartAddr) &&
            (len <= boxMem->boxTextEndAddr) &&
            (address <= (boxMem->boxTextEndAddr - len))) {
            return LOS_OK;
        }
        if ((address >= sysMem->sysUsrTextStartAddr) &&
            (len <= sysMem->sysUsrTextEndAddr) &&
            (address <= (sysMem->sysUsrTextEndAddr - len))) {
            return LOS_OK;
        }
    }
    return LOS_NOK;
}

STATIC_INLINE UINT32 OsCheckValidDataWithBox(UINTPTR address, UINT32 len, const LosBoxCB *boxCB)
{
    const BoxMemLayout *boxMem = NULL;
    const SysMemLayout *sysMem = NULL;
    UINT32 idx;

    for (idx = 0; idx < OS_BOX_MEM_LAYOUT_NUM; idx++) {
        boxMem = &boxCB->layout[idx];
        sysMem = &g_sysMemLayout[idx];
        if ((address >= boxMem->boxDataStartAddr) &&
            (len <= boxMem->boxDataEndAddr) &&
            (address <= (boxMem->boxDataEndAddr - len))) {
            return LOS_OK;
        }
        if ((address >= sysMem->sysUsrDataStartAddr) &&
            (len <= sysMem->sysUsrDataEndAddr) &&
            (address <= (sysMem->sysUsrDataEndAddr - len))) {
            return LOS_OK;
        }
    }
    return LOS_NOK;
}

STATIC_INLINE UINT32 OsCheckValidRodataWithBox(UINTPTR address, UINT32 len, const LosBoxCB *boxCB)
{
    const BoxMemLayout *boxMem = NULL;
    const SysMemLayout *sysMem = NULL;
    UINT32 idx;

    for (idx = 0; idx < OS_BOX_MEM_LAYOUT_NUM; idx++) {
        boxMem = &boxCB->layout[idx];
        sysMem = &g_sysMemLayout[idx];
        if ((address >= boxMem->boxRodataStartAddr) &&
            (len <= boxMem->boxRodataEndAddr) &&
            (address <= (boxMem->boxRodataEndAddr - len))) {
            return LOS_OK;
        }
        if ((address >= sysMem->sysUsrRodataStartAddr) &&
            (len <= sysMem->sysUsrRodataEndAddr) &&
            (address <= (sysMem->sysUsrRodataEndAddr - len))) {
            return LOS_OK;
        }
    }
    return LOS_NOK;
}

STATIC_INLINE UINT32 OsCheckValidStack(UINTPTR address, UINT32 len, const LosTaskCB *taskCB)
{
#ifdef LOSCFG_TASK_STACK_REUSE
    if ((address >= (UINTPTR)taskCB->userStackPointer) &&
        (len <= taskCB->stackSize) &&
        (address <= (taskCB->topOfStack + taskCB->stackSize - len))) {
        return LOS_OK;
    }
#else
    (VOID)address;
    (VOID)len;
    (VOID)taskCB;
#endif
    return LOS_NOK;
}

UINT32 OsCheckValidAddrWithSection(UINTPTR address, UINT32 len, const LosBoxCB *boxCB)
{
    if (boxCB == NULL) {
        return LOS_NOK;
    }
    if (OsCheckValidTextWithBox(address, len, boxCB) == LOS_OK) {
        return LOS_OK;
    }
    if (OsCheckValidDataWithBox(address, len, boxCB) == LOS_OK) {
        return LOS_OK;
    }
    return LOS_NOK;
}

UINT32 OsCheckValidAddrWithBox(UINTPTR address, UINT32 len)
{
    const LosTaskCB *taskCB = OsCurrTaskGet();
    const LosBoxCB *boxCB = OsGetCurBoxCB();
    if (OsCheckValidAddrWithSection(address, len, boxCB) == LOS_OK) {
        return LOS_OK;
    }
    if (OsCheckValidStack(address, len, taskCB) == LOS_OK) {
        return LOS_OK;
    }
    return LOS_NOK;
}

UINT32 OsCheckValidTextAddr(UINTPTR address, UINT32 len)
{
    const LosBoxCB *boxCB = OsGetCurBoxCB();
    if (OS_INT_ACTIVE || IS_TRUST_CONTEXT(boxCB) || OS_EXC_ACTIVE) {
        if (address == (UINTPTR)NULL) {
            return LOS_NOK;
        }
        return LOS_OK;
    }
    if (OsCheckValidTextWithBox(address, len, boxCB) == LOS_OK) {
        return LOS_OK;
    }
    return LOS_NOK;
}

UINT32 OsCheckValidRodataAddr(UINTPTR address, UINT32 len)
{
    const LosBoxCB *boxCB = OsGetCurBoxCB();
    if (OS_INT_ACTIVE || IS_TRUST_CONTEXT(boxCB) || OS_EXC_ACTIVE) {
        if (address == (UINTPTR)NULL) {
            return LOS_NOK;
        }
        return LOS_OK;
    }
    if (OsCheckValidRodataWithBox(address, len, boxCB) == LOS_OK) {
        return LOS_OK;
    }
#ifdef LOSCFG_DYNLOAD_XIP
    if ((address >= (UINTPTR)COMMON_FLASH_BASE) &&
        (address < (UINTPTR)(COMMON_FLASH_BASE + COMMON_FLASH_SIZE)) &&
        (len <= (UINTPTR)(COMMON_FLASH_BASE + COMMON_FLASH_SIZE) - address)) {
        return LOS_OK;
    }
#endif
    return LOS_NOK;
}

UINT32 OsCheckValidPoolAddr(UINTPTR address, UINT32 len)
{
    const LosBoxCB *boxCB = OsGetCurBoxCB();
    UINT32 idx;
    if (OS_INT_ACTIVE || IS_TRUST_CONTEXT(boxCB) || OS_EXC_ACTIVE) {
        if (address == (UINTPTR)NULL) {
            return LOS_NOK;
        }
        return LOS_OK;
    }
    for (idx = 0; idx < OS_BOX_MEM_LAYOUT_NUM; idx++) {
        if (address >= (UINTPTR)boxCB->layout[idx].boxMemPoolAddr &&
            (address + len) <= ((UINTPTR)boxCB->layout[idx].boxMemPoolAddr +
                                boxCB->layout[idx].boxMemPoolSize)) {
            break;
        }
    }
    if (idx == OS_BOX_MEM_LAYOUT_NUM) {
        return LOS_NOK;
    }
    return LOS_OK;
}

UINT32 OsCheckValidDataAddr(UINTPTR address, UINT32 len)
{
    const LosTaskCB *taskCB = OsCurrTaskGet();
    const LosBoxCB *boxCB = OsGetCurBoxCB();
    if (OS_INT_ACTIVE || IS_TRUST_CONTEXT(boxCB) || OS_EXC_ACTIVE) {
        if (address == (UINTPTR)NULL) {
            return LOS_NOK;
        }
        return LOS_OK;
    }
    if (OsCheckValidDataWithBox(address, len, boxCB) == LOS_OK) {
        return LOS_OK;
    }
    if (OsCheckValidStack(address, len, taskCB) == LOS_OK) {
        return LOS_OK;
    }
    return LOS_NOK;
}

UINT32 OsCheckValidAddr(UINTPTR address, UINT32 len)
{
    const LosBoxCB *boxCB = OsGetCurBoxCB();
    if (OS_INT_ACTIVE || IS_TRUST_CONTEXT(boxCB) || OS_EXC_ACTIVE) {
        if (address == (UINTPTR)NULL) {
            return LOS_NOK;
        }
        return LOS_OK;
    }
    if (OsCheckValidAddrWithBox(address, len) == LOS_OK) {
        return LOS_OK;
    }
    return LOS_NOK;
}

UINT32 OsCopyFromUser(VOID *to, const VOID *from, UINT32 size)
{
    if ((to == NULL) || (size == 0)) {
        return LOS_NOK;
    }
    if (!LOS_IN_KERNEL) {
        return LOS_NOK;
    }
    if ((OsCheckValidDataAddr((UINTPTR)from, size) != LOS_OK) &&
        (OsCheckValidRodataAddr((UINTPTR)from, size) != LOS_OK)) {
        return LOS_NOK;
    }
    (VOID)memcpy(to, from, size);
    return LOS_OK;
}

UINT32 OsCopyToUser(VOID *to, const VOID *from, UINT32 size)
{
    if ((from == NULL) || (size == 0)) {
        return LOS_NOK;
    }
    if (!LOS_IN_KERNEL) {
        return LOS_NOK;
    }
    if (OsCheckValidDataAddr((UINTPTR)to, size) != LOS_OK) {
        return LOS_NOK;
    }
    (VOID)memcpy(to, from, size);
    return LOS_OK;
}

UINT32 OsStrlenFromUser(const CHAR *src, UINT32 count)
{
    UINTPTR address = (UINTPTR)src;
    UINT32 i;

    if ((src == NULL) || (count == 0U)) {
        return 0;
    }
    for (i = 0; i < count; ++i, ++address) {
        if ((OsCheckValidDataAddr(address, 1U) != LOS_OK) &&
            (OsCheckValidRodataAddr(address, 1U) != LOS_OK)) {
            return 0;
        }
        if (*(const CHAR *)address == '\0') {
            return i;
        }
    }
    return count + 1U;
}

#ifdef LOSCFG_BASE_IPC_EVENT
STATIC UINT32 OsBoxResEventInit(const LosBoxCB *box)
{
    UINT32 ret;

    if (OsBoxEventListInit(box->boxId) != LOS_OK) {
        return LOS_ERRNO_BOX_BOXID_ERR;
    }
    if (box->boxResEvtNum == 0) {
        return LOS_OK;
    }
    if (OsBoxResAddrCheck((UINTPTR)(box->boxResEvtList),
                          sizeof(LosEventCB) * box->boxResEvtNum,
                          box->boxResStartAddr, box->boxResEndAddr) != LOS_OK) {
        return LOS_ERRNO_BOX_INVALID_ADDR;
    }
    if (OsBoxResAddrCheck((UINTPTR)(box->boxResEvtEntityList), sizeof(EntityObj) * box->boxResEvtNum,
        box->boxResStartAddr, box->boxResEndAddr) != LOS_OK) {
        return LOS_ERRNO_BOX_INVALID_ADDR;
    }
    (VOID)memset(box->boxResEvtList, 0, sizeof(LosEventCB) * box->boxResEvtNum);
    (VOID)memset(box->boxResEvtEntityList, 0, sizeof(EntityObj) * box->boxResEvtNum);
    ret = OsBoxEventInit((EntityObj *)box->boxResEvtEntityList, (LosEventCB *)box->boxResEvtList,
                         box->boxResEvtNum, box->boxId);
    if (ret != LOS_OK) {
        return ret;
    }
    return LOS_OK;
}
#endif

#ifdef LOSCFG_BASE_IPC_CONDVAR
STATIC UINT32 OsBoxResCondInit(const LosBoxCB *box)
{
    UINT32 ret;

    if (OsBoxCondListInit(box->boxId) != LOS_OK) {
        return LOS_ERRNO_BOX_BOXID_ERR;
    }
    if (box->boxResCondNum == 0) {
        return LOS_OK;
    }
    if (OsBoxResAddrCheck((UINTPTR)(box->boxResCondList),
                          sizeof(LosCondVarCB) * box->boxResCondNum,
                          box->boxResStartAddr, box->boxResEndAddr) != LOS_OK) {
        return LOS_ERRNO_BOX_INVALID_ADDR;
    }
    if (OsBoxResAddrCheck((UINTPTR)(box->boxResCondEntityList), sizeof(EntityObj) * box->boxResCondNum,
        box->boxResStartAddr, box->boxResEndAddr) != LOS_OK) {
        return LOS_ERRNO_BOX_INVALID_ADDR;
    }
    (VOID)memset(box->boxResCondList, 0, sizeof(LosCondVarCB) * box->boxResCondNum);
    (VOID)memset(box->boxResCondEntityList, 0, sizeof(EntityObj) * box->boxResCondNum);
    ret = OsBoxCondInit((EntityObj *)box->boxResCondEntityList,
                        (LosCondVarCB *)box->boxResCondList,
                        box->boxResCondNum, box->boxId);
    if (ret != LOS_OK) {
        return ret;
    }
    return LOS_OK;
}
#endif

#ifdef LOSCFG_BASE_IPC_MUX
STATIC UINT32 OsBoxResMuxInit(const LosBoxCB *box)
{
    UINT32 ret;
    if (OsBoxMuxListInit(box->boxId) != LOS_OK) {
        return LOS_ERRNO_BOX_BOXID_ERR;
    }
    if (box->boxResMuxNum == 0) {
        return LOS_OK;
    }
    if (OsBoxResAddrCheck((UINTPTR)(box->boxResMuxList), sizeof(LosMuxCB) * box->boxResMuxNum,
        box->boxResStartAddr, box->boxResEndAddr) != LOS_OK) {
        return LOS_ERRNO_BOX_INVALID_ADDR;
    }
    if (OsBoxResAddrCheck((UINTPTR)(box->boxResMuxEntityList), sizeof(EntityObj) * box->boxResMuxNum,
        box->boxResStartAddr, box->boxResEndAddr) != LOS_OK) {
        return LOS_ERRNO_BOX_INVALID_ADDR;
    }
    (VOID)memset(box->boxResMuxList, 0, sizeof(LosMuxCB) * box->boxResMuxNum);
    (VOID)memset(box->boxResMuxEntityList, 0, sizeof(EntityObj) * box->boxResMuxNum);
    ret = OsBoxMuxInit((EntityObj *)box->boxResMuxEntityList, (LosMuxCB *)box->boxResMuxList,
                       box->boxResMuxNum, box->boxId);
    if (ret != LOS_OK) {
        return ret;
    }
    return LOS_OK;
}
#endif

#ifdef LOSCFG_BASE_IPC_QUEUE
STATIC UINT32 OsBoxResQueInit(const LosBoxCB *box)
{
    UINT32 ret;

    if (OsBoxQueueListInit(box->boxId) != LOS_OK) {
        return LOS_ERRNO_BOX_BOXID_ERR;
    }
    if (box->boxResQueNum == 0) {
        return LOS_OK;
    }
    if (OsBoxResAddrCheck((UINTPTR)(box->boxResQueList), sizeof(LosQueueCB) * box->boxResQueNum,
        box->boxResStartAddr, box->boxResEndAddr) != LOS_OK) {
        return LOS_ERRNO_BOX_INVALID_ADDR;
    }
    if (OsBoxResAddrCheck((UINTPTR)(box->boxResQueEntityList), sizeof(EntityObj) * box->boxResQueNum,
        box->boxResStartAddr, box->boxResEndAddr) != LOS_OK) {
        return LOS_ERRNO_BOX_INVALID_ADDR;
    }
    (VOID)memset(box->boxResQueList, 0, sizeof(LosQueueCB) * box->boxResQueNum);
    (VOID)memset(box->boxResQueEntityList, 0, sizeof(EntityObj) * box->boxResQueNum);
    ret = OsBoxQueueInit((EntityObj *)box->boxResQueEntityList, (LosQueueCB *)box->boxResQueList,
                         box->boxResQueNum, box->boxId);
    if (ret != LOS_OK) {
        return ret;
    }
    return LOS_OK;
}
#endif

#ifdef LOSCFG_BASE_IPC_SEM
STATIC UINT32 OsBoxResSemInit(const LosBoxCB *box)
{
    UINT32 ret;

    if (OsBoxSemListInit(box->boxId) != LOS_OK) {
        return LOS_ERRNO_BOX_BOXID_ERR;
    }
    if (box->boxResSemNum == 0) {
        return LOS_OK;
    }
    if (OsBoxResAddrCheck((UINTPTR)(box->boxResSemList), sizeof(LosSemCB) * box->boxResSemNum,
        box->boxResStartAddr, box->boxResEndAddr) != LOS_OK) {
        return LOS_ERRNO_BOX_INVALID_ADDR;
    }
    if (OsBoxResAddrCheck((UINTPTR)(box->boxResSemEntityList), sizeof(EntityObj) * box->boxResSemNum,
        box->boxResStartAddr, box->boxResEndAddr) != LOS_OK) {
        return LOS_ERRNO_BOX_INVALID_ADDR;
    }
    (VOID)memset(box->boxResSemList, 0, sizeof(LosSemCB) * box->boxResSemNum);
    (VOID)memset(box->boxResSemEntityList, 0, sizeof(EntityObj) * box->boxResSemNum);
    ret = OsBoxSemInit((EntityObj *)box->boxResSemEntityList, (LosSemCB *)box->boxResSemList,
                       box->boxResSemNum, box->boxId);
    if (ret != LOS_OK) {
        return ret;
    }
    return LOS_OK;
}
#endif

#ifdef LOSCFG_BASE_IPC_SHMEM
STATIC UINT32 OsBoxResShmInit(const LosBoxCB *box)
{
    if (box->boxResShmNum == 0) {
        return LOS_OK;
    }
    if (OsBoxResAddrCheck((UINTPTR)(box->boxResShmList), sizeof(LosShMemCB) * box->boxResShmNum,
        box->boxResStartAddr, box->boxResEndAddr) != LOS_OK) {
        return LOS_ERRNO_BOX_INVALID_ADDR;
    }
    if (OsBoxResAddrCheck((UINTPTR)(box->boxResShmEntityList), sizeof(EntityObj) * box->boxResShmNum,
        box->boxResStartAddr, box->boxResEndAddr) != LOS_OK) {
        return LOS_ERRNO_BOX_INVALID_ADDR;
    }
    (VOID)OsShMemListInit(box->boxId);
    (VOID)memset(box->boxResShmList, 0, sizeof(LosShMemCB) * box->boxResShmNum);
    (VOID)memset(box->boxResShmEntityList, 0, sizeof(EntityObj) * box->boxResShmNum);
    return OsShMemInit((EntityObj *)box->boxResShmEntityList, (LosShMemCB *)box->boxResShmList,
                       box->boxResShmNum, box->boxId);
}
#endif

#ifdef LOSCFG_BASE_CORE_SWTMR
STATIC UINT32 OsBoxResSwtInit(const LosBoxCB *box)
{
#if defined(LOSCFG_BOX) && defined(LOSCFG_BASE_CORE_SWTMR)
    UINT32 ret;

    if (box->boxResSwtNum == 0) {
        return LOS_OK;
    }
    if (OsBoxResAddrCheck((UINTPTR)(box->boxResSwtList),
                          sizeof(LosSwtmrCB) * box->boxResSwtNum,
                          box->boxResStartAddr, box->boxResEndAddr) != LOS_OK) {
        return LOS_ERRNO_BOX_INVALID_ADDR;
    }
    if (OsBoxResAddrCheck(box->boxResSwtQueue,
                          sizeof(UINTPTR) * box->boxResSwtQueueLen * 2U,
                          box->boxResStartAddr, box->boxResEndAddr) != LOS_OK) {
        return LOS_ERRNO_BOX_INVALID_ADDR;
    }
    ret = OsSwtmrUsrBoxInit(box->boxId, (LosSwtmrCB *)box->boxResSwtList,
                            box->boxResSwtNum, box->boxResSwtQueue,
                            box->boxResSwtQueueLen);
    if (ret != LOS_OK) {
        return ret;
    }
#endif
    (VOID)box;
    return LOS_OK;
}
#endif

#ifdef LOSCFG_COMPAT_POSIX_MQUEUE
STATIC UINT32 OsBoxResMQueueInit(const LosBoxCB *box)
{
    (VOID)box;
    return LOS_OK;
}
#endif

UINT32 OsBoxResInit(LosBoxCB *box)
{
    UINT32 ret;

    if (box->boxResStartAddr >= box->boxResEndAddr) {
        return LOS_ERRNO_BOX_INVALID_ADDR;
    }
    ret = OsBoxResTaskInit(box);
    if (ret != LOS_OK) {
        return ret;
    }
    ret = OS_SID_BOX_INIT(box);
    if (ret != LOS_OK) {
        return ret;
    }
#ifdef LOSCFG_BASE_IPC_EVENT
    ret = OsBoxResEventInit(box);
    if (ret != LOS_OK) {
        return ret;
    }
#endif
#ifdef LOSCFG_BASE_IPC_CONDVAR
    ret = OsBoxResCondInit(box);
    if (ret != LOS_OK) {
        return ret;
    }
#endif
#ifdef LOSCFG_BASE_IPC_MUX
    ret = OsBoxResMuxInit(box);
    if (ret != LOS_OK) {
        return ret;
    }
#endif
#ifdef LOSCFG_BASE_IPC_QUEUE
    ret = OsBoxResQueInit(box);
    if (ret != LOS_OK) {
        return ret;
    }
#endif
#ifdef LOSCFG_BASE_IPC_SEM
    ret = OsBoxResSemInit(box);
    if (ret != LOS_OK) {
        return ret;
    }
#endif
#ifdef LOSCFG_BASE_IPC_SHMEM
    ret = OsBoxResShmInit(box);
    if (ret != LOS_OK) {
        return ret;
    }
#endif
#ifdef LOSCFG_BASE_CORE_SWTMR
    ret = OsBoxResSwtInit(box);
    if (ret != LOS_OK) {
        return ret;
    }
#endif
#ifdef LOSCFG_COMPAT_POSIX_MQUEUE
    ret = OsBoxResMQueueInit(box);
    if (ret != LOS_OK) {
        return ret;
    }
#endif
    return LOS_OK;
}

UINT32 OsGetBoxAndSetStatus(UINT16 boxId, LosBoxCB **boxCB)
{
    UINT32 idx;
    UINT32 intSave;

    SCHEDULER_LOCK(intSave);
    for (idx = 0; idx < KERNEL_BOX_LIMIT; idx++) {
        if (boxId == g_boxCBArr[idx].boxId) {
            if (!BOX_IS_UNINIT(g_boxCBArr[idx].boxStatus)) {
                SCHEDULER_UNLOCK(intSave);
                return LOS_ERRNO_BOX_STATUS_ERR;
            }
            *boxCB = &g_boxCBArr[idx];
            break;
        }
    }
    if (idx >= KERNEL_BOX_LIMIT) {
        SCHEDULER_UNLOCK(intSave);
        return LOS_ERRNO_BOX_BOXID_ERR;
    }
    BOX_SET_INIT_STATUS((*boxCB)->boxStatus, OS_BOX_INITING);
    SCHEDULER_UNLOCK(intSave);
    return LOS_OK;
}

UINT32 OsBoxRestart(UINT16 boxId)
{
    UINT32 ret;
    UINT32 taskId;
    LosBoxCB *boxCB = NULL;

    ret = OsGetBoxAndSetStatus(boxId, &boxCB);
    if (ret != LOS_OK) {
        return ret;
    }
    return OsBoxEnvBuild(boxCB, &taskId);
}

VOID OsBoxDestroy(UINT16 boxId)
{
    LosBoxCB *boxCB = &g_boxCBArr[boxId];

    LOS_TaskLock();
    OsSIdDrvBoxIpcRelease(boxCB);
    OsSIdBoxResDestroy(boxCB);
    OsSwtmrDestroy(boxCB);
#if (LOSCFG_MEM_MUL_POOL == 1)
    OsBoxMulPoolHeadClear(boxId);
#endif
#if defined(LOSCFG_FS_VFS)
    OsVfsBoxFilesReset(boxId);
#endif
    OsTaskDestroy(boxCB);
    BOX_SET_INIT_STATUS(boxCB->boxStatus, OS_BOX_UNINIT);
    LOS_TaskUnlock();
}

VOID OsSIdDrvBoxIpcRelease(const LosBoxCB *boxCB)
{
    (VOID)boxCB;
}

/* must run BEFORE the box status drops to OS_BOX_UNINIT */
VOID OsSIdBoxResDestroy(const LosBoxCB *boxCB)
{
    SIdObj *sIdObj = NULL;
    UINT32 intSave;
    UINT32 i;

    if ((boxCB == NULL) || (boxCB->boxSIdPool == NULL) || (boxCB->boxSIdPoolSize == 0)) {
        return;
    }

    for (i = 0; i < boxCB->boxSIdPoolSize; i++) {
        sIdObj = &boxCB->boxSIdPool[i];
        if (sIdObj->sId == 0) {
            continue;
        }
        SCHEDULER_LOCK(intSave);
        OsSIdObjDelDo(sIdObj, boxCB->boxId, boxCB, OsSIdRecycleByDestroy);
        SCHEDULER_UNLOCK(intSave);
    }
}

VOID OsSwtmrDestroy(const LosBoxCB *boxCB)
{
#if defined(LOSCFG_BOX) && defined(LOSCFG_BASE_CORE_SWTMR)
    OsSwtmrDestroyUsr((VOID *)(UINTPTR)boxCB);
#else
    (VOID)boxCB;
#endif
}

#ifdef __cplusplus
}
#endif /* __cplusplus */
