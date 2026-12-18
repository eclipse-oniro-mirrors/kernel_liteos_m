/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and in binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of
 *    conditions and the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 *    to endorse or promote products derived from this software without specific prior written
 *    permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY
 * DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING,
 * BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY
 * OF SUCH DAMAGE.
 */

/*
 * SPLIT payload exercising kernel-API calls from inside a loaded module:
 * creates a task via LOS_TaskCreate, runs its own logic over globals, calls
 * LOS_TaskDelay (yield/schedule switches), uses a kernel computation API,
 * and returns to the module task which then finishes and exits the so.
 * All kernel symbols are resolved through the dynload OS symbol table.
 */

/* Kernel APIs resolved at load time from the OS symbol table. */
typedef unsigned int (*TSK_ENTRY_FUNC_ALIAS)(unsigned int);
typedef struct {
    TSK_ENTRY_FUNC_ALIAS pfnTaskEntry;
    unsigned short usTaskPrio;
    unsigned int uwArg;
    unsigned int uwStackSize;
    char *pcName;
    unsigned int uwResved;
} TSK_INIT_PARAM_S_ALIAS;
extern unsigned int LOS_TaskCreate(unsigned int *taskId, void *initParam);
extern unsigned int LOS_TaskDelete(unsigned int taskId);
extern void LOS_TaskDelay(unsigned int ticks);
extern unsigned long long LOS_TickCountGet(void);   /* kernel time: tick count */

int task_state = 0;                 /* .data: shared state across so tasks */
static int task_done;               /* .bss: finished flag of the inner task */
static unsigned long long tick_snap; /* .bss: time snapshot from the inner task */

/* Entry of the task the so itself creates: reads kernel time, accumulates a
 * digest from the tick value (kernel-API math), writes globals, then exits. */
static unsigned int mod_task_entry(unsigned int arg)
{
    unsigned long long now;
    unsigned int digest;
    unsigned int i;

    (void)arg;
    now = LOS_TickCountGet();       /* kernel time API from the inner task */
    tick_snap = now;
    digest = (unsigned int)now ^ (unsigned int)(now >> 32); /* 32: fold hi/lo */
    for (i = 0; i < 4; i++) {       /* 4: rounds of kernel-value math */
        digest = digest * 31u + i;  /* 31: prime mixer */
    }
    task_state += 1 + (int)(digest & 0x3); /* 0x3: bounded jitter, 1..4 */
    task_done = 1;
    return 0;
}

/*
 * Module-side run() for the test case:
 * 1. create a task whose entry lives inside this so,
 * 2. run module logic over globals,
 * 3. delay a few ticks (task switches between the module task and the inner
 *    task - the world's r9 GOT base must survive every switch),
 * 4. wait for the inner task to finish (state machine via globals),
 * 5. delete the inner task and return the accumulated state.
 */
int mod_task_run(void)
{
    unsigned int taskId = 0xFFFFFFFF; /* 0xFFFFFFFF: invalid task id sentinel */
    unsigned int ret;
    unsigned int loop;

    TSK_INIT_PARAM_S_ALIAS initParam = {0};
    initParam.pfnTaskEntry = mod_task_entry;
    initParam.usTaskPrio = 25;       /* 25: below the test task priority */
    initParam.uwStackSize = 1024;    /* 1024: LOSCFG_BASE_CORE_TSK_MIN_STACK_SIZE floor */
    initParam.pcName = "modTask";

    ret = LOS_TaskCreate(&taskId, &initParam);
    if (ret != 0) {                  /* 0: LOS_OK */
        return -1;
    }
    /* Module logic over globals while the inner task runs. */
    for (loop = 0; loop < 4; loop++) { /* 4: iterations */
        task_state += 2;             /* 2: module-side increment */
        LOS_TaskDelay(2);            /* 2:ticks - yield to the inner task */
    }

    /* Wait for the inner task to set its done flag (bounded by delay). */
    loop = 0;
    while ((task_done == 0) && (loop < 10)) { /* 10: bounded wait */
        LOS_TaskDelay(2);            /* 2:ticks */
        loop++;
    }

    (void)LOS_TaskDelete(taskId);

    if (task_done == 0) {
        return -2;                   /* inner task never completed */
    }
    if (tick_snap == 0) {
        return -3;                   /* inner task never read kernel time */
    }
    /* inner contribution 1..4 + module 2*4 = 9..12, verified by the case. */
    return task_state;
}
