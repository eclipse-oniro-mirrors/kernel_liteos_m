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
/* los_box_param.c - BOX handling for kernel APIs that receive user pointers.
 *
 * The kernel base modules keep their upstream control flow and gain nothing
 * but call sites of the form
 *
 *     #ifdef LOSCFG_BOX
 *     <one call into this file>
 *     #endif
 *
 * Everything that knows about box user tasks - who they are, which addresses
 * they may hand over, what has to be copied so the kernel keeps no user
 * pointer - is implemented here, in the BOX directory.
 */

#include "los_typedef.h"
#include "securec.h"
#include "los_error.h"
#include "los_queue.h"
#include "los_memory.h"
#include "los_memory_pri.h"   /* LosMemPoolInfo: kernel heap bounds */
#include "los_task_pri.h"
#include "los_exc.h"          /* OS_EXC_ACTIVE */
#include "los_box_pri.h"
#include "los_box_param.h"

#ifdef LOSCFG_BOX

#ifdef __cplusplus
extern "C" {
#endif

/* ---- caller classification ---- */

BOOL OsBoxHasUserParams(VOID)
{
    return OS_INT_INACTIVE && !OS_EXC_ACTIVE && !IS_TRUST_CONTEXT(OsGetCurBoxCB());
}

/* ---- scalar and struct outputs: writable and naturally aligned ---- */

UINT32 OsCheckUserOutput(UINTPTR address, UINT32 size, UINT32 alignment)
{
    if (address == 0U) {
        return LOS_NOK;
    }
    if (!OsBoxHasUserParams()) {
        return LOS_OK;
    }
    if ((address & (alignment - 1U)) != 0U) {
        return LOS_NOK;
    }
    return OsCheckValidDataAddr(address, size);
}

/* ---- readable buffers: box data or box rodata ---- */

UINT32 OsCheckValidReadAddr(UINTPTR address, UINT32 len)
{
    if (OsCheckValidDataAddr(address, len) == LOS_OK) {
        return LOS_OK;
    }
    return OsCheckValidRodataAddr(address, len);
}

UINT32 OsCopyStringFromUser(CHAR *dst, const CHAR *src, UINT32 capacity)
{
    UINT32 i;
    UINTPTR address = (UINTPTR)src;

    if ((dst == NULL) || (src == NULL)) {
        return LOS_NOK;
    }
    for (i = 0; i < capacity; ++i, ++address) {
        if (OsCheckValidReadAddr(address, 1) != LOS_OK) {
            return LOS_NOK;
        }
        dst[i] = *(const CHAR *)address;
        if (dst[i] == '\0') {
            return i;
        }
    }
    return capacity;
}

/* ---- task create (called from the box create core in los_task_box.c) ----
 * Validates the caller's pointers and copies the init structure into kernel
 * storage, so the kernel never reads the user structure again afterwards.
 * *initParamInOut is switched to the kernel copy. */
UINT32 OsBoxTaskCreateParamCheck(UINT32 *taskId, TSK_INIT_PARAM_S **initParamInOut,
                                 TSK_INIT_PARAM_S *initCopy)
{
    TSK_INIT_PARAM_S *initParam = *initParamInOut;
    CHAR name[LOS_TASK_NAMELEN];
    UINT32 len;

    if ((((UINTPTR)initParam & (__alignof__(*initParam) - 1U)) != 0U) ||
        (OS_CHECK_USER_OUTPUT(taskId) != LOS_OK) ||
        (OsCopyFromUser(initCopy, initParam, sizeof(*initCopy)) != LOS_OK)) {
        return LOS_ERRNO_TSK_PTR_NULL;
    }
    /* The name is checked from the kernel copy, so it cannot change between
     * this check and the later copy into the task's name slot. */
    len = OsCopyStringFromUser(name, initCopy->pcName, sizeof(name));
    /* LOS_NOK: unreadable; sizeof(name): no terminator within the room. */
    if ((len == LOS_NOK) || (len >= sizeof(name))) {
        return LOS_ERRNO_TSK_PTR_NULL;
    }
    *initParamInOut = initCopy;
    return LOS_OK;
}

/* ---- task-name copies ----
 * The kernel prints a task's name on faults and copies it out through
 * LOS_TaskInfoGet, so a task created by a box user task must not keep its
 * name in user memory. Each box task owns one slot here, found from its task
 * id (box id + pool index), so the task control block stays upstream.
 * A slot is live exactly while its task is. */
typedef struct {
    CHAR name[LOS_TASK_NAMELEN];
    BOOL used;
} BoxTaskName;

STATIC BoxTaskName g_boxTaskName[LOSCFG_BASE_BOX_MAX_LIMIT][LOSCFG_BOX_TASK_NAME_SLOTS];

STATIC BoxTaskName *OsBoxTaskNameSlot(UINT32 taskId)
{
    UINT32 boxId = OS_BOX_GET_BID(taskId);
    UINT32 idx = OS_BOX_GET_ID(taskId);

    if ((boxId >= LOSCFG_BASE_BOX_MAX_LIMIT) || (idx >= LOSCFG_BOX_TASK_NAME_SLOTS) ||
        (idx >= g_boxCBArr[boxId].boxResTaskNum)) {
        return NULL;
    }
    return &g_boxTaskName[boxId][idx];
}

/* ---- task name (called once the task id is known) ----
 * Copies the user-supplied name into the task's slot and points the TCB's
 * taskName at it. A kernel caller passes a kernel string that is kept as is. */
VOID OsBoxTaskNameKeep(UINT32 taskId, LosTaskCB *taskCB, const CHAR *name)
{
    BoxTaskName *slot = OsBoxTaskNameSlot(taskId);

    if (!OsBoxHasUserParams() || (slot == NULL)) {
        return;
    }
    /* validated in OsBoxTaskCreateParamCheck: readable, terminator inside the room */
    (VOID)OsCopyStringFromUser(slot->name, name, sizeof(slot->name));
    slot->used = TRUE;
    taskCB->taskName = slot->name;
}

/* ---- task delete (called from OsTaskResRelease in los_task_box.c) ---- */

VOID OsBoxTaskNameRelease(UINT32 taskId)
{
    BoxTaskName *slot = OsBoxTaskNameSlot(taskId);

    if ((slot != NULL) && slot->used) {
        (VOID)memset_s(slot, sizeof(*slot), 0, sizeof(*slot));
    }
}

/* ---- queue ID output (called at the top of LOS_QueueCreate) ---- */

UINT32 OsBoxQueueCreateCheck(UINT32 *queueID)
{
    if (OS_CHECK_USER_OUTPUT(queueID) != LOS_OK) {
        return LOS_ERRNO_QUEUE_CREAT_PTR_NULL;
    }
    return LOS_OK;
}

/* ---- queue name (called before the kernel allocates anything) ----
 * A name handed in by a box user task lies in user memory. It is copied into
 * kernel memory and *nameInOut is switched to the copy, so the queue never
 * keeps a user address. A kernel caller's name (a string constant) is kept
 * as is.
 *
 * On failure the caller must not create the queue: going on would leave the
 * user address in place. Nothing has been allocated by the caller at this
 * point, so it can simply return the error. */
UINT32 OsBoxQueueNameCopy(const CHAR **nameInOut)
{
    const CHAR *name = *nameInOut;
    UINT32 len;
    CHAR *copy;

    if (!OsBoxHasUserParams() || (name == NULL)) {
        return LOS_OK;
    }
    len = OsStrlenFromUser(name, OS_NULL_SHORT);
    /* OsStrlenFromUser returns 0 both for an empty string and for an
     * unreadable one; only the empty string reads back as '\0'. */
    if ((len >= OS_NULL_SHORT) || ((len == 0U) && (name[0] != '\0')) ||
        (OsCheckValidReadAddr((UINTPTR)name, len + 1U) != LOS_OK)) {
        return LOS_ERRNO_QUEUE_CREAT_PTR_NULL;
    }
    copy = (CHAR *)LOS_MemAlloc(m_aucSysMem0, len + 1U);
    if (copy == NULL) {
        return LOS_ERRNO_QUEUE_CREATE_NO_MEMORY;
    }
    if (OsCopyStringFromUser(copy, name, len + 1U) > len) {
        (VOID)LOS_MemFree(m_aucSysMem0, copy);
        return LOS_ERRNO_QUEUE_CREAT_PTR_NULL;
    }
    *nameInOut = copy;
    return LOS_OK;
}

/* Does this name point at a kernel copy made above?
 * Only memory inside the kernel heap may be handed back to it. A name
 * supplied by a box user task lies in that box's memory, and a kernel
 * caller's name is a string constant in kernel rodata: neither is in the
 * heap, so neither is freed. The copy is the only thing that is. */
STATIC BOOL OsBoxQueueNameIsKernelCopy(const VOID *name)
{
    const LosMemPoolInfo *pool = (const LosMemPoolInfo *)(const VOID *)m_aucSysMem0;
    UINTPTR addr = (UINTPTR)name;
    UINTPTR start = (UINTPTR)pool->pool;

    return (addr >= start) && (addr < (start + pool->poolSize));
}

/* Release a kernel copy by name. The pointer is cleared, so a second release
 * of the same copy does nothing: two cleanup paths may both call this. */
VOID OsBoxQueueNameRelease(const CHAR **nameInOut)
{
    if (!OsBoxQueueNameIsKernelCopy(*nameInOut)) {
        return;
    }
    (VOID)LOS_MemFree(m_aucSysMem0, (VOID *)(UINTPTR)*nameInOut);
    *nameInOut = NULL;
}

/* ---- queue name (called on queue delete and on a failed create) ----
 * Releases the copy held by the queue, if there is one. */
VOID OsBoxQueueNameFree(LosQueueCB *queueCB)
{
    const CHAR *name = (const CHAR *)queueCB->queueName;

    OsBoxQueueNameRelease(&name);
    queueCB->queueName = (UINT8 *)(UINTPTR)name;
}

/* ---- queue read (called before the kernel's own parameter check) ----
 * Validates the caller's size pointer and the whole write buffer, then
 * switches *bufferSizeInOut to a kernel-owned snapshot. A kernel caller
 * keeps its own pointer. *userSize receives the caller's pointer (NULL for
 * a kernel caller) for the write-back after the read. */
UINT32 OsBoxQueueReadParamCheck(VOID *bufferAddr, UINT32 **bufferSizeInOut,
                                UINT32 *kernelSize, UINT32 **userSize)
{
    UINT32 capacity;

    *userSize = NULL;
    if (!OsBoxHasUserParams()) {
        return LOS_OK;
    }
    if (OS_CHECK_USER_OUTPUT(*bufferSizeInOut) != LOS_OK) {
        return LOS_ERRNO_QUEUE_READ_PTR_NULL;
    }
    capacity = *(const volatile UINT32 *)(*bufferSizeInOut);
    if ((capacity != 0U) && (OsCheckValidDataAddr((UINTPTR)bufferAddr, capacity) != LOS_OK)) {
        return LOS_ERRNO_QUEUE_READ_PTR_NULL;
    }
    *kernelSize = capacity;
    *userSize = *bufferSizeInOut;
    *bufferSizeInOut = kernelSize;
    return LOS_OK;
}

/* ---- queue read (called after the kernel's operation) ----
 * The read updated the kernel snapshot; hand the resulting size back to the
 * caller only when the read succeeded. */

VOID OsBoxQueueReadSizeWriteBack(UINT32 ret, UINT32 *userSize, UINT32 kernelSize)
{
    if ((ret == LOS_OK) && (userSize != NULL)) {
        *userSize = kernelSize;
    }
}

/* ---- queue write (called before the kernel's own parameter check) ---- */

UINT32 OsBoxQueueWriteParamCheck(const VOID *bufferAddr, UINT32 bufferSize)
{
    if (OsBoxHasUserParams() && (OsCheckValidReadAddr((UINTPTR)bufferAddr, bufferSize) != LOS_OK)) {
        return LOS_ERRNO_QUEUE_WRITE_PTR_NULL;
    }
    return LOS_OK;
}

#ifdef __cplusplus
}
#endif

#endif /* LOSCFG_BOX */
