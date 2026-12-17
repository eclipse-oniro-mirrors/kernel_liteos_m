/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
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
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
 * IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
 * THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#ifndef BOXES_RES_CONF_H
#define BOXES_RES_CONF_H

#include "los_typedef.h"
#include "los_sec_pri.h"
#include "los_task_pri.h"
#include "los_event_pri.h"
#include "los_mux_pri.h"
#include "los_queue_pri.h"
#include "los_sem_pri.h"
#include "los_shmem_pri.h"
#include "los_swtmr_pri.h"
#ifdef LOSCFG_BASE_IPC_CONDVAR
#include "los_condvar_pri.h"   /* LosCondVarCB (boxes_res_auto.cfg externs) */
#endif

/* Box resource pools live in the user read-only window (PMP 24: kernel RW,
 * user R); the section macro is pinned here and board.ld.in routes .box.res
 * into .USER_READONLY_DATA. */
#ifndef LITE_OS_SEC_BOX_RESSPACE
#define LITE_OS_SEC_BOX_RESSPACE                __attribute__((section(".box.res")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

#include "boxes_res_auto.cfg"

#ifdef __cplusplus
}
#endif

#endif /* BOXES_RES_CONF_H */
