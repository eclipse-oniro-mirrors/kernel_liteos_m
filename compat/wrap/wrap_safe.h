#ifndef WRAP_SAFE_H
#define WRAP_SAFE_H

/* User/kernel-safe wrappers used by the isolated POSIX sources. In this
 * tree those sources are selected by LOSCFG_BOX; the old
 * LOSCFG_COMPAT_POSIX / LOSCFG_COMPAT_CMSIS guards are not defined here, so
 * gate on LOSCFG_BOX instead to keep the wrap symbols visible. */

#include "los_task_pri.h"
#include "los_memory.h"
#include "los_sem.h"
#include "los_box_pri.h"       /* LOS_IN_KERNEL (replaces OS_IN_KER_STATE) */

#ifdef LOSCFG_BASE_IPC_CONDVAR
#include "los_condvar_pri.h"
#endif

#ifdef LOSCFG_BASE_IPC_MUX
#include "los_mux_pri.h"       /* OsMuxCreate */
#endif

#ifdef __cplusplus
extern "C" {
#endif /* End of #ifdef __cplusplus */

#ifndef OS_IN_KER_STATE
#define OS_IN_KER_STATE LOS_IN_KERNEL
#endif

#ifdef LOSCFG_BASE_IPC_SEM
STATIC INLINE UINT32 WrapSemGetCount(UINT32 semId)
{
    INT32 count = 0;
    if (LOS_SemGetValue(semId, &count) != LOS_OK) {
        return 0;
    }
    return (UINT32)count;
}
#endif

STATIC INLINE UINT32 WrapTaskCreateOnly(UINT32 *tId, TSK_INIT_PARAM_S *taskInitParam,
    VOID **stackMem)
{
    if (OS_IN_KER_STATE) {
        if (stackMem != NULL) {
            return LOS_TaskKernelCreateOnlyStatic(tId, taskInitParam, stackMem);
        } else {
            return LOS_TaskCreateOnly(tId, taskInitParam);
        }
    } else {
        if (stackMem != NULL) {
            return LOS_TaskCreateOnlyStatic(tId, taskInitParam, stackMem);
        } else {
            return LOS_TaskCreateOnly(tId, taskInitParam);
        }
    }
}

STATIC INLINE UINT32 WrapTaskGetPriority(UINT32 taskId, UINT16 *priority)
{
    TSK_INFO_S taskinfo = {0};
    if (LOS_TaskInfoGet(taskId, &taskinfo) != LOS_OK) {
        return 0;
    }

    *priority = taskinfo.usTaskPrio;
    return LOS_OK;
}

STATIC INLINE UINT32 WrapTaskCreate(UINT32 *tId,
                                    TSK_INIT_PARAM_S *taskInitParam,
                                    VOID *stackMem)
{
    if (OS_IN_KER_STATE) {
        if (stackMem != NULL) {
            return LOS_TaskKernelCreateStatic(tId, taskInitParam, stackMem);
        } else {
            return LOS_TaskCreate(tId, taskInitParam);
        }
    } else {
        if (stackMem != NULL) {
            return LOS_TaskCreateStatic(tId, taskInitParam, stackMem);
        } else {
            return LOS_TaskCreate(tId, taskInitParam);
        }
    }
}

STATIC INLINE UINT32 WrapTaskDelete(UINT32 taskId, const VOID *value)
{
    return OsTaskDelete(taskId, (UINTPTR)value);
}

STATIC INLINE UINT32 WrapTaskGetState(UINT32 taskId, UINT16 *taskStatus)
{
    TSK_INFO_S taskinfo = {0};
    if (LOS_TaskInfoGet(taskId, &taskinfo) != LOS_OK) {
        return 0;
    }

    *taskStatus = taskinfo.usTaskStatus;
    return LOS_OK;
}

STATIC INLINE UINT32 WrapTaskGetStackSize(UINT32 taskId)
{
    TSK_INFO_S taskinfo = {0};
    if (LOS_TaskInfoGet(taskId, &taskinfo) != LOS_OK) {
        return 0;
    }

    return taskinfo.uwStackSize;
}

#ifdef LOSCFG_BASE_IPC_MUX
STATIC INLINE UINT32 WrapMuxCreate(UINT32 *sId, UINT32 attr)
{
    return OsMuxCreate(sId, attr);
}

STATIC INLINE UINT32 WrapMuxSetAttr(UINT32 sId, UINT32 protType, UINT32 protValue)
{
    return OsMuxSetAttr(sId, protType, protValue);
}
#endif

#ifdef LOSCFG_BASE_IPC_CONDVAR
STATIC INLINE UINT32 WrapCondVarCreate(UINT32 *sId)
{
    return OsCondVarCreate(sId);
}

STATIC INLINE UINT32 WrapCondVarDelete(UINT32 sId)
{
    return OsCondVarDelete(sId);
}

STATIC INLINE UINT32 WrapCondVarSignal(UINT32 sId, BOOL isBroadcast)
{
    return OsCondVarSignal(sId, isBroadcast);
}

STATIC INLINE UINT32 WrapCondVarWait(UINT32 sId, UINT32 mutexId, UINT32 absTicks)
{
    return OsCondVarWait(sId, mutexId, absTicks);
}
#endif

#ifdef __cplusplus
}
#endif /* End of #ifdef __cplusplus */

#endif
