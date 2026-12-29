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

/* it_mcs_umt.c — umt 域注册表（调度模块数组；加用例=extern+数组行各一行；
 * 屏蔽单用例：注释对应数组行即可，count 由 sizeof 自动收缩） */
#include "mcs_test_proto.h"
#include "los_typedef.h"

extern VOID ItMcsUmt001(VOID);
extern VOID ItMcsUmt201(VOID);
extern VOID ItMcsUmt202(VOID);
extern VOID ItMcsUmt203(VOID);
extern VOID ItMcsUmt204(VOID);
extern VOID ItMcsUmt205(VOID);
extern VOID ItMcsUmt301(VOID);

const mcs_case_fn_t mcs_cases_umt[] = {
    ItMcsUmt001,
    // ItMcsUmt201,   /* 临时屏蔽：UmtHost 域：EXEC_UMT 0x340-346 host 侧未实现（host_e2e 阶段补） */
    // ItMcsUmt202,   /* 临时屏蔽：同上 */
    // ItMcsUmt203,   /* 临时屏蔽：同上 */
    // ItMcsUmt204,   /* 临时屏蔽：同上 */
    // ItMcsUmt205,   /* 临时屏蔽：同上 */
    ItMcsUmt301,
};
const int mcs_cases_umt_count = sizeof(mcs_cases_umt) / sizeof(mcs_cases_umt[0]);

/* 模块描述（sizeof 同单元计算，屏蔽数组行后 count 自动收缩） */
const mcs_module_t mcs_module_umt = { "umt", mcs_cases_umt, sizeof(mcs_cases_umt) / sizeof(mcs_cases_umt[0]) };
