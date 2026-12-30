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

/* it_mcs_system.c - system domain registry (the scheduling module array): add a case with one extern and one array row; to disable a case, comment out its row and the count shrinks through sizeof. */
#include "mcs_test_proto.h"
#include "los_typedef.h"

extern VOID ItMcsSystem001(VOID);
extern VOID ItMcsSystem002(VOID);
extern VOID ItMcsSystem201(VOID);
extern VOID ItMcsSystem202(VOID);
extern VOID ItMcsSystem203(VOID);
extern VOID ItMcsSystem204(VOID);
extern VOID ItMcsSystem205(VOID);
extern VOID ItMcsSystem206(VOID);
extern VOID ItMcsSystem207(VOID);
extern VOID ItMcsSystem208(VOID);
extern VOID ItMcsSystem209(VOID);
extern VOID ItMcsSystem210(VOID);
extern VOID ItMcsSystem211(VOID);
extern VOID ItMcsSystem212(VOID);
extern VOID ItMcsSystem301(VOID);

const mcs_case_fn_t mcs_cases_system[] = {
    ItMcsSystem001,
    ItMcsSystem204,
    ItMcsSystem205,
    ItMcsSystem206,
    ItMcsSystem207,
    ItMcsSystem208,
    ItMcsSystem209,
    ItMcsSystem212,
};
const int mcs_cases_system_count = sizeof(mcs_cases_system) / sizeof(mcs_cases_system[0]);

const mcs_module_t mcs_module_system = { "system", mcs_cases_system, sizeof(mcs_cases_system) / sizeof(mcs_cases_system[0]) };
