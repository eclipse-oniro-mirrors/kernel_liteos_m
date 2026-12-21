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

#ifndef SYSCALLS_NUM_H
#define SYSCALLS_NUM_H
#define LOSCFG_SYSCALL_NUM  187

#define SYSCALL_NUM_TASK_USR_EXIT  36

#define SYSCALL_NUM_TASK_DELAY              2
#define SYSCALL_NUM_PRINTSTR              130
#define SYSCALL_NUM_OFFSETTEST            131
#define SYSCALL_NUM_UARTPUTS              132

#define SYSCALL_NUM_TASK_EVENT_READ       133
#define SYSCALL_NUM_TASK_EVENT_WRITE      134

#define SYSCALL_NUM_SWTMR_CREATE          135
#define SYSCALL_NUM_SWTMR_START           136
#define SYSCALL_NUM_SWTMR_STOP            137
#define SYSCALL_NUM_SWTMR_DELETE          138
#define SYSCALL_NUM_SWTMR_HANDLER_GET     139
#define SYSCALL_NUM_SWTMR_USR_TASK_INIT   140

#define SYSCALL_NUM_SWTMR_TIMEGET        156
#define SYSCALL_NUM_SWTMR_USR_INIT       157

#define SYSCALL_NUM_CURR_NANOSEC          20
#define SYSCALL_NUM_GET_CPU_CYCLE         22

#define SYSCALL_NUM_EVENT_CREATE           141
#define SYSCALL_NUM_EVENT_DELETE           142
#define SYSCALL_NUM_EVENT_READ_SID         143
#define SYSCALL_NUM_EVENT_WRITE_SID        144
#define SYSCALL_NUM_EVENT_POLL_SID         145
#define SYSCALL_NUM_EVENT_CLEAR_SID        146

#define SYSCALL_NUM_QUEUE_CREATE           147
#define SYSCALL_NUM_QUEUE_DELETE           148
#define SYSCALL_NUM_QUEUE_WRITE_COPY       149
#define SYSCALL_NUM_QUEUE_READ_COPY        150

#define SYSCALL_NUM_EVENT_WRITE_ONCE_SID   151

#define SYSCALL_NUM_COND_CREATE            152
#define SYSCALL_NUM_COND_DELETE            153
#define SYSCALL_NUM_COND_SIGNAL            154
#define SYSCALL_NUM_COND_WAIT              155

#define SYSCALL_NUM_TASK_CREATE_STATIC      1
#define SYSCALL_NUM_TASK_PRIGET              4
#define SYSCALL_NUM_TASK_CURPRISET           5
#define SYSCALL_NUM_TASK_YIELD               6
#define SYSCALL_NUM_TASK_LOCK                7
#define SYSCALL_NUM_TASK_UNLOCK              8
#define SYSCALL_NUM_TASK_INFOGET             9
#define SYSCALL_NUM_TASK_STATUSGET           10
#define SYSCALL_NUM_TASK_DELETE              11
#define SYSCALL_NUM_TASK_RESUME              12
#define SYSCALL_NUM_TASK_SUSPEND             13
#define SYSCALL_NUM_TASK_PRISET              14
#define SYSCALL_NUM_TASK_CREATEONLY_STATIC   15
#define SYSCALL_NUM_TASK_CREATEONLY_DYN      38
#define SYSCALL_NUM_TASK_GET_RECYCLE_STK     39

#define SYSCALL_NUM_TASK_CURTASKIDGET         3
#define SYSCALL_NUM_TASK_DETACH              16
#define SYSCALL_NUM_TASK_JOIN                17
#define SYSCALL_NUM_TASK_RES_RECYCLE         18
#define SYSCALL_NUM_TASK_OS_DELETE           19

#define SYSCALL_NUM_MUX_CREATE     75
#define SYSCALL_NUM_MUX_DELETE     76
#define SYSCALL_NUM_MUX_PEND       77
#define SYSCALL_NUM_MUX_POST       78
#define SYSCALL_NUM_MUX_HELD       79

#define SYSCALL_NUM_SEM_CREATE     80
#define SYSCALL_NUM_SEM_DELETE     81
#define SYSCALL_NUM_SEM_PEND       82
#define SYSCALL_NUM_SEM_POST       83
#define SYSCALL_NUM_SEM_GETVALUE   84

#define SYSCALL_NUM_SEM_BINARY_CREATE       85
#define SYSCALL_NUM_QUEUE_CREATE_STATIC     86
#define SYSCALL_NUM_QUEUE_INFOGET           87
#define SYSCALL_NUM_QUEUE_WRITE_HEAD_COPY   88

#define SYSCALL_NUM_MSLEEP               158
#define SYSCALL_NUM_MDELAY               159
#define SYSCALL_NUM_UDELAY               160
#define SYSCALL_NUM_SYSCYCLEGET          161
#define SYSCALL_NUM_CYCLEPERTICKGET      162
#define SYSCALL_NUM_MUX_SETATTR          163

#define SYSCALL_NUM_LD_BOX_DLINFO_PREPARE  164
#define SYSCALL_NUM_ARCH_DYNLOAD_FINISH    165
#define SYSCALL_NUM_LD_BOX_MEMPROT_RESET   166
#define SYSCALL_NUM_LD_UPDATE_DL_STATUS    167
#define SYSCALL_NUM_LD_DL_GOTBASE_SET      185
#define SYSCALL_NUM_LD_DL_GOTBASE_GET      186

#define SYSCALL_NUM_SHM_CREATE           168
#define SYSCALL_NUM_SHM_GET              169
#define SYSCALL_NUM_SHM_SET_ACCESS_FLAG  170
#define SYSCALL_NUM_SHM_ATTACH           171
#define SYSCALL_NUM_SHM_DETACH           172
#define SYSCALL_NUM_SHM_DELETE           173

#define SYSCALL_NUM_SID_GRANT            174
#define SYSCALL_NUM_SID_DEGRANT          175
#define SYSCALL_NUM_SID_CHECK_GRANTED    176
#define SYSCALL_NUM_SID_CHECKBOX_GRANTED 177

#define SYSCALL_NUM_FS_OPEN               178
#define SYSCALL_NUM_FS_CLOSE              179
#define SYSCALL_NUM_FS_READ               180
#define SYSCALL_NUM_FS_WRITE              181
#define SYSCALL_NUM_FS_LSEEK              182
#define SYSCALL_NUM_FS_ACCESS             183
#define SYSCALL_NUM_FS_STAT               184

#endif
