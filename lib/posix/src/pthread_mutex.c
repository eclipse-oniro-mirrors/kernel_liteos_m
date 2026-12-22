/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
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

#include <pthread.h>
#include "los_task_pri.h"
#include <time.h>
#include <securec.h>
#include "los_compiler.h"
#include "los_mux.h"
#include "los_mux_pri.h"
#include "errno.h"
#include "los_debug.h"
#include "los_hook.h"
#include "los_interrupt.h"
#include "los_sched.h"
#include "los_bitmap.h"
#include "los_sched_pri.h"
#ifdef LOSCFG_MUTEX_CREATE_TRACE
#include "los_arch.h"
#endif
#include "map_error.h"

/*
 * LOSCFG_POSIX_MUTEX_LAZY_INIT: let a mutex that lives in static storage but never
 * went through pthread_mutex_init initialize lazily on first use (magic == 0 counts
 * as uninitialized rather than as an invalid object).
 *
 * Default 1: POSIX requires a statically initialized mutex (including the all-zero
 * .bss form) to be directly usable, and the C++ runtime (libc++abi's
 * __cxa_guard_acquire) never initializes its guard lock either. Set to 0 to return
 * to the strict implementation (any magic != _MUX_MAGIC is EINVAL); that is for
 * comparison only, do not turn it off in a production config.
 */
#ifndef LOSCFG_POSIX_MUTEX_LAZY_INIT
#define LOSCFG_POSIX_MUTEX_LAZY_INIT    1
#endif

#define MUTEXATTR_TYPE_MASK   0x0FU
#define OS_SYS_NS_PER_MSECOND 1000000
#define OS_SYS_NS_PER_SECOND  1000000000

static inline int MapError(UINT32 err)
{
    switch (err) {
        case LOS_OK:
            return 0;
        case LOS_ERRNO_MUX_PEND_INTERR:
            return EPERM;
        case LOS_ERRNO_MUX_PEND_IN_LOCK:
            return EDEADLK;
        case LOS_ERRNO_MUX_PENDED:
        case LOS_ERRNO_MUX_UNAVAILABLE:
            return EBUSY;
        case LOS_ERRNO_MUX_TIMEOUT:
            return ETIMEDOUT;
        case LOS_ERRNO_MUX_ALL_BUSY:
            return EAGAIN;
        case LOS_ERRNO_MUX_INVALID:
        default:
            return EINVAL;
    }
}

int pthread_mutexattr_init(pthread_mutexattr_t *attr)
{
    if (attr == NULL) {
        return EINVAL;
    }

#if defined POSIX_MUTEX_DEFAULT_INHERIT
    attr->protocol    = PTHREAD_PRIO_INHERIT;
#elif defined POSIX_MUTEX_DEFAULT_PROTECT
    attr->protocol    = PTHREAD_PRIO_PROTECT;
#else
    attr->protocol    = PTHREAD_PRIO_NONE;
#endif
    attr->prioceiling = PTHREAD_PRIORITY_LOWEST;
    attr->type        = PTHREAD_MUTEX_DEFAULT;
    return ENOERR;
}

int pthread_mutexattr_gettype(const pthread_mutexattr_t *attr, int *outType)
{
    INT32 type;

    if ((attr == NULL) || (outType == NULL)) {
        return EINVAL;
    }

    type = (INT32)(attr->type & MUTEXATTR_TYPE_MASK);
    if ((type != PTHREAD_MUTEX_NORMAL) &&
        (type != PTHREAD_MUTEX_RECURSIVE) &&
        (type != PTHREAD_MUTEX_ERRORCHECK)) {
        return EINVAL;
    }

    *outType = type;

    return 0;
}

int pthread_mutexattr_settype(pthread_mutexattr_t *mutexAttr, int type)
{
    if (mutexAttr == NULL) {
        return EINVAL;
    }

    if (((unsigned)type != PTHREAD_MUTEX_NORMAL) &&
        ((unsigned)type != PTHREAD_MUTEX_RECURSIVE) &&
        ((unsigned)type != PTHREAD_MUTEX_ERRORCHECK)) {
        return EINVAL;
    }
    mutexAttr->type = (UINT8)((mutexAttr->type & ~MUTEXATTR_TYPE_MASK) | (UINT32)type);

    return 0;
}

int pthread_mutexattr_destroy(pthread_mutexattr_t *mutexAttr)
{
    if (mutexAttr == NULL) {
        return EINVAL;
    }

    (VOID)memset_s(mutexAttr, sizeof(pthread_mutexattr_t), 0, sizeof(pthread_mutexattr_t));

    return 0;
}


int pthread_mutexattr_setprotocol(pthread_mutexattr_t *attr, int protocol)
{
    if (attr == NULL) {
        return EINVAL;
    }

    switch (protocol) {
        case PTHREAD_PRIO_NONE:
        case PTHREAD_PRIO_INHERIT:
        case PTHREAD_PRIO_PROTECT:
            attr->protocol = (UINT8)protocol;
            return ENOERR;
        default:
            return EINVAL;
    }
}

int pthread_mutexattr_getprotocol(const pthread_mutexattr_t *attr, int *protocol)
{
    if ((attr != NULL) && (protocol != NULL)) {
        *protocol = attr->protocol;
    } else {
        return EINVAL;
    }

    return ENOERR;
}

int pthread_mutexattr_setprioceiling(pthread_mutexattr_t *attr, int prioceiling)
{
    if ((attr == NULL) ||
        (prioceiling < LOS_TASK_PRIORITY_HIGHEST) ||
        (prioceiling > LOS_TASK_PRIORITY_LOWEST)) {
        return EINVAL;
    }
    attr->prioceiling = (UINT8)prioceiling;

    return ENOERR;
}

int pthread_mutexattr_getprioceiling(const pthread_mutexattr_t *attr, int *prioceiling)
{
    if (attr == NULL) {
        return EINVAL;
    }

    if (prioceiling != NULL) {
        *prioceiling = attr->prioceiling;
    }

    return ENOERR;
}

int pthread_mutex_setprioceiling(pthread_mutex_t *mutex, int prioceiling, int *oldPrioceiling)
{
    INT32 ret;
    INT32 retLock;
    if ((mutex == NULL) ||
        (prioceiling < LOS_TASK_PRIORITY_HIGHEST) ||
        (prioceiling > LOS_TASK_PRIORITY_LOWEST)) {
        return EINVAL;
    }

    retLock = pthread_mutex_lock(mutex);
    if (retLock != ENOERR) {
        return retLock;
    }

    if (oldPrioceiling != NULL) {
        *oldPrioceiling = mutex->stAttr.prioceiling;
    }

    ret = pthread_mutexattr_setprioceiling(&mutex->stAttr, prioceiling);

    retLock = pthread_mutex_unlock(mutex);
    if ((ret == ENOERR) && (retLock != ENOERR)) {
        return retLock;
    }

    return ret;
}

int pthread_mutex_getprioceiling(const pthread_mutex_t *mutex, int *prioceiling)
{
    if ((mutex != NULL) && (prioceiling != NULL)) {
        *prioceiling = mutex->stAttr.prioceiling;
        return ENOERR;
    }
    return EINVAL;
}

/* Initialize mutex. If mutexAttr is NULL, use default attributes. */
int pthread_mutex_init(pthread_mutex_t *mutex, const pthread_mutexattr_t *mutexAttr)
{
    pthread_mutexattr_t useAttr;
    UINT32 muxHandle;
    UINT32 ret;

#ifdef LOSCFG_MUTEX_CREATE_TRACE
    UINTPTR regLR = ArchGetLr();
#endif

    if (mutex == NULL) {
        return EINVAL;
    }

    if (mutexAttr == NULL) {
        (VOID)pthread_mutexattr_init(&useAttr);
    } else {
        useAttr = *mutexAttr;
    }

    ret = LOS_MuxCreate(&muxHandle);
    if (ret != LOS_OK) {
        return MapError(ret);
    }

    mutex->stAttr = useAttr;
    mutex->handle = muxHandle;
    mutex->magic = _MUX_MAGIC; /* Publish magic last, after attributes and handle. */
#ifdef LOSCFG_MUTEX_CREATE_TRACE
    OsSetMutexCreateInfo(GET_MUX(mutex->handle), regLR);
#endif

    return 0;
}

int pthread_mutex_destroy(pthread_mutex_t *mutex)
{
    UINT32 intSave;
    UINT32 ret;

    if (mutex == NULL) {
        return EINVAL;
    }

    /*
     * Keep the check/delete/clear sequence atomic with respect to concurrent lazy
     * initialization, so no task can observe or recreate a half-destroyed object.
     * LOS_MuxDelete() hooks must not sleep, same constraint as OsMuxEnsureInit().
     */
    intSave = LOS_IntLock();
    if (mutex->magic != _MUX_MAGIC) {
        LOS_IntRestore(intSave);
        return EINVAL;
    }

    ret = LOS_MuxDelete(mutex->handle);
    if (ret != LOS_OK) {
        LOS_IntRestore(intSave);
        return MapError(ret);
    }
    mutex->magic = 0;
    mutex->handle = _MUX_INVALID_HANDLE;
    LOS_IntRestore(intSave);

    return 0;
}

STATIC UINT32 CheckMutexAttr(const pthread_mutexattr_t *attr)
{
    if (attr->type > PTHREAD_MUTEX_ERRORCHECK) {
        return LOS_NOK;
    }
    if (attr->prioceiling > LOS_TASK_PRIORITY_LOWEST) {
        return LOS_NOK;
    }
    if (attr->protocol > PTHREAD_PRIO_PROTECT) {
        return LOS_NOK;
    }

    return LOS_OK;
}

#if (LOSCFG_POSIX_MUTEX_LAZY_INIT == 1)
/* Lazy initialization of a mutex that lives in static storage but never went
 * through pthread_mutex_init.
 *
 * The typical source is the C++ runtime: libc++abi's __cxa_guard_acquire uses
 * GlobalStatic<LibcppMutex>::instance as the guard's protect lock, and that object
 * is value-initialized static storage (lands in .bss, all zero) that never passes
 * through pthread_mutex_init, so magic stays 0. The previous implementation judged
 * any magic != _MUX_MAGIC as EINVAL, so the first construction of every C++
 * function-local static failed to take the lock inside __cxa_guard_acquire and hit
 * abort_message("... failed to acquire mutex") -> abort -> LOS_Panic, freezing the
 * whole system in system_init_array. POSIX semantics require a statically
 * initialized (including all-zero) mutex to be directly usable; complete the
 * initialization once here.
 */
STATIC UINT32 OsMuxEnsureInit(pthread_mutex_t *mutex)
{
    UINT32 intSave;
    UINT32 ret;
    UINT32 newHandle = _MUX_INVALID_HANDLE;
    pthread_mutexattr_t useAttr;

    /*
     * Already initialized by pthread_mutex_init or PTHREAD_MUTEX_INITIALIZER, and the
     * kernel mux exists. magic is the publication flag and is written last, so it
     * must be checked before handle.
     */
    if ((mutex->magic == _MUX_MAGIC) && (mutex->handle != _MUX_INVALID_HANDLE)) {
        return 0;
    }

    /*
     * Slow path: serialize check-and-create in a single-core critical section.
     * LOS_MuxCreate() hooks must not sleep here; on SMP this needs a CAS state
     * machine or a dedicated spinlock instead of interrupt lock alone.
     */
    intSave = LOS_IntLock();
    if ((mutex->magic == _MUX_MAGIC) && (mutex->handle != _MUX_INVALID_HANDLE)) {
        LOS_IntRestore(intSave);
        return 0;
    }

    /*
     * Create into a local handle first: on failure the object remains
     * uninitialized and can be retried instead of keeping magic set with a stale
     * handle (0) that aliases a valid mux index.
     */
    ret = LOS_MuxCreate(&newHandle);
    if (ret != LOS_OK) {
        LOS_IntRestore(intSave);
        return MapError(ret);
    }

    /*
     * All-zero static object: fill in the POSIX defaults (a normal lock).
     * PTHREAD_MUTEX_INITIALIZER already carries usable attributes and only lacks
     * the kernel mux.
     */
    if (mutex->magic != _MUX_MAGIC) {
        (VOID)pthread_mutexattr_init(&useAttr);
        mutex->stAttr = useAttr;
    }
    mutex->handle = newHandle;
    mutex->magic = _MUX_MAGIC; /* Publish magic last, after attributes and handle. */
    LOS_IntRestore(intSave);

    return 0;
}
#endif

STATIC UINT32 OsMuxPreCheck(const pthread_mutex_t *mutex, const LosTaskCB *runTask)
{
#if (LOSCFG_POSIX_MUTEX_LAZY_INIT == 1)
    /* 
     * magic == 0 means "not initialized yet" and OsMuxEnsureInit completes it, so it
     * is not rejected here; any other value besides _MUX_MAGIC is still treated as an
     * invalid object.
     */
    if ((mutex == NULL) || ((mutex->magic != 0) && (mutex->magic != _MUX_MAGIC)) ||
#else
    if ((mutex == NULL) || (mutex->magic != _MUX_MAGIC) ||
#endif
        ((mutex->handle != _MUX_INVALID_HANDLE) && (GET_MUX_INDEX(mutex->handle) >= (UINT32)LOSCFG_BASE_IPC_MUX_LIMIT))) {
        return EINVAL;
    }

    if (OS_INT_ACTIVE) {
        return EPERM;
    }
    /* DO NOT recommend to use blocking API in system tasks */
    if ((runTask != NULL) && (runTask->taskFlags & OS_TASK_FLAG_SYSTEM)) {
        PRINT_DEBUG("Warning: DO NOT recommend to use %s in system tasks.\n", __FUNCTION__);
    }

    if (CheckMutexAttr(&mutex->stAttr) != LOS_OK) {
        return EINVAL;
    }

    return 0;
}

STATIC UINT32 OsMuxPendForPosix(pthread_mutex_t *mutex, UINT32 timeout)
{
    UINT32 intSave;
    LosMuxCB *muxPended = NULL;
    LosTaskCB *runningTask = NULL;
    UINT32 muxHandle = mutex->handle;
    LosTaskCB *owner = NULL;

    muxPended = GET_MUX(muxHandle);
    SCHEDULER_LOCK(intSave);

    if (muxPended->muxStat == LOS_UNUSED) {
        SCHEDULER_UNLOCK(intSave);
        OS_RETURN_ERROR(LOS_ERRNO_MUX_INVALID);
    }

    runningTask = (LosTaskCB *)OsCurrTaskGet();
    if (muxPended->muxCount == 0) {
        muxPended->muxCount++;
        muxPended->owner = runningTask;
        muxPended->priority = runningTask->priority;
        /* PRIO_PROTECT: raise owner priority to prioceiling */
        if ((runningTask->priority > mutex->stAttr.prioceiling) &&
            (mutex->stAttr.protocol == PTHREAD_PRIO_PROTECT)) {
            LOS_BitmapSet(&runningTask->priBitMap, runningTask->priority);
            (VOID)OsSchedPrioModify(runningTask, mutex->stAttr.prioceiling);
        }
        SCHEDULER_UNLOCK(intSave);
        OsHookCall(LOS_HOOK_TYPE_MUX_PEND, muxPended, timeout);
        return LOS_OK;
    }

    if ((muxPended->owner == runningTask) && (mutex->stAttr.type == PTHREAD_MUTEX_RECURSIVE)) {
        muxPended->muxCount++;
        SCHEDULER_UNLOCK(intSave);
        OsHookCall(LOS_HOOK_TYPE_MUX_PEND, muxPended, timeout);
        return LOS_OK;
    }

    if (!timeout) {
        SCHEDULER_UNLOCK(intSave);
        OS_RETURN_ERROR(LOS_ERRNO_MUX_UNAVAILABLE);
    }

    runningTask->taskMux = (VOID *)muxPended;
    owner = muxPended->owner;

    /* PRIO_INHERIT: raise owner priority to that of the blocked task */
    if ((muxPended->owner->priority > runningTask->priority) &&
        (mutex->stAttr.protocol == PTHREAD_PRIO_INHERIT)) {
        LOS_BitmapSet(&muxPended->owner->priBitMap, muxPended->owner->priority);
        (VOID)OsSchedPrioModify(muxPended->owner, runningTask->priority);
    }

    OsHookCall(LOS_HOOK_TYPE_MUX_PEND, muxPended, timeout);

    OsSchedWait(runningTask, &muxPended->muxList, timeout);
    if (runningTask->taskStatus & OS_TASK_STATUS_TIMEOUT) {
        runningTask->taskStatus &= (~OS_TASK_STATUS_TIMEOUT);
        OsMuxBitmapRestore(runningTask, owner);
        SCHEDULER_UNLOCK(intSave);
        OS_RETURN_ERROR(LOS_ERRNO_MUX_TIMEOUT);
    }

    SCHEDULER_UNLOCK(intSave);
    return LOS_OK;
}

STATIC UINT32 OsMuxPostForPosix(pthread_mutex_t *mutex)
{
    UINT32 intSave;
    LosMuxCB *muxPosted = NULL;
    LosTaskCB *resumedTask = NULL;
    LosTaskCB *runningTask = NULL;
    UINT32 muxHandle = mutex->handle;

    muxPosted = GET_MUX(muxHandle);
    SCHEDULER_LOCK(intSave);

    if (muxPosted->muxStat == LOS_UNUSED) {
        SCHEDULER_UNLOCK(intSave);
        OS_RETURN_ERROR(LOS_ERRNO_MUX_INVALID);
    }

    runningTask = (LosTaskCB *)OsCurrTaskGet();
    if ((muxPosted->muxCount == 0) || (muxPosted->owner != runningTask)) {
        SCHEDULER_UNLOCK(intSave);
        OS_RETURN_ERROR(LOS_ERRNO_MUX_INVALID);
    }

    if ((--(muxPosted->muxCount) != 0) && (mutex->stAttr.type == PTHREAD_MUTEX_RECURSIVE)) {
        SCHEDULER_UNLOCK(intSave);
        OsHookCall(LOS_HOOK_TYPE_MUX_POST, muxPosted);
        return LOS_OK;
    }

    /* PRIO_PROTECT: restore owner priority from prioceiling back to original */
    if (mutex->stAttr.protocol == PTHREAD_PRIO_PROTECT) {
        if (muxPosted->owner->priority != muxPosted->priority) {
            LOS_BitmapClr(&runningTask->priBitMap, muxPosted->priority);
            (VOID)OsSchedPrioModify(muxPosted->owner, muxPosted->priority);
        }
    }

    if (!LOS_ListEmpty(&muxPosted->muxList)) {
        resumedTask = OS_TCB_FROM_PENDLIST(LOS_DL_LIST_FIRST(&(muxPosted->muxList)));

#ifdef LOSCFG_MUTEX_WAITMODE_PRIO
        if (resumedTask->priority > runningTask->priority) {
            if (LOS_HighBitGet(runningTask->priBitMap) != resumedTask->priority) {
                LOS_BitmapClr(&runningTask->priBitMap, resumedTask->priority);
            }
        } else if (runningTask->priBitMap != 0) {
            OsMuxPostOpSub(runningTask, (MuxBaseCB *)muxPosted);
        }
#else
        if (runningTask->priBitMap != 0) {
            OsMuxPostOpSub(runningTask, (MuxBaseCB *)muxPosted);
        }
#endif

        muxPosted->muxCount = 1;
        muxPosted->owner = resumedTask;
        muxPosted->priority = resumedTask->priority;
        resumedTask->taskMux = NULL;

        OsSchedWake(resumedTask);

        SCHEDULER_UNLOCK(intSave);
        OsHookCall(LOS_HOOK_TYPE_MUX_POST, muxPosted);
        LOS_Schedule();
    } else {
        muxPosted->owner = NULL;
        SCHEDULER_UNLOCK(intSave);
    }

    return LOS_OK;
}

int pthread_mutex_timedlock(pthread_mutex_t *mutex, const struct timespec *absTimeout)
{
    UINT32 ret;
    UINT32 timeout;
    UINT64 timeoutNs;
    struct timespec curTime = {0};
    LosMuxCB *muxPended = NULL;

#ifdef LOSCFG_MUTEX_CREATE_TRACE
    UINTPTR regLR = ArchGetLr();
#endif

    ret = OsMuxPreCheck(mutex, OS_TCB_FROM_TID(LOS_CurTaskIDGet()));
    if (ret != 0) {
        return (INT32)ret;
    }

    if ((absTimeout == NULL) || (absTimeout->tv_nsec < 0) || (absTimeout->tv_nsec >= OS_SYS_NS_PER_SECOND)) {
        return EINVAL;
    }
#if (LOSCFG_POSIX_MUTEX_LAZY_INIT == 1)
    ret = OsMuxEnsureInit(mutex);
    if (ret != 0) {
        return (INT32)ret;
    }
#endif
    muxPended = GET_MUX(mutex->handle);
    if ((mutex->stAttr.type == PTHREAD_MUTEX_ERRORCHECK) &&
        (muxPended->muxCount != 0) &&
        (muxPended->owner == OS_TCB_FROM_TID(LOS_CurTaskIDGet()))) {
        return EDEADLK;
    }
    ret = clock_gettime(CLOCK_REALTIME, &curTime);
    if (ret != LOS_OK) {
        return EINVAL;
    }
    timeoutNs = (absTimeout->tv_sec - curTime.tv_sec) * OS_SYS_NS_PER_SECOND + (absTimeout->tv_nsec - curTime.tv_nsec);
    if (timeoutNs <= 0) {
        return ETIMEDOUT;
    }
    timeout = (timeoutNs + (OS_SYS_NS_PER_MSECOND - 1)) / OS_SYS_NS_PER_MSECOND;
    ret = OsMuxPendForPosix(mutex, timeout);

    return MapError(ret);
}

/* Lock mutex, waiting for it if necessary. */
int pthread_mutex_lock(pthread_mutex_t *mutex)
{
    UINT32 ret;
    LosMuxCB *muxPended = NULL;

#ifdef LOSCFG_MUTEX_CREATE_TRACE
    UINTPTR regLR = ArchGetLr();
#endif

    LosTaskCB *runTask = OS_TCB_FROM_TID(LOS_CurTaskIDGet());

    ret = OsMuxPreCheck(mutex, runTask);
    if (ret != 0) {
        return (INT32)ret;
    }

#if (LOSCFG_POSIX_MUTEX_LAZY_INIT == 1)
    ret = OsMuxEnsureInit(mutex);
    if (ret != 0) {
        return (INT32)ret;
    }
#endif
    muxPended = GET_MUX(mutex->handle);
    if ((mutex->stAttr.type == PTHREAD_MUTEX_ERRORCHECK) &&
        (muxPended->muxCount != 0) &&
        (muxPended->owner == runTask)) {
        return EDEADLK;
    }
    ret = OsMuxPendForPosix(mutex, LOS_WAIT_FOREVER);

    return MapError(ret);
}

int pthread_mutex_trylock(pthread_mutex_t *mutex)
{
    UINT32 ret;
    LosMuxCB *muxPended = NULL;

#ifdef LOSCFG_MUTEX_CREATE_TRACE
    UINTPTR regLR = ArchGetLr();
#endif

    ret = OsMuxPreCheck(mutex, OS_TCB_FROM_TID(LOS_CurTaskIDGet()));
    if (ret != 0) {
        return (INT32)ret;
    }

#if (LOSCFG_POSIX_MUTEX_LAZY_INIT == 1)
    ret = OsMuxEnsureInit(mutex);
    if (ret != 0) {
        return (INT32)ret;
    }
#endif
    muxPended = GET_MUX(mutex->handle);
    if ((mutex->stAttr.type != PTHREAD_MUTEX_RECURSIVE) && (muxPended->muxCount != 0)) {
        return EBUSY;
    }
    ret = OsMuxPendForPosix(mutex, 0);

    return MapError(ret);
}

int pthread_mutex_unlock(pthread_mutex_t *mutex)
{
    UINT32 ret;
    ret = OsMuxPreCheck(mutex, OS_TCB_FROM_TID(LOS_CurTaskIDGet()));
    if (ret != 0) {
        return (INT32)ret;
    }

#if (LOSCFG_POSIX_MUTEX_LAZY_INIT == 1)
    /* 
     * magic unset means the object never locked successfully (so there is nothing to
     * unlock); treat it as uninitialized.
     */
    if ((mutex->magic != _MUX_MAGIC) || (mutex->handle == _MUX_INVALID_HANDLE)) {
        return EINVAL;
    }
#endif

    ret = OsMuxPostForPosix(mutex);

    return MapError(ret);
}

