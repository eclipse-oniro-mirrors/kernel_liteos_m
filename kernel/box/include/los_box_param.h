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

/* los_box_param.h - BOX hooks for kernel APIs that receive user pointers.
 *
 * The kernel base modules call these from one-line call sites guarded by
 * #ifdef LOSCFG_BOX; the implementations live in kernel/box/los_box_param.c.
 */
#ifndef LOS_BOX_PARAM_H
#define LOS_BOX_PARAM_H

#include "los_typedef.h"
#include "los_error.h"
#include "los_task.h"          /* TSK_INIT_PARAM_S, LOS_TASK_NAMELEN */
#include "los_queue.h"          /* LosQueueCB */

#ifdef __cplusplus
extern "C" {
#endif

#ifdef LOSCFG_BOX

/* TRUE when the current call carries pointers that came from a box user task. */
extern BOOL OsBoxHasUserParams(VOID);

/* Typed output (a scalar or struct the kernel writes back): the whole object
 * must be writable and naturally aligned. NULL is rejected as well. A kernel
 * caller passes unchecked. */
#define OS_CHECK_USER_OUTPUT(ptr) \
    OsCheckUserOutput((UINTPTR)(ptr), sizeof(*(ptr)), __alignof__(*(ptr)))
extern UINT32 OsCheckUserOutput(UINTPTR address, UINT32 size, UINT32 alignment);

/* Readable buffer: the whole range must lie in box data or box rodata. */
extern UINT32 OsCheckValidReadAddr(UINTPTR address, UINT32 len);

/* Copy a user string into kernel storage. Returns the length before NUL,
 * capacity if no NUL was found, or LOS_NOK on an unreadable byte. */
extern UINT32 OsCopyStringFromUser(CHAR *dst, const CHAR *src, UINT32 capacity);

/* Task create: validate the caller's pointers and switch to a kernel copy. */
extern UINT32 OsBoxTaskCreateParamCheck(UINT32 *taskId, TSK_INIT_PARAM_S **initParamInOut,
                                        TSK_INIT_PARAM_S *initCopy);

/* Task name: keep a user-supplied name in BOX-owned kernel memory. */
#define LOSCFG_BOX_TASK_NAME_SLOTS    16U   /* >= every box's task pool size */
extern VOID OsBoxTaskNameKeep(UINT32 taskId, LosTaskCB *taskCB, const CHAR *name);
extern VOID OsBoxTaskNameRelease(UINT32 taskId);

/* Queue create: validate the ID output, then keep a kernel copy of the name
 * (queueName points at the copy; release it on delete or a failed create). */
extern UINT32 OsBoxQueueCreateCheck(UINT32 *queueID);
/* Copy a user-supplied name into kernel memory; *nameInOut then points at
 * the copy. On failure the caller must not create the queue. */
extern UINT32 OsBoxQueueNameCopy(const CHAR **nameInOut);
/* Release such a copy (clears *nameInOut); by name or through the queue. */
extern VOID OsBoxQueueNameRelease(const CHAR **nameInOut);
extern VOID OsBoxQueueNameFree(LosQueueCB *queueCB);

/* Queue read: validate the buffers and switch to a kernel size snapshot;
 * write the resulting size back afterwards. */
extern UINT32 OsBoxQueueReadParamCheck(VOID *bufferAddr, UINT32 **bufferSizeInOut,
                                       UINT32 *kernelSize, UINT32 **userSize);
extern VOID OsBoxQueueReadSizeWriteBack(UINT32 ret, UINT32 *userSize, UINT32 kernelSize);

/* Queue write: validate the source buffer. */
extern UINT32 OsBoxQueueWriteParamCheck(const VOID *bufferAddr, UINT32 bufferSize);

#else /* LOSCFG_BOX */

/* BOX off: every caller is trusted kernel code, the upstream behaviour stands.
 * The queue hooks are only called from inside #ifdef LOSCFG_BOX blocks, so
 * they need no BOX-off form. */
#define OS_CHECK_USER_OUTPUT(ptr)                       (LOS_OK)

#endif /* LOSCFG_BOX */

#ifdef __cplusplus
}
#endif

#endif /* LOS_BOX_PARAM_H */
