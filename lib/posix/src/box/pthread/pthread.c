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
#include "pprivate.h"
#include "errno.h"
#include "stdio.h"
#include "limits.h"
#include "string.h"
#include "securec.h"
#include "los_task_pri.h"
//#include "pthread_impl.h"
#include "wrap/wrap_safe.h"
#include "los_perbox_var_pri.h"
#include "los_spinlock.h"

STATIC _pthread_data g_pthreadData[LOSCFG_BASE_CORE_TSK_LIMIT + 1];
STATIC UINT16 g_pthreadNameNumber = 1;
STATIC pthread_mutex_t g_pthreadsDataMutex = PTHREAD_MUTEX_INITIALIZER;

STATIC pthread_mutex_t *pthread_get_box_mutex(UINT32 threadId);

/* POSIX thread-specific data (TSD). The isolated pthread body stores the
 * per-thread values in _pthread_data.tsd[] (see pprivate.h); the destructor
 * table is process-wide. LOS_IntLock guards the table in this kernel build. */
STATIC VOID (*g_pthreadKeyDtors[PTHREAD_KEYS_MAX])(VOID *);
STATIC pthread_key_t g_pthreadNextKey;

STATIC INLINE VOID PthreadTsdDtorNoop(VOID *value)
{
    (VOID)value;
}

STATIC PerboxPthreadKey *pthread_get_key_data(VOID)
{
    PerboxData *boxPriData = NULL;

    if (OS_IN_KER_STATE) {
        return NULL;
    }
    boxPriData = (PerboxData *)OsPerboxDataAddrGet(LOS_CurTaskIDGet());
    if (boxPriData == NULL) {
        return NULL;
    }
    return boxPriData->pthreadKey;
}

STATIC BOOL pthread_key_is_valid(pthread_key_t key)
{
    PerboxPthreadKey *keyData = pthread_get_key_data();

    if (keyData != NULL) {
        return (keyData->keys[key] != NULL);
    }
    return (g_pthreadKeyDtors[key] != NULL);
}

STATIC VOID __pthread_tsd_run_dtors(VOID)
{
    UINT32 intSave;
    INT32 i;
    INT32 iter;
    _pthread_data *self = pthread_get_self_data();
    PerboxPthreadKey *keyData = pthread_get_key_data();

    if (self == NULL) {
        return;
    }

    for (iter = 0; self->tsd_used && (iter < PTHREAD_DESTRUCTOR_ITERATIONS); iter++) {
        self->tsd_used = 0;
        for (i = 0; i < PTHREAD_KEYS_MAX; i++) {
            VOID *value = self->tsd[i];
            VOID (*dtor)(VOID *) = (keyData != NULL) ? keyData->keys[i] : g_pthreadKeyDtors[i];

            self->tsd[i] = NULL;
            if ((value != NULL) && (dtor != NULL) && (dtor != PthreadTsdDtorNoop)) {
                if (keyData != NULL) {
                    dtor(value);
                } else {
                    intSave = LOS_IntLock();
                    dtor(value);
                    LOS_IntRestore(intSave);
                }
            }
        }
    }
}

STATIC INT32 MapErrno(UINT32 err)
{
    INT32 posixRet;

    if (err == LOS_OK) {
        return ENOERR;
    }
    switch (err) {
        case LOS_ERRNO_TSK_ID_INVALID:
        case LOS_ERRNO_TSK_PTR_NULL:
        case LOS_ERRNO_TSK_NAME_EMPTY:
        case LOS_ERRNO_TSK_ENTRY_NULL:
        case LOS_ERRNO_TSK_PRIOR_ERROR:
        case LOS_ERRNO_TSK_STKSZ_TOO_LARGE:
        case LOS_ERRNO_TSK_STKSZ_TOO_SMALL:
        case LOS_ERRNO_TSK_NOT_CREATED:
            posixRet = EINVAL;
            break;
        case LOS_ERRNO_TSK_TCB_UNAVAILABLE:
        case LOS_ERRNO_TSK_MP_SYNC_RESOURCE:
        case LOS_ERRNO_SEM_OVERFLOW:
        case LOS_ERRNO_SEM_ALL_BUSY:
            posixRet = ENOSPC;
            break;
        case LOS_ERRNO_TSK_NO_MEMORY:
            posixRet = ENOMEM;
            break;
        default:
            posixRet = EINVAL;
            break;
    }
    errno = posixRet;
    return posixRet;
}

STATIC _pthread_data *pthread_get_pri_data(UINTPTR threadId)
{
    if(OS_IN_KER_STATE) {
        if(threadId >= (UINTPTR)(sizeof(g_pthreadData) / sizeof(_pthread_data))) {
            return NULL;
        }
        _pthread_data *data = &g_pthreadData[threadId];
        if((data->task == NULL) || (data->task->taskStatus & OS_TASK_STATUS_UNUSED) ||
            (data->task->taskFlags & OS_TASK_FLAG_SYSTEM)) {
            return NULL;
        }
        return data;
    }
    PerboxData *boxPriData = (PerboxData *)OsPerboxDataAddrGet(threadId);
    _pthread_data *array = NULL;
    PerboxPthreadData * dataCb = NULL;
    if(boxPriData == NULL) {
        return NULL;
    }
    dataCb = boxPriData->pthreadDataCb;
    if(dataCb == NULL) {
        return NULL;
    }
    array = dataCb->pthreadData;
    if(array == NULL) {
        return NULL;
    }
    return &array[OS_BOX_GET_ID(threadId)];
}

/*
 * Private version of pthread_self() that returns a pointer to our internal
 * control structure.
 */
_pthread_data *pthread_get_self_data(void)
{
    if(OS_IN_KER_STATE) {
        return &g_pthreadData[LOS_CurTaskIDGet()];
    }
    return pthread_get_pri_data(LOS_CurTaskIDGet());
}

_pthread_data *pthread_get_data(pthread_t id)
{
    _pthread_data *data = NULL;
    UINT16 taskStatus = 0;
    UINT32 ret = 0;

    ret = WrapTaskGetState((UINT32)(UINTPTR)id, &taskStatus);
    if((ret != LOS_OK) || (taskStatus == 0)) {
        return NULL;
    }
    data = pthread_get_pri_data((UINTPTR)id);
    if((data == NULL) || (data->id != id)) {
        return NULL;
    }

    /* Return the pointer */
    return data;
}

/*
 * Check whether there is a cancel pending and if so, whether
 * cancellations are enabled. We do it in this order to reduce the
 * number of tests in the common case - when no cancellations are
 * pending. We make this inline so it can be called directly below for speed
 */
STATIC INT32 CheckForCancel(VOID)
{
    _pthread_data *self = pthread_get_self_data();
    if ((self == NULL) || 
        ((self->canceled == PTHREAD_CANCEL_STATE_PEND) && (self->cancelstate == PTHREAD_CANCEL_ENABLE))) {
        return 1;
    }
    return 0;
}

STATIC VOID SetPthreadAttr(const _pthread_data *self, const pthread_attr_t *attr, pthread_attr_t *outAttr)
{
    UINT16 priority = (UINT16)(-1);
    /*
     * Set use_attr to the set of attributes we are going to
     * actually use. Either those passed in, or the default set.
     */
    if (attr == NULL) {
        (VOID)pthread_attr_init(outAttr);
    } else {
        (VOID)memcpy(outAttr, attr, sizeof(pthread_attr_t));
    }

    if (outAttr->stackaddr_set == 0) {
        outAttr->stackaddr = NULL;
    }
    /*
     * If the stack size is not valid, we can assume that it is at
     * least PTHREAD_STACK_MIN bytes.
     */
    if (!outAttr->stacksize_set) {
        outAttr->stacksize = LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE;
    }
    if (outAttr->inheritsched == PTHREAD_INHERIT_SCHED) {
        if (self->id == 0) {
            if(0) {
                priority = LOSCFG_BASE_CORE_TSK_DEFAULT_PRIO;
            } else {
                (VOID)WrapTaskGetPriority(LOS_CurTaskIDGet(), &priority);
            }
            outAttr->schedparam.sched_priority = (INT32)priority;
        } else {
            outAttr->schedpolicy = self->attr.schedpolicy;
            outAttr->schedparam.sched_priority = self->attr.schedparam.sched_priority;
            outAttr->scope       = self->attr.scope;
        }
    }
}

STATIC VOID InitPthreadData(pthread_t threadId, pthread_attr_t *userAttr,
                            const CHAR name[], size_t len)
{
    _pthread_data *created = NULL;
    if(OS_IN_KER_STATE) {
        created = &g_pthreadData[(UINT32)threadId];
        LosTaskCB *taskCB = OS_TCB_FROM_TID((UINT32)threadId);
        userAttr->stacksize = taskCB->stackSize;
        taskCB->taskName = created->name;
        created->task = taskCB;
    } else {
        created = pthread_get_pri_data((UINTPTR)threadId);
    }

    if (created == NULL) {
        PRINT_ERR("%s: %d, pthread init failed,threadId:0x%x.\n", __FUNCTION__, __LINE__, threadId);
        return;
    }
    /* strncpy_s lives in kernel flash; a bounded plain copy keeps this path
     * executable from user mode. len is PTHREAD_DATA_NAME_MAX at every
     * call site. */
    if ((len == 0) || (len > sizeof(created->name))) {
        PRINT_ERR("%s: %d, bad name len: %u\n", __FUNCTION__, __LINE__, len);
        return;
    }
    (VOID)memcpy(created->name, name, len - 1);
    created->name[len - 1] = '\0';

    created->attr         = *userAttr;
    created->id           = threadId;
    /* The TCB lives in kernel RAM: only the kernel world may take its
     * address. A box ledger entry never dereferences this field. */
    created->task         = OS_IN_KER_STATE ? OS_TCB_FROM_TID((UINT32)threadId) : NULL;
    /* need to confirmation */
    created->cancelstate  = PTHREAD_CANCEL_ENABLE;
    created->canceltype   = PTHREAD_CANCEL_DEFERRED;
    created->cancelbuf    = NULL;
    created->canceled     = PTHREAD_CANCEL_STATE_INIT;
}

STATIC VOID SetPthreadName(const _pthread_data *self, CHAR *name, UINT32 len)
{
    if(OS_IN_KER_STATE) {
        INT32 ret = snprintf_s(name, len, len - 1, "pth%02u", g_pthreadNameNumber);
        if (ret == -1) {
            goto OUT;
        }
        ++g_pthreadNameNumber;
    }
    OUT:
        return;

#define ONE_DIGIT_INDEX 6
#define TEN_DIGIT_INDEX 5
#define HUND_DIGIT_INDEX 4
#define KILO_DIGIT_INDEX 3
#define TEN_DIGIT 10
#define HUNDRED_DIGIT 100

#define PTHREAD_DEFAULT_NAMN    "pth0000"
    if(len < ONE_DIGIT_INDEX + 1) {
        return;
    }
    UINT32 boxId = OS_BOX_GET_BID((UINTPTR)self->id);
    PerboxData *boxPriData = (PerboxData *)OsPerboxDataAddrGet((UINT32)(UINTPTR)self->id);
    if(boxPriData == NULL) {
        return;
    }
    PerboxPthreadData *dataCb = boxPriData->pthreadDataCb;
    if(dataCb == NULL) {
        return;
    }
    UINT16 *number = (UINT16 *)(UINTPTR)&dataCb->pthreadNameNumber;

    name[ONE_DIGIT_INDEX] += (CHAR)(*number % TEN_DIGIT);
    name[TEN_DIGIT_INDEX] += (CHAR)((*number % HUNDRED_DIGIT) / TEN_DIGIT);
    name[HUND_DIGIT_INDEX] += boxId % TEN_DIGIT;
    name[KILO_DIGIT_INDEX] += (boxId % HUNDRED_DIGIT) / TEN_DIGIT;
    ++*number;
}

int pthread_create(pthread_t *thread, const pthread_attr_t *attr,
                   void *(*startRoutine)(void *), void *arg)
{
    pthread_attr_t userAttr = {0};
    UINT32 ret;
    CHAR name[PTHREAD_DATA_NAME_MAX] = PTHREAD_DEFAULT_NAMN;
    TSK_INIT_PARAM_S taskInitParam = {0};
    UINT32 taskHandle;
    _pthread_data *self = pthread_get_self_data();

    if ((self == NULL) || (thread == NULL) || (startRoutine == NULL)) {
        return EINVAL;
    }

    SetPthreadAttr(self, attr, &userAttr);
    SetPthreadName(self, name, sizeof(name));

    taskInitParam.pcName       = name;
    taskInitParam.pfnTaskEntry = (TSK_ENTRY_FUNC)(UINTPTR)startRoutine;
    taskInitParam.usTaskPrio   = (UINT16)userAttr.schedparam.sched_priority;
    taskInitParam.uwStackSize  = (UINT32)userAttr.stacksize;
    taskInitParam.uwResved     = (userAttr.detachstate == PTHREAD_CREATE_JOINABLE) ? \
                                    LOS_TASK_ATTR_JOINABLE : 0;
    taskInitParam.uwStackSize      = userAttr.stacksize;

    LOS_TASK_PARAM_INIT_ARG(taskInitParam, arg);

    ret = WrapTaskCreateOnly(&taskHandle, &taskInitParam,
                             OS_IN_KER_STATE ? NULL : userAttr.stackaddr);
    if (ret != LOS_OK) {
        PRINT_ERR("%s: %d, pthread create failed, ret: 0x%x\n", __FUNCTION__, __LINE__, ret);
        *thread = (pthread_t)-1;
        return MapErrno(ret);
    }
    *thread = (pthread_t)taskHandle;
    userAttr.stacksize = taskInitParam.uwStackSize;
    InitPthreadData(*thread, &userAttr, name, PTHREAD_DATA_NAME_MAX);
    (VOID)LOS_TaskResume(taskHandle);

    return ENOERR;
}

pthread_mutex_t *pthread_get_box_mutex(UINT32 threadId)
{
    if(OS_IN_KER_STATE) {
        return &g_pthreadsDataMutex;
    }
    PerboxData *boxPriData = (PerboxData *)OsPerboxDataAddrGet(threadId);
    if(boxPriData == NULL) {
        return NULL;
    }
    PerboxPthreadData *dataCb = boxPriData->pthreadDataCb;
    if(dataCb == NULL) {
        return NULL;
    }
    return &dataCb->pthreadsDataMutex;

}

void pthread_exit(void *retVal)
{
    _pthread_data *self = pthread_get_self_data();
    int oldState = PTHREAD_CANCEL_ENABLE;
    pthread_mutex_t *mutex = pthread_get_box_mutex(LOS_CurTaskIDGet());

    if((self == NULL) || (mutex == NULL)) {
        PRINT_ERR("%s: %d failed\n", __FUNCTION__, __LINE__);
        return;
    }

    if (pthread_setcancelstate(PTHREAD_CANCEL_DISABLE, &oldState) != ENOERR) {
        PRINT_WARN("%s: %d failed\n", __FUNCTION__, __LINE__);
    }

    __pthread_tsd_run_dtors();

    if (pthread_mutex_lock(mutex) != ENOERR) {
        PRINT_WARN("%s: %d failed\n", __FUNCTION__, __LINE__);
    }

    /* Call the cleanup handlers. */
    while (self->cancelbuf != NULL) {
        if (self->cancelbuf->routine != NULL) {
            self->cancelbuf->routine(self->cancelbuf->arg);
        }
        self->cancelbuf = self->cancelbuf->next;
    }

    if (pthread_mutex_unlock(mutex) != ENOERR) {
        PRINT_WARN("%s: %d failed\n", __FUNCTION__, __LINE__);
    }

    (VOID)WrapTaskDelete((UINT32)self->id, retVal);
}

int pthread_join(pthread_t thread, void **retVal)
{
    UINT32 ret;
    _pthread_data *joined = NULL;

    /* Check for cancellation first. */
    pthread_testcancel();
    joined = pthread_get_data(thread);
    if(joined == NULL) {
        return ESRCH;
    }

    ret = LOS_TaskJoin((UINT32)thread, (UINTPTR *)retVal);
    if(ret == LOS_ERRNO_TSK_NOT_JOIN_SELF) {
        return EDEADLK;
    }
    
    pthread_testcancel();
    return MapErrno(ret);
}

/*
 * Set the detachstate of the thread to "detached". The thread then does not
 * need to be joined and its resources will be freed when it exits.
 */
int pthread_detach(pthread_t thread)
{
    UINT32 ret;

    ret = LOS_TaskDetach((UINT32)thread);
    if (ret == LOS_ERRNO_TSK_ALREADY_JOIN) {
        return ESRCH;
    } else if (ret != LOS_OK) {
        return EINVAL;
    }


    return ENOERR;
}

int pthread_setschedparam(pthread_t thread, int policy, const struct sched_param *param)
{
    _pthread_data *data = NULL;
    int ret;
    pthread_mutex_t *mutex = NULL;


    if ((param == NULL) || (param->sched_priority < USER_THREAD_PRIORITY_HIGHEST) ||
        (param->sched_priority >= USER_THREAD_PRIORITY_LOWEST)) {
        return EINVAL;
    }

    /* Only support SCHED_RR policy now */
    if (policy != SCHED_RR) {
        return ENOTSUP;
    }

    mutex = pthread_get_box_mutex((UINT32)thread);

    /* The parameters seem OK, change the thread. */
    ret = pthread_mutex_lock(mutex);
    if (ret != ENOERR) {
        return ret;
    }

    data = pthread_get_data(thread);
    if (data == NULL) {
        ret = pthread_mutex_unlock(mutex);
        if (ret != ENOERR) {
            return ret;
        }
        return ESRCH;
    }

    data->attr.schedpolicy = SCHED_RR;
    data->attr.schedparam.sched_priority  = param->sched_priority;

    ret = pthread_mutex_unlock(mutex);
    if (ret != ENOERR) {
        return ret;
    }
    (VOID)LOS_TaskPriSet((UINT32)thread, (UINT16)param->sched_priority);

    return ENOERR;
}

int pthread_getschedparam(pthread_t thread, int *policy, struct sched_param *param)
{
    _pthread_data *data = NULL;
    int ret;
    pthread_mutex_t *mutex = NULL;

    if ((policy == NULL) || (param == NULL)) {
        return EINVAL;
    }

    mutex = pthread_get_box_mutex((UINT32)thread);

    ret = pthread_mutex_lock(mutex);
    if (ret != ENOERR) {
        return ret;
    }

    data = pthread_get_data(thread);
    if (data == NULL) {
        goto ERR_OUT;
    }

    *policy = data->attr.schedpolicy;
    param->sched_priority = data->attr.schedparam.sched_priority;

    ret = pthread_mutex_unlock(mutex);
    return ret;
ERR_OUT:
    ret = pthread_mutex_unlock(mutex);
    if (ret != ENOERR) {
        return ret;
    }
    return EINVAL;
}

int pthread_setschedprio(pthread_t thread, int prio)
{
    _pthread_data *data = NULL;
    pthread_mutex_t *mutex = NULL;
    int ret;

    if ((prio < USER_THREAD_PRIORITY_HIGHEST) || (prio > USER_THREAD_PRIORITY_LOWEST)) {
        return EINVAL;
    }

    mutex = pthread_get_box_mutex((UINT32)thread);
    if (mutex == NULL) {
        return ESRCH;
    }

    ret = pthread_mutex_lock(mutex);
    if (ret != ENOERR) {
        return ret;
    }

    data = pthread_get_data(thread);
    if (data == NULL) {
        ret = pthread_mutex_unlock(mutex);
        if (ret != ENOERR) {
            return ret;
        }
        return ESRCH;
    }
    data->attr.schedparam.sched_priority = prio;

    ret = pthread_mutex_unlock(mutex);
    if (ret != ENOERR) {
        return ret;
    }

    return (int)LOS_TaskPriSet((UINT32)thread, (UINT16)prio);
}

/* Call initRoutine just the once per control variable. */
int pthread_once(pthread_once_t *onceControl, void (*initRoutine)(void))
{
    pthread_once_t old;
    pthread_mutex_t *mutex = NULL;
    int ret;

    if ((onceControl == NULL) || (initRoutine == NULL)) {
        return EINVAL;
    }

    mutex = pthread_get_box_mutex(LOS_CurTaskIDGet());
    /* Do a test and set on the onceControl object. */
    ret = pthread_mutex_lock(mutex);
    if (ret != ENOERR) {
        return ret;
    }

    old = *onceControl;
    *onceControl = 1;

    ret = pthread_mutex_unlock(mutex);
    if (ret != ENOERR) {
        return ret;
    }
    /* If the onceControl was zero, call the initRoutine(). */
    if (!old) {
        initRoutine();
    }

    return ENOERR;
}

/*
 * Set cancel state of current thread to ENABLE or DISABLE.
 * Returns old state in *oldState.
 */
int pthread_setcancelstate(int state, int *oldState)
{
    _pthread_data *self = NULL;
    pthread_mutex_t *mutex = NULL;
    int ret;

    if ((state != PTHREAD_CANCEL_ENABLE) && (state != PTHREAD_CANCEL_DISABLE)) {
        return EINVAL;
    }

    mutex = pthread_get_box_mutex(LOS_CurTaskIDGet());
    ret = pthread_mutex_lock(mutex);
    if (ret != ENOERR) {
        return ret;
    }

    self = pthread_get_self_data();
    if(self == NULL) {
        if(pthread_mutex_unlock(mutex)!= ENOERR) {
            PRINT_WARN("%s: %d failed\n", __FUNCTION__, __LINE__);
        }
        return EINVAL;
    }

    if (oldState != NULL) {
        *oldState = self->cancelstate;
    }

    self->cancelstate = (UINT8)state;

    ret = pthread_mutex_unlock(mutex);
    if (ret != ENOERR) {
        return ret;
    }

    return ENOERR;
}

/*
 * Set cancel type of current thread to ASYNCHRONOUS or DEFERRED.
 * Returns old type in *oldType.
 */
int pthread_setcanceltype(int type, int *oldType)
{
    _pthread_data *self = NULL;
    int ret;
    pthread_mutex_t *mutex = NULL;

    if ((type != PTHREAD_CANCEL_ASYNCHRONOUS) && (type != PTHREAD_CANCEL_DEFERRED)) {
        return EINVAL;
    }

    mutex = pthread_get_box_mutex(LOS_CurTaskIDGet());
    ret = pthread_mutex_lock(mutex);
    if (ret != ENOERR) {
        return ret;
    }

    self = pthread_get_self_data();
    if(self == NULL) {
        if(pthread_mutex_unlock(mutex)!= ENOERR) {
            PRINT_WARN("%s: %d failed\n", __FUNCTION__, __LINE__);
        }
        return EINVAL;
    }
    if (oldType != NULL) {
        *oldType = self->canceltype;
    }

    self->canceltype = (UINT8)type;

    ret = pthread_mutex_unlock(mutex);
    if (ret != ENOERR) {
        return ret;
    }

    return ENOERR;
}

STATIC UINT32 DoPthreadCancel(_pthread_data *data)
{
    UINT32 ret = LOS_OK;
    data->canceled = PTHREAD_CANCEL_STATE_INIT;
    ret = LOS_TaskDelete((UINT32)data->id);
    if (ret != ENOERR) {
        ret = LOS_NOK;
    }
    
    return ret;
}

int pthread_cancel(pthread_t thread)
{
    _pthread_data *data = NULL;
    pthread_mutex_t *mutex = pthread_get_box_mutex((UINT32)thread);

    if (pthread_mutex_lock(mutex) != ENOERR) {
        PRINT_WARN("%s: %d failed\n", __FUNCTION__, __LINE__);
    }

    data = pthread_get_data(thread);
    if (data == NULL) {
        if (pthread_mutex_unlock(mutex) != ENOERR) {
            PRINT_WARN("%s: %d failed\n", __FUNCTION__, __LINE__);
        }
        return ESRCH;
    }

    data->canceled = PTHREAD_CANCEL_STATE_PEND;

    if ((data->cancelstate == PTHREAD_CANCEL_ENABLE) &&
        (data->canceltype == PTHREAD_CANCEL_ASYNCHRONOUS)) {
        /*
         * If the thread has cancellation enabled, and it is in
         * asynchronous mode, suspend it and set corresponding thread's status.
         * We also release the thread out of any current wait to make it wake up.
         */
        if (DoPthreadCancel(data) == LOS_NOK) {
            goto ERROR_OUT;
        }
    }

    /*
     * Otherwise the thread has cancellation disabled, in which case
     * it is up to the thread to enable cancellation
     */
    if (pthread_mutex_unlock(mutex) != ENOERR) {
        PRINT_WARN("%s: %d failed\n", __FUNCTION__, __LINE__);
    }

    return ENOERR;
ERROR_OUT:
    if (pthread_mutex_unlock(mutex) != ENOERR) {
        PRINT_WARN("%s: %d failed\n", __FUNCTION__, __LINE__);
    }
    return ESRCH;
}

/* Compare two thread identifiers. */
int pthread_equal(pthread_t thread1, pthread_t thread2)
{
    return thread1 == thread2;
}

/*
 * Test for a pending cancellation for the current thread and terminate
 * the thread if there is one.
 */
void pthread_testcancel(void)
{
    if (CheckForCancel()) {
        /*
         * If we have cancellation enabled, and there is a cancellation
         * pending, then go ahead and do the deed.
         * Exit now with special retVal. pthread_exit() calls the
         * cancellation handlers implicitly.
         */
        pthread_exit((void *)PTHREAD_CANCELED);
    }
}

/* Get current thread id. */
pthread_t pthread_self(void)
{
    _pthread_data *data = pthread_get_self_data();
    if(data == NULL) {
        return (pthread_t)-1;
    }

    return data->id;
}

/*
 * Set the cpu affinity mask for the thread
 */
int pthread_setaffinity_np(pthread_t thread, size_t cpusetsize, const cpu_set_t* cpuset)
{
    INT32 ret = (INT32)pthread_setaffinity_np(thread, cpusetsize, cpuset);
    if (ret == -1) {
        return errno;
    } else {
        return ENOERR;
    }
}

/*
 * Get the cpu affinity mask from the thread
 */
int pthread_getaffinity_np(pthread_t thread, size_t cpusetsize, cpu_set_t* cpuset)
{
    INT32 ret = (INT32)pthread_getaffinity_np(thread, cpusetsize, cpuset);
    if (ret == -1) {
        return errno;
    } else {
        return ENOERR;
    }
}

void pthread_cleanup_push_inner(struct pthread_cleanup_buffer *buffer,
                                void (*routine)(void *), void *arg)
{
    _pthread_data *self = __pthread_self();
    if(self == NULL){
        return;
    }

    buffer->routine = routine;
    buffer->arg = arg;
    buffer->next = self->cancelbuf;
    self->cancelbuf = buffer;
}

void pthread_cleanup_pop_inner(struct pthread_cleanup_buffer *buffer, int execute)
{
    _pthread_data *self = __pthread_self();
    if(self == NULL){
        return;
    }
    self->cancelbuf = buffer->next;
    if (execute) {
        if (buffer->routine != NULL) {
            buffer->routine(buffer->arg);
        }
    }
}

int pthread_getname_np(pthread_t thread, char *buf, size_t buflen)
{
    INT32 ret;
    const CHAR *name = NULL;
    _pthread_data *data = NULL;

    if (buf == NULL) {
        return EINVAL;
    }

    pthread_mutex_t *mutex = pthread_get_box_mutex((UINT32)thread);
    if(mutex == NULL) {
        return EINVAL;
    }

    ret = pthread_mutex_lock(mutex);
    if (ret != ENOERR) {
        return ret;
    }

    data = pthread_get_data(thread);
    if (data == NULL) {
        ret = EINVAL;
        goto ERR_OUT;
    }

    name = data->name;
    if (buflen <= strlen(name)) {
        ret = ERANGE;
        goto ERR_OUT;
    }
    /* strcpy_s is kernel flash; the length was just checked, so a plain copy
     * is equivalent and executable from a box. */
    (VOID)memcpy(buf, name, strlen(name) + 1);

    return pthread_mutex_unlock(mutex);
ERR_OUT:
    if (pthread_mutex_unlock(mutex) != ENOERR) {
        PRINT_ERR("%s: %d failed\n", __FUNCTION__, __LINE__);
    }
    return ret;
}

int pthread_setname_np(pthread_t thread, const char *name)
{
    INT32 ret;
    _pthread_data *data = NULL;
    CHAR *taskName = NULL;

    if (name == NULL) {
        return EINVAL;
    }

    if (strnlen(name, PTHREAD_DATA_NAME_MAX) >= PTHREAD_DATA_NAME_MAX) {
        return ERANGE;
    }

    pthread_mutex_t *mutex = pthread_get_box_mutex((UINT32)thread);
    if(mutex == NULL) {
        return EINVAL;
    }

    ret = pthread_mutex_lock(mutex);
    if (ret != ENOERR) {
        return ret;
    }

    data = pthread_get_data(thread);
    if (data == NULL) {
        goto ERR_OUT;
    }
    taskName = data->name;
    /* strcpy_s is kernel flash; strnlen above bounds the copy. */
    (VOID)memcpy(taskName, name, strnlen(name, PTHREAD_DATA_NAME_MAX) + 1);

    return pthread_mutex_unlock(mutex);

ERR_OUT:
    ret = pthread_mutex_unlock(mutex);
    if (ret != ENOERR) {
        return ret;
    }
    return EINVAL;
}
int pthread_key_create(pthread_key_t *key, void (*dtor)(void *))
{
    UINT32 intSave;
    pthread_key_t k;
    pthread_key_t count;
    PerboxPthreadKey *keyData = pthread_get_key_data();

    if (key == NULL) {
        return EINVAL;
    }

    if (dtor == NULL) {
        dtor = PthreadTsdDtorNoop;
    }

    if (keyData != NULL) {
        /* Box world: the table and its lock are per-box, in user memory. */
        if (pthread_mutex_lock(&keyData->keyLock) != ENOERR) {
            return EINVAL;
        }
        k = keyData->nextKey;
        for (count = 0; count < PTHREAD_KEYS_MAX; count++) {
            if (keyData->keys[k] == NULL) {
                keyData->keys[k] = dtor;
                keyData->nextKey = (pthread_key_t)((k + 1) % PTHREAD_KEYS_MAX);
                *key = k;
                (VOID)pthread_mutex_unlock(&keyData->keyLock);
                return ENOERR;
            }
            k = (pthread_key_t)((k + 1) % PTHREAD_KEYS_MAX);
        }
        (VOID)pthread_mutex_unlock(&keyData->keyLock);
        return EAGAIN;
    }

    intSave = LOS_IntLock();
    k = g_pthreadNextKey;
    for (count = 0; count < PTHREAD_KEYS_MAX; count++) {
        if (g_pthreadKeyDtors[k] == NULL) {
            g_pthreadKeyDtors[k] = dtor;
            g_pthreadNextKey = (pthread_key_t)((k + 1) % PTHREAD_KEYS_MAX);
            *key = k;
            LOS_IntRestore(intSave);
            return ENOERR;
        }
        k = (pthread_key_t)((k + 1) % PTHREAD_KEYS_MAX);
    }
    LOS_IntRestore(intSave);

    return EAGAIN;
}

int pthread_key_delete(pthread_key_t key)
{
    UINT32 intSave;
    VOID *value = NULL;
    VOID (*dtor)(VOID *) = NULL;
    _pthread_data *self = NULL;
    PerboxPthreadKey *keyData = pthread_get_key_data();

    if (key >= PTHREAD_KEYS_MAX) {
        return EINVAL;
    }

    if (keyData != NULL) {
        if (pthread_mutex_lock(&keyData->keyLock) != ENOERR) {
            return EINVAL;
        }
        if (keyData->keys[key] == NULL) {
            (VOID)pthread_mutex_unlock(&keyData->keyLock);
            return EAGAIN;
        }
        dtor = keyData->keys[key];
        keyData->keys[key] = NULL;
        (VOID)pthread_mutex_unlock(&keyData->keyLock);
    } else {
        intSave = LOS_IntLock();
        if (g_pthreadKeyDtors[key] == NULL) {
            LOS_IntRestore(intSave);
            return EAGAIN;
        }
        dtor = g_pthreadKeyDtors[key];
        g_pthreadKeyDtors[key] = NULL;
        LOS_IntRestore(intSave);
    }

    /* Run the destructor on the calling thread's value for this key. */
    self = pthread_get_self_data();
    value = (self != NULL) ? self->tsd[key] : NULL;
    if ((value != NULL) && (dtor != PthreadTsdDtorNoop)) {
        self->tsd[key] = NULL;
        if (keyData != NULL) {
            dtor(value);
        } else {
            intSave = LOS_IntLock();
            dtor(value);
            LOS_IntRestore(intSave);
        }
    }

    return ENOERR;
}

int pthread_setspecific(pthread_key_t key, const void *value)
{
    _pthread_data *self;

    if (key >= PTHREAD_KEYS_MAX) {
        return EINVAL;
    }

    if (!pthread_key_is_valid(key)) {
        return EAGAIN;
    }

    self = pthread_get_self_data();
    if (self == NULL) {
        return EINVAL;
    }

    self->tsd[key] = (VOID *)(UINTPTR)value;
    if (value != NULL) {
        self->tsd_used = 1;
    }

    return ENOERR;
}

void *pthread_getspecific(pthread_key_t key)
{
    _pthread_data *self;

    if (key >= PTHREAD_KEYS_MAX) {
        return NULL;
    }

    self = pthread_get_self_data();
    if (self == NULL) {
        return NULL;
    }

    return self->tsd[key];
}
