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

#include "pthread.h"
#include "limits.h"
#include "time_internal.h"
#include <securec.h>
#include "wrap/wrap_safe.h"

STATIC INLINE BOOL CondInitCheck(const pthread_cond_t *cond)
{
    if ((cond->sId == 0)) {
        return true;
    }

    return false;
}

int pthread_condattr_getpshared(const pthread_condattr_t *attr, int *shared)
{
    if ((attr == NULL) || (shared == NULL)) {
        return EINVAL;
    }

    *shared = PTHREAD_PROCESS_PRIVATE;

    return 0;
}

int pthread_condattr_setpshared(pthread_condattr_t *attr, int shared)
{
    (VOID)attr;
    if ((shared != PTHREAD_PROCESS_PRIVATE) && (shared != PTHREAD_PROCESS_SHARED)) {
        return EINVAL;
    }

    if (shared != PTHREAD_PROCESS_PRIVATE) {
        return ENOSYS;
    }

    return 0;
}

int pthread_condattr_destroy(pthread_condattr_t *attr)
{
    if (attr == NULL) {
        return EINVAL;
    }

    (VOID)memset_s(attr, sizeof(pthread_condattr_t), 0, sizeof(pthread_condattr_t));
    attr->clock = INT32_MAX;

    return 0;
}

int pthread_condattr_init(pthread_condattr_t *attr)
{
    if (attr == NULL) {
        return EINVAL;
    }

    attr->clock = CLOCK_REALTIME;

    return 0;
}

int pthread_condattr_getclock(const pthread_condattr_t *attr, clockid_t *clock)
{
    if ((attr == NULL) || (clock == NULL)) {
        return -1;
    }

    *clock = attr->clock;

    return 0;
}

int pthread_condattr_setclock(pthread_condattr_t *attr, clockid_t clk)
{
    if ((attr == NULL) || (clk < 0)) {
        return EINVAL;
    }

    if ((clk != CLOCK_REALTIME) && (clk != CLOCK_MONOTONIC)) {
        return EINVAL;
    }

    attr->clock = clk;

    return 0;
}

int pthread_cond_init(pthread_cond_t *cond, const pthread_condattr_t *attr)
{
    UINT32 ret = 0;

    if (cond == NULL) {
        return EINVAL;
    }

    if (attr != NULL) {
        if ((attr->clock != CLOCK_REALTIME) && (attr->clock != CLOCK_MONOTONIC)) {
            PRINT_ERR("%s, clockAttr only supports CLOCK_REALTIME and CLOCK_MONOTONIC.\n", __FUNCTION__);
            return EINVAL;
        }
        cond->clock = attr->clock;
    } else {
        cond->clock = CLOCK_REALTIME;
    }

    ret = WrapCondVarCreate(&cond->sId);
    if(ret != LOS_OK) {
        return EINVAL;
    }

    return 0;
}

int pthread_cond_destroy(pthread_cond_t *cond)
{
    UINT32 ret;
    if (cond == NULL) {
        return EINVAL;
    }

    if (CondInitCheck(cond)) {
        return 0;
    }

    ret = WrapCondVarDelete(cond->sId);
    if (ret != LOS_OK) {
        return EBUSY;
    }

    return 0;
}

int pthread_cond_broadcast(pthread_cond_t *cond)
{
    if (cond == NULL) {
        return EINVAL;
    }

    (VOID)WrapCondVarSignal(cond->sId, TRUE);

    return 0;
}

int pthread_cond_signal(pthread_cond_t *cond)
{
    if (cond == NULL) {
        return EINVAL;
    }

    (VOID)WrapCondVarSignal(cond->sId, FALSE);

    return 0;
}

STATIC INT32 ProcessReturnVal(INT32 val)
{
    INT32 ret;
    switch (val) {
        /* 0: event does not occur */
        case LOS_OK:
            ret = ENOERR;
            break;
        case LOS_ERRNO_EVENT_READ_TIMEOUT:
            ret = ETIMEDOUT;
            break;
        case LOS_ERRNO_COND_NOT_OWNER_PEND:
            ret = EPERM;
            break;
        default:
            ret = EINVAL;
            break;
    }

    return ret;
}

int pthread_cond_timedwait(pthread_cond_t *cond, pthread_mutex_t *mutex,
                           const struct timespec *absTime)
{
    UINT64 absTicks = 0;
    INT32 ret;
    INT32 retVal;

    pthread_testcancel();
    if ((cond == NULL) || (mutex == NULL) || (absTime == NULL)) {
        return EINVAL;
    }

    if (CondInitCheck(cond)) {
        ret = pthread_cond_init(cond, NULL);
        if (ret != 0) {
            return ret;
        }
    }

    ret = OsGetTickTimeFromNow(absTime, cond->clock, &absTicks);
    if (ret != 0) {
        return ret;
    }

    ret = (INT32)WrapCondVarWait(cond->sId, mutex->handle, absTicks);

    retVal = ProcessReturnVal(ret);
    pthread_testcancel();

    return retVal;
}

int pthread_cond_wait(pthread_cond_t *cond, pthread_mutex_t *mutex)
{
    UINT32 ret;
    INT32 retVal;

    if ((cond == NULL) || (mutex == NULL)) {
        return EINVAL;
    }

    if (CondInitCheck(cond)) {
        retVal = pthread_cond_init(cond, NULL);
        if (retVal != 0) {
            return retVal;
        }
    }

    ret = WrapCondVarWait(cond->sId, mutex->handle, LOS_WAIT_FOREVER);
    retVal = ProcessReturnVal((INT32)ret);

    return retVal;
}
