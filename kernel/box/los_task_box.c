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
#include "los_task.h"
#include "los_memory.h"
#include "los_box_pri.h"
#ifdef LOSCFG_DYNLOAD_SPLIT_LOAD
#include "los_ld_macro_pri.h"
#ifdef LOSCFG_DYNLOAD_XIP
#include "asm/memmap_config.h"
#endif
#endif
#include "los_sec_pri.h"
#include "los_err.h"
#include "los_printf.h"
#include "los_priqueue_pri.h"
#ifdef LOSCFG_BASE_IPC_SHMEM
#include "los_shmem_pri.h"
#endif

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

LosTaskCB *g_boxTaskCBArray[LOSCFG_BASE_BOX_MAX_LIMIT];
LOS_DL_LIST g_boxFreeTask[LOSCFG_BASE_BOX_MAX_LIMIT];
STATIC LOS_DL_LIST g_boxFreeKerStackList[LOSCFG_BASE_BOX_MAX_LIMIT];

UINT32 OsBoxTaskInit(UINT16 boxId, LosTaskCB *taskList, LosTaskStack *stackList, UINT32 taskNum)
{
    UINT32 idx;

    if (boxId >= LOSCFG_BASE_BOX_MAX_LIMIT) {
        return LOS_ERRNO_TSK_ID_INVALID;
    }
    if ((taskList == NULL) || (stackList == NULL) || (taskNum == 0)) {
        return LOS_ERRNO_TSK_PTR_NULL;
    }

    LOS_ListInit(&g_boxFreeTask[boxId]);
    LOS_ListInit(&g_boxFreeKerStackList[boxId]);
    g_boxTaskCBArray[boxId] = taskList;
    for (idx = 0; idx < taskNum; idx++) {
        taskList[idx].taskStatus = OS_TASK_STATUS_UNUSED;
        taskList[idx].taskId = OS_BOX_SET_ID(boxId, idx);
        LOS_ListTailInsert(&g_boxFreeTask[boxId], &taskList[idx].pendList);
        LOS_ListTailInsert(&g_boxFreeKerStackList[boxId], &stackList[idx].pendList);
    }
    return LOS_OK;
}

BOOL OsBoxTaskIdCheckInvalid(UINT32 taskId)
{
    LosBoxCB *boxCB = NULL;
    UINT32 boxId;

    if (OS_TASK_ID_IS_KER(taskId)) {
        return (OS_TSK_GET_INDEX(taskId) >= g_taskMaxNum) ? TRUE : FALSE;
    }
    boxId = OS_BOX_GET_BID(taskId);
    if (boxId >= LOSCFG_BASE_BOX_MAX_LIMIT) {
        return TRUE;
    }
    if (g_boxTaskCBArray[boxId] == NULL) {
        return TRUE;
    }
    boxCB = &g_boxCBArr[boxId];
    if (boxCB->boxStatus == OS_BOX_UNINIT) {
        return TRUE;
    }
    return (OS_BOX_GET_ID(taskId) >= boxCB->boxResTaskNum) ? TRUE : FALSE;
}

UINT32 OsTaskIdPermCheck(UINT32 taskId)
{
    LosBoxCB *curBox = OsGetCurBoxCB();

    if (curBox == NULL) {
        return LOS_OK;
    }
    if (OS_TASK_ID_IS_KER(taskId) || (OS_BOX_GET_BID(taskId) != curBox->boxId)) {
        return LOS_ERRNO_TSK_ID_PERM_ERR;
    }
    return LOS_OK;
}

/*
 * 用户栈水位：创建时 [栈底, 初始 SP) 已填 OS_TASK_STACK_INIT（见
 * OsBoxTskUserStackInit），用户态向下用栈会覆盖底纹。这里从栈底往上扫到第一
 * 处非 INIT，即本任务历史最深处 —— 与内核栈 OsGetTaskWaterLine 同一原理。
 * 用户栈没有栈顶 magic（用户态可写），所以不做溢出判定，越界由 MPU 的
 * DACCVIOL 报出。扫描上限取 userStackPointer（用户态 SP 的最后记账值），
 * 正在运行的任务可能比实时 SP 略浅，因此结果是"已观测到的最深处"。
 */
UINT32 OsBoxUsrStackWaterLine(const LosTaskCB *taskCB)
{
    UINTPTR base = taskCB->userTopOfStack;
    UINTPTR top = base + taskCB->userStackSize;
    UINTPTR limit = (UINTPTR)taskCB->userStackPointer;
    const UINTPTR *ptr = (const UINTPTR *)base;

    if ((taskCB->userStackSize == 0U) || (limit < base) || (limit > top)) {
        return taskCB->userStackSize;
    }
    while (((UINTPTR)ptr < limit) && (*ptr == (UINTPTR)OS_TASK_STACK_INIT)) {
        ptr++;
    }
    return (UINT32)(top - (UINTPTR)ptr);
}

UINT32 OsBoxTaskGetFreeTaskCB(LosTaskCB **taskCB, const LosBoxCB *boxCB)
{
    LOS_DL_LIST *freeTask = &g_boxFreeTask[boxCB->boxId];

    if (LOS_ListEmpty(freeTask)) {
        return LOS_ERRNO_TSK_TCB_UNAVAILABLE;
    }
    *taskCB = OS_TCB_FROM_PENDLIST(LOS_DL_LIST_FIRST(freeTask));
    LOS_ListDelete(LOS_DL_LIST_FIRST(freeTask));
    return LOS_OK;
}

VOID OsBoxTaskFreeUsedTaskCB(LosTaskCB *taskCB, const LosBoxCB *boxCB)
{
    LOS_ListAdd(&g_boxFreeTask[boxCB->boxId], &taskCB->pendList);
}

/* the pool node EMBEDS the stack: alloc returns node->stack, and the node is recovered as (LosTaskStack *)topOfStack */
VOID *OsBoxKernelStackAlloc(const LosBoxCB *boxCB, UINT32 stackSize)
{
    LOS_DL_LIST *node = NULL;
    LosTaskStack *stack = NULL;

    (VOID)stackSize;
    if (LOS_ListEmpty(&g_boxFreeKerStackList[boxCB->boxId])) {
        return NULL;
    }
    node = LOS_DL_LIST_FIRST(&g_boxFreeKerStackList[boxCB->boxId]);
    LOS_ListDelete(node);
    stack = LOS_DL_LIST_ENTRY(node, LosTaskStack, pendList);
    return (VOID *)stack->stack;
}

VOID OsBoxKernelStackFree(LosTaskCB *taskCB)
{
    LosTaskStack *stack = (LosTaskStack *)(VOID *)taskCB->topOfStack;

    LOS_ListTailInsert(&g_boxFreeKerStackList[OS_BOX_GET_BID(taskCB->taskId)], &stack->pendList);
}

VOID OsBoxKernelStackFreeNode(VOID *stackBase, const LosBoxCB *boxCB)
{
    LosTaskStack *stack = (LosTaskStack *)stackBase;

    LOS_ListAdd(&g_boxFreeKerStackList[boxCB->boxId], &stack->pendList);
}

VOID OsBoxUserStackRecycle(LosTaskCB *taskCB)
{
    LosBoxCB *boxCB = &g_boxCBArr[OS_BOX_GET_BID(taskCB->taskId)];
    UINTPTR *stackList = (UINTPTR *)boxCB->boxResRecycleStackList;

    if (stackList == NULL) {
        LOS_Panic("BoxID: 0x%x, boxResRecycleStackList is NULL\n", boxCB->boxId);
    }
    if (boxCB->boxResRecycleStackNum >= boxCB->boxResTaskNum) {
        LOS_Panic("BoxID: 0x%x, boxResRecycleStackNum is overflow:%u\n",
                  boxCB->boxId, boxCB->boxResRecycleStackNum);
    }
    stackList[boxCB->boxResRecycleStackNum] = taskCB->userTopOfStack;
    boxCB->boxResRecycleStackNum++;
}

VOID OsTaskBoxCBInitDefault(LosTaskCB *taskCB)
{
    /* Clear the BOX field family on every TCB (re)use: a stale user stack
     * pointer would resume a recycled task on the previous owner's stack
     * (refs OsTaskCBInit). */
    taskCB->userStackPointer = NULL;
    taskCB->userTopOfStack = 0;
    taskCB->userStackSize = 0;
    taskCB->curBoxId = (UINT8)OS_KERNEL_BOX;
}

UINT32 OsTaskCreateTCBGet(LosTaskCB **taskCB, const VOID *boxPtr)
{
    if (boxPtr != NULL) {
        return OsBoxTaskGetFreeTaskCB(taskCB, (const LosBoxCB *)boxPtr);
    }
    if (LOS_ListEmpty(&g_losFreeTask)) {
        return LOS_ERRNO_TSK_TCB_UNAVAILABLE;
    }
    *taskCB = OS_TCB_FROM_PENDLIST(LOS_DL_LIST_FIRST(&g_losFreeTask));
    LOS_ListDelete(LOS_DL_LIST_FIRST(&g_losFreeTask));
    return LOS_OK;
}

VOID OsTaskCreateTCBRewind(LosTaskCB *taskCB, const VOID *boxPtr)
{
    if (boxPtr != NULL) {
        OsBoxTaskFreeUsedTaskCB(taskCB, (const LosBoxCB *)boxPtr);
        return;
    }
    LOS_ListAdd(&g_losFreeTask, &taskCB->pendList);
}

/* MUST run BEFORE OsTaskStackFree clears topOfStack and the security memset */
VOID OsTaskResRelease(LosTaskCB *taskCB, UINT32 taskId)
{
    if (OS_TASK_ID_IS_KER(taskId)) {
        return;
    }
    OsBoxTaskNameRelease(taskId);
    LOS_ListDelete(&taskCB->boxTaskList);
    OsBoxKernelStackFree(taskCB);
    if (taskCB->staticStack == 0) {
        OsBoxUserStackRecycle(taskCB);
    }
#ifdef LOSCFG_BASE_IPC_SHMEM
    /* Drop the mapping while boxCB is still valid; the MPU region follows on the next task switch. */
    if (taskCB->shmSId != 0) {
        (VOID)OsShmDetach(taskCB);
    }
#endif
    taskCB->userTopOfStack = 0;
    taskCB->userStackSize = 0;
    taskCB->userStackPointer = NULL;
    taskCB->boxCB = NULL;
}

/* MUST run AFTER the security memset in OsTaskStackFree */
VOID OsTaskTCBRecycle(LosTaskCB *taskCB, UINT32 taskId)
{
    if (!OS_TASK_ID_IS_KER(taskId)) {
        LOS_ListAdd(&g_boxFreeTask[OS_BOX_GET_BID(taskId)], &taskCB->pendList);
    } else {
        LOS_ListAdd(&g_losFreeTask, &taskCB->pendList);
    }
}

BOOL OsTaskBoxDelRunDefer(LosTaskCB *taskCB)
{
    if (OS_TASK_ID_IS_KER(taskCB->taskId)) {
        return FALSE;
    }
    LOS_ListTailInsert(&g_taskRecycleList, &taskCB->pendList);
    return TRUE;
}

STATIC UINT32 OsBoxEntryTaskCheck(const LosBoxCB *boxCB, const TSK_INIT_PARAM_S *initParam)
{
    UINTPTR entry = (UINTPTR)initParam->pfnTaskEntry;
    UINT32 idx;

    if ((initParam->pfnTaskEntry == NULL) || (initParam->pcName == NULL)) {
        return LOS_ERRNO_TSK_PTR_NULL;
    }
    for (idx = 0; idx < OS_BOX_MEM_LAYOUT_NUM; idx++) {
        const BoxMemLayout *boxMem = &boxCB->layout[idx];
        const SysMemLayout *sysMem = &g_sysMemLayout[idx];
        if (((entry >= boxMem->boxTextStartAddr) && (entry < boxMem->boxTextEndAddr)) ||
            ((entry >= sysMem->sysUsrTextStartAddr) && (entry < sysMem->sysUsrTextEndAddr))) {
            break;
        }
    }
    if (idx == OS_BOX_MEM_LAYOUT_NUM) {
        return LOS_ERRNO_TSK_ID_INVALID;
    }
    if (initParam->usTaskPrio > OS_TASK_PRIORITY_LOWEST) {
        return LOS_ERRNO_TSK_PRIOR_ERROR;
    }
    return LOS_OK;
}

UINT32 OsUsrTaskCreateOnly(UINT32 *taskId, TSK_INIT_PARAM_S *initParam, VOID *usrTopStack,
                           LosBoxCB *boxCB, BOOL taskStackType)
{
    UINT32 ret;
    UINT32 intSave;
    UINT32 userStackSize = initParam->uwStackSize;
    VOID *kernelStack = NULL;
    LosTaskCB *taskCB = NULL;
    VOID *usrStackSP = NULL;

    if (!OsBoxUserStackSizeValid(userStackSize)) {
        return LOS_ERRNO_TSK_STKSZ_TOO_SMALL;
    }
    kernelStack = OsBoxKernelStackAlloc(boxCB, LOSCFG_USR_THREAD_KERNEL_STACK_SIZE);
    if (kernelStack == NULL) {
        return LOS_ERRNO_TSK_NO_MEMORY;
    }

    initParam->uwStackSize = LOSCFG_USR_THREAD_KERNEL_STACK_SIZE;
    ret = OsTaskCreateOnly(taskId, initParam, kernelStack, TRUE, (const VOID *)boxCB);
    initParam->uwStackSize = userStackSize;
    if (ret != LOS_OK) {
        OsBoxKernelStackFreeNode(kernelStack, boxCB);
        return ret;
    }

    taskCB = OS_TCB_FROM_TID(*taskId);
    usrStackSP = OsBoxTskUserStackInit(taskCB, usrTopStack, userStackSize);

    SCHEDULER_LOCK(intSave);
    taskCB->userStackPointer = usrStackSP;
    taskCB->userTopOfStack = (UINTPTR)usrTopStack;
    taskCB->userStackSize = userStackSize;
    taskCB->staticStack = (taskStackType == STACK_TYPE_STATIC) ? 1 : 0;
    taskCB->boxCB = (VOID *)boxCB;
    taskCB->curBoxId = (UINT8)boxCB->boxId;
#ifdef LOSCFG_DYNLOAD_SPLIT_LOAD
    OsBoxTskSetRegByGot(usrStackSP, GET_DL_INFO(boxCB->boxId)->gotBase);
#endif
    taskCB->taskStatus |= OS_TASK_STATUS_INUSER;
    LOS_ListInit(&taskCB->boxTaskList);
    LOS_ListAdd(&boxCB->taskCBList, &taskCB->boxTaskList);
    SCHEDULER_UNLOCK(intSave);
    return LOS_OK;
}

UINT32 OsFirstBoxTaskCreate(UINT32 *taskId, TSK_INIT_PARAM_S *initParam, VOID *topStack, LosBoxCB *boxCB)
{
    UINT32 ret;

    if (boxCB == NULL) {
        return LOS_ERRNO_TSK_PTR_NULL;
    }

    ret = OsBoxEntryTaskCheck(boxCB, initParam);
    if (ret != LOS_OK) {
        return ret;
    }

    ret = OsUsrTaskCreateOnly(taskId, initParam, topStack, boxCB, STACK_TYPE_STATIC);
    if (ret != LOS_OK) {
        return ret;
    }
    BOX_SET_INIT_STATUS(boxCB->boxStatus, OS_BOX_INIT);
    return LOS_TaskResume(*taskId);
}

#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
STATIC BOOL OsUsrTaskDlCheck(UINTPTR entry, const LosBoxCB *boxCB)
{
#ifdef LOSCFG_DYNLOAD_SPLIT_LOAD
#ifdef LOSCFG_DYNLOAD_XIP
    return (entry >= (UINTPTR)COMMON_TEXT_END) &&
           (entry < (UINTPTR)(COMMON_FLASH_BASE + COMMON_FLASH_SIZE));
#else
    const BoxDlInfo *dlInfo = &boxCB->dlInfo;
    UINTPTR dlCodeStart = dlInfo->bgCodeStart;
    UINTPTR dlCodeEnd = dlCodeStart + (UINTPTR)dlInfo->bgCodeSize;
    return (dlCodeStart != 0) && (entry >= dlCodeStart) && (entry < dlCodeEnd);
#endif
#else
    const BoxDlInfo *dlInfo = &boxCB->dlInfo;
    UINTPTR dlRegionStart = dlInfo->bgRegionStart;
    UINTPTR dlRegionEnd = dlRegionStart + (UINTPTR)dlInfo->bgRegionSize;
    return (dlRegionStart != 0) && (entry >= dlRegionStart) && (entry < dlRegionEnd);
#endif
}
#define OS_USR_TSK_DL_CHECK(entry, boxCB)   OsUsrTaskDlCheck((entry), (boxCB))
#else
#define OS_USR_TSK_DL_CHECK(entry, boxCB)   (FALSE)
#endif

STATIC UINT32 OsUsrTaskCreateParamCheck(const TSK_INIT_PARAM_S *initParam, const VOID *usrTopStack,
                                        const LosBoxCB *boxCB)
{
    const BoxMemLayout *layout = &boxCB->layout[0];
    UINTPTR entry = (UINTPTR)initParam->pfnTaskEntry;
    UINTPTR base = (UINTPTR)usrTopStack;
    UINT32 idx;

    if ((entry == 0) || (initParam->pcName == NULL) || (usrTopStack == NULL)) {
        return LOS_ERRNO_TSK_PTR_NULL;
    }
    if (initParam->usTaskPrio > OS_TASK_PRIORITY_LOWEST) {
        return LOS_ERRNO_TSK_PRIOR_ERROR;
    }
    if (initParam->uwStackSize < LOSCFG_BASE_CORE_TSK_MIN_STACK_SIZE) {
        return LOS_ERRNO_TSK_STKSZ_TOO_SMALL;
    }
    for (idx = 0; idx < OS_BOX_MEM_LAYOUT_NUM; idx++) {
        const BoxMemLayout *boxMem = &boxCB->layout[idx];
        const SysMemLayout *sysMem = &g_sysMemLayout[idx];
        if (((entry >= boxMem->boxTextStartAddr) && (entry < boxMem->boxTextEndAddr)) ||
            ((entry >= sysMem->sysUsrTextStartAddr) && (entry < sysMem->sysUsrTextEndAddr)) ||
            OS_USR_TSK_DL_CHECK(entry, boxCB)) {
            break;
        }
    }
    if (idx == OS_BOX_MEM_LAYOUT_NUM) {
        return LOS_ERRNO_TSK_ID_INVALID;
    }
    if (((base | initParam->uwStackSize) & (LOSCFG_STACK_POINT_ALIGN_SIZE - 1U)) != 0U) {
        return LOS_ERRNO_TSK_STKSZ_NOT_ALIGN;
    }
    if ((base < layout->boxDataStartAddr) || (base >= layout->boxDataEndAddr) ||
        (initParam->uwStackSize > layout->boxDataEndAddr - base)) {
        return LOS_ERRNO_TSK_ID_INVALID;
    }
    return LOS_OK;
}

STATIC UINT32 OsTaskCreateRuntime(UINT32 *taskId, TSK_INIT_PARAM_S *initParam, VOID *usrTopStack,
                                  BOOL stackType, BOOL resume, BOOL fromUser)
{
    LosBoxCB *boxCB = OsGetCurBoxCB();
    TSK_INIT_PARAM_S localParam;
    UINT32 newTaskId;
    UINT32 ret;

    if ((boxCB == NULL) || (taskId == NULL) || (initParam == NULL) || (usrTopStack == NULL)) {
        return LOS_ERRNO_TSK_PTR_NULL;
    }
    if (fromUser) {
        ret = OsBoxTaskCreateParamCheck(taskId, &initParam, &localParam);
        if (ret != LOS_OK) {
            return ret;
        }
    }
    ret = OsUsrTaskCreateParamCheck(initParam, usrTopStack, boxCB);
    if (ret != LOS_OK) {
        return ret;
    }
    if (fromUser && (stackType == STACK_TYPE_DYNAMIC) &&
        (OsCheckValidPoolAddr((UINTPTR)usrTopStack, initParam->uwStackSize) != LOS_OK)) {
        return LOS_ERRNO_TSK_ID_INVALID;
    }
    ret = OsUsrTaskCreateOnly(&newTaskId, initParam, usrTopStack, boxCB, stackType);
    if (ret != LOS_OK) {
        return ret;
    }
    /* The output slot was checked before allocating the task. Always resume
     * the ID returned by the kernel, even if user storage subsequently changes. */
    if (fromUser) {
        OsBoxTaskNameKeep(newTaskId, OS_TCB_FROM_TID(newTaskId), initParam->pcName);
    }
    *taskId = newTaskId;
    return resume ? LOS_TaskResume(newTaskId) : LOS_OK;
}

UINT32 OsTaskCreateStaticDo(UINT32 *taskId, TSK_INIT_PARAM_S *initParam, VOID *usrTopStack)
{
    /* Called by LOS_TaskCreateOnlyStatic: the user-parameter checks run here,
     * and LOS_TaskCreateStatic resumes the task once this returns LOS_OK. */
    return OsTaskCreateRuntime(taskId, initParam, usrTopStack, STACK_TYPE_STATIC, FALSE,
                               OsBoxHasUserParams());
}

UINT32 OsTaskKernelCreateDynamicDo(UINT32 *taskId, TSK_INIT_PARAM_S *initParam, VOID *topStack)
{
    return OsTaskCreateRuntime(taskId, initParam, topStack, STACK_TYPE_DYNAMIC, FALSE, FALSE);
}

UINT32 OsTaskCreateOnlyDynamic(UINT32 *taskId, TSK_INIT_PARAM_S *initParam, VOID *usrTopStack)
{
    return OsTaskCreateRuntime(taskId, initParam, usrTopStack, STACK_TYPE_DYNAMIC, FALSE, OsBoxHasUserParams());
}

VOID *OsTaskGetRecycleStack(VOID)
{
    UINT32 intSave;
    UINT32 stackNum;
    VOID *ret = NULL;
    UINTPTR *stackList;
    LosBoxCB *boxCB = OsGetCurBoxCB();

    if (boxCB == NULL) {
        return NULL;
    }
    stackList = (UINTPTR *)boxCB->boxResRecycleStackList;
    if (stackList == NULL) {
        return NULL;
    }
    SCHEDULER_LOCK(intSave);
    stackNum = boxCB->boxResRecycleStackNum;
    if (stackNum > 0) {
        ret = (VOID *)(stackList[stackNum - 1U]);
        stackList[stackNum - 1U] = (UINTPTR)NULL;
        boxCB->boxResRecycleStackNum--;
    }
    SCHEDULER_UNLOCK(intSave);
    return ret;
}

/* boxCB must not be the current box */
VOID OsTaskDestroy(LosBoxCB *boxCB)
{
    LosTaskCB *delTask;

    if (boxCB == NULL) {
        return;
    }
    while (!LOS_ListEmpty(&boxCB->taskCBList)) {
        delTask = LOS_DL_LIST_ENTRY(boxCB->taskCBList.pstNext, LosTaskCB, boxTaskList);
        if (delTask->boxCB != boxCB || OS_TASK_IS_JOINABLE(delTask) ||
            OsTaskDelete(delTask->taskId, 0) != LOS_OK ||
            boxCB->taskCBList.pstNext == &delTask->boxTaskList) {
            LOS_Panic("BOX: task teardown made no progress");
        }
    }
}

LITE_OS_SEC_TEXT_MINOR VOID OsTaskPriModify(LosTaskCB *taskCB, UINT16 priority)
{
    if (taskCB == NULL) {
        return;
    }
    
    if (taskCB->priority == priority) {
        return;
    }

    if ((taskCB->taskStatus & OS_TASK_STATUS_READY) != 0) {
        OsPriQueueDequeue(&taskCB->pendList);
        taskCB->priority = priority;
        OsPriQueueEnqueue(&taskCB->pendList, taskCB->priority, PRI_QUEUE_TAIL);
    } else {
        taskCB->priority = priority;
    }
}

#ifdef __cplusplus
}
#endif /* __cplusplus */
