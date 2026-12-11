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

#include <pthread.h>
#include "pprivate.h"
#include "stdlib.h"
#include "errno.h"
#include "los_mux.h"
#include "los_task.h"
#include "los_mux_pri.h"        /* GET_MUX / OsMuxCreate */
#include "los_hook.h"           /* OsHookCall / LOS_HOOK_TYPE_MUX_* */
#include "los_bitmap.h"         /* LOS_BitmapSet/Clr */
#include "time_internal.h"
#include "map_error.h"
#include <securec.h>          /* PTHREAD_PRIORITY_LOWEST */
#include "los_box_pri.h"
#include "wrap/wrap_safe.h"

#define MUTEXATTR_TYPE_MASK   0x0FU
#define OS_SYS_NS_PER_MSECOND 1000000
#define OS_SYS_NS_PER_SECOND  1000000000

static inline int MapError(UINT32 err)
{
    INT32 posixRet;

    if(err == LOS_OK) {
        return ENOERR;
    }

    switch (err) {
        case LOS_ERRNO_SEC_INVALID_SID:
        case LOS_ERRNO_MUX_INVALID:
        case LOS_ERRNO_MUX_PTR_NULL:
            posixRet = EINVAL;
            break;
        case LOS_ERRNO_MUX_PENDED:
        case LOS_ERRNO_MUX_UNAVAILABLE:
            posixRet = EBUSY;
            break;
        case LOS_ERRNO_MUX_ALL_BUSY:
            posixRet = EAGAIN;
            break;
        case LOS_ERRNO_MUX_DEAD_LOCK:
        case LOS_ERRNO_MUX_PEND_IN_LOCK:
            posixRet = EDEADLK;
            break;
        case LOS_ERRNO_MUX_PEND_INTERR:
            posixRet = EPERM;
            break;
        case LOS_ERRNO_MUX_TIMEOUT:
            posixRet = ETIMEDOUT;
            break;
        default:
            posixRet = EINVAL;
            break;
    }

    errno = posixRet;
    return posixRet;
}

STATIC UINT32 OsGenMuxAttr(const pthread_mutexattr_t *mutexAttr)
{
    return *(UINT32 *)(UINTPTR)mutexAttr;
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

    mutex->stAttr.prioceiling = (UINT8)prioceiling;
    ret = MapError(WrapMuxSetAttr(mutex->handle, OS_MUX_PROP_MUX_PRIO, prioceiling));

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

int pthread_mutexattr_gettype(const pthread_mutexattr_t *attr, int *outType)
{
    INT32 type;

    if ((attr == NULL) || (outType == NULL)) {
        return EINVAL;
    }

    type = (INT32)(attr->type & MUTEXATTR_TYPE_MASK);
    if ((type < PTHREAD_MUTEX_NORMAL) ||
        (type > PTHREAD_MUTEX_ERRORCHECK)) {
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

    if (((unsigned)type < PTHREAD_MUTEX_NORMAL) ||
        ((unsigned)type > PTHREAD_MUTEX_ERRORCHECK)) {
        return EINVAL;
    }

    mutexAttr->type = (UINT8)((mutexAttr->type & ~MUTEXATTR_TYPE_MASK) | (UINT32)type);

    return 0;
}

STATIC UINT32 CheckMutexAttr(const pthread_mutexattr_t *attr)
{
    /* type: NORMAL(0) / RECURSIVE(1) / ERRORCHECK(2) are all valid. Only
     * reject values above the upper bound. The old (INT8)x > 0 test wrongly
     * rejected RECURSIVE/ERRORCHECK. */
    if (attr->type > PTHREAD_MUTEX_ERRORCHECK) {
        return LOS_NOK;
    }
    if (attr->prioceiling > LOS_TASK_PRIORITY_LOWEST) {
        return LOS_NOK;
    }
    /* protocol: NONE(0) / INHERIT(1) / PROTECT(2) are all valid. Check the
     * protocol field itself (old code checked type), and only the upper
     * bound — (INT8)x > 0 wrongly rejected INHERIT, the configured default. */
    if (attr->protocol > PTHREAD_PRIO_PROTECT) {
        return LOS_NOK;
    }

    return LOS_OK;
}

/* Initialize mutex. If mutexAttr is NULL, use default attributes. */
int pthread_mutex_init(pthread_mutex_t *mutex, const pthread_mutexattr_t *mutexAttr)
{
    pthread_mutexattr_t useAttr;
    UINT32 ret, attr;

#ifdef LOSCFG_BASE_IPC_MUX_CREATE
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

    mutex->stAttr = useAttr;
    mutex->magic = _MUX_MAGIC;
    attr = OsGenMuxAttr(&useAttr);
    ret = WrapMuxCreate(&mutex->handle, attr);
    if (ret != LOS_OK) {
        mutex->handle = 0;
        return MapError(ret);
    }

#ifdef LOSCFG_BASE_IPC_MUX_CREATE
    OsMuxCreatorSet(mutex->handle, regLR);
#endif
    return 0;
}

int pthread_mutex_destroy(pthread_mutex_t *mutex)
{
    UINT32 ret;
    if (mutex == NULL) {
        return EINVAL;
    }
    ret = LOS_MuxDelete(mutex->handle);
    if (ret == LOS_ERRNO_MUX_PENDED) {
        return EBUSY;
    }
    /* Clear the whole object (stAttr + sId). Clearing only stAttr leaves a
     * stale sId, so a later lazy-init check (mutex->handle == 0) never fires
     * and lock paths pend on a recycled/invalid SID. */
    (VOID)memset_s(mutex, sizeof(pthread_mutex_t), 0, sizeof(pthread_mutex_t));

    return 0;
}

STATIC UINT32 OsMuxPreCheck(const pthread_mutex_t *mutex)
{
    if ((mutex == NULL) || (mutex->magic != _MUX_MAGIC)) {
        return EINVAL;
    }
    if (CheckMutexAttr(&mutex->stAttr) != LOS_OK) {
        return EINVAL;
    }

    return 0;
}

/* Lock mutex, waiting for it if necessary. */
int pthread_mutex_lock(pthread_mutex_t *mutex)
{
    UINT32 ret;
    INT32 retVal;

    ret = OsMuxPreCheck(mutex);
    if (ret != 0) {
        return (INT32)ret;
    }

    if(mutex->handle == _MUX_INVALID_HANDLE || mutex->handle == 0) {
        retVal = pthread_mutex_init(mutex, &mutex->stAttr);
        if(retVal != ENOERR) {
            return retVal;
        }
    }

    ret = LOS_MuxPend(mutex->handle, LOS_WAIT_FOREVER);

    return MapError(ret);
}

int pthread_mutex_trylock(pthread_mutex_t *mutex)
{
    UINT32 ret;
    INT32 retVal;

    ret = OsMuxPreCheck(mutex);
    if (ret != 0) {
        return (INT32)ret;
    }
    if(mutex->handle == _MUX_INVALID_HANDLE || mutex->handle == 0) {
        retVal = pthread_mutex_init(mutex, &mutex->stAttr);
        if(retVal != ENOERR) {
            return retVal;
        }
    }

    ret = LOS_MuxPend(mutex->handle, LOS_NO_WAIT);

    return MapError(ret);
    
}

int pthread_mutex_unlock(pthread_mutex_t *mutex)
{
    UINT32 ret;

    ret = OsMuxPreCheck(mutex);
    if (ret != ENOERR) {
        return (INT32)ret;
    }

    if (mutex->handle == 0) {
        return EPERM;
    }

    ret = LOS_MuxPost(mutex->handle);
    return MapError(ret);
}

STATIC UINT32 OsMuxCheckAbsTimeAndCalcAbsTicks(const struct timespec *absTime, UINT32 *absTicks)
{
    struct timespec to;

    if((absTime == NULL) || (ValidTimeSpec(absTime) == FALSE) || (clock_gettime(CLOCK_REALTIME, &to) != ENOERR)) {
        return EINVAL;
    }

    to.tv_sec = absTime->tv_sec - to.tv_sec;
    to.tv_nsec = absTime->tv_nsec - to.tv_nsec;

    if(to.tv_nsec < 0) {
        to.tv_sec--;
        to.tv_nsec += OS_SYS_NS_PER_SECOND;
    }

    if(to.tv_sec < 0) {
        return ETIMEDOUT;
    }

    *absTicks = OsTimeSpec2Tick(&to);
    return ENOERR;
}

int pthread_mutex_timedlock(pthread_mutex_t *mutex, const struct timespec *absTimeout)
{
    UINT32 ret;
    INT32 retVal;
    UINT32 absTicks;

    ret = OsMuxPreCheck(mutex);
    if (ret != 0) {
        return (INT32)ret;
    }

    ret = OsMuxCheckAbsTimeAndCalcAbsTicks(absTimeout, &absTicks);
    if (ret != ENOERR) {
        return (INT32)ret;
    }

    if(mutex->handle == _MUX_INVALID_HANDLE || mutex->handle == 0) {
        retVal = pthread_mutex_init(mutex, &mutex->stAttr);
        if(retVal != ENOERR) {
            return retVal;
        }
    }

    ret = LOS_MuxPend(mutex->handle, absTicks);
    return MapError(ret);
}

