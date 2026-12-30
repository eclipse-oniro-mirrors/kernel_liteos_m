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

/* it_mcs_np.c - np domain registry (the scheduling module array): add a case with one extern and one array row; to disable a case, comment out its row and the count shrinks through sizeof. */
#include "mcs_test_proto.h"
#include "los_typedef.h"

extern VOID ItMcsNp001(VOID);
extern VOID ItMcsNp002(VOID);
extern VOID ItMcsNp003(VOID);
extern VOID ItMcsNp004(VOID);
extern VOID ItMcsNp005(VOID);
extern VOID ItMcsNp006(VOID);
extern VOID ItMcsNp007(VOID);
extern VOID ItMcsNp008(VOID);
extern VOID ItMcsNp009(VOID);
extern VOID ItMcsNp201(VOID);
extern VOID ItMcsNp202(VOID);
extern VOID ItMcsNp203(VOID);
extern VOID ItMcsNp204(VOID);
extern VOID ItMcsNp205(VOID);
extern VOID ItMcsNp206(VOID);
extern VOID ItMcsNp207(VOID);
extern VOID ItMcsNp208(VOID);
extern VOID ItMcsNp209(VOID);
extern VOID ItMcsNp210(VOID);
extern VOID ItMcsNp211(VOID);
extern VOID ItMcsNp212(VOID);
extern VOID ItMcsNp301(VOID);

const mcs_case_fn_t mcs_cases_np[] = {
    ItMcsNp001,
    ItMcsNp002,
    ItMcsNp003,
    ItMcsNp004,
    ItMcsNp005,
    ItMcsNp006,
    ItMcsNp007,
    ItMcsNp008,
    ItMcsNp009,
    ItMcsNp201,
    ItMcsNp202,
    ItMcsNp203,
    ItMcsNp204,
    ItMcsNp205,
    ItMcsNp206,
    ItMcsNp207,
    ItMcsNp208,
    ItMcsNp209,
    ItMcsNp210,
    ItMcsNp211,
    ItMcsNp212,
    ItMcsNp301,
};
const int mcs_cases_np_count = sizeof(mcs_cases_np) / sizeof(mcs_cases_np[0]);

const mcs_module_t mcs_module_np = { "np", mcs_cases_np, sizeof(mcs_cases_np) / sizeof(mcs_cases_np[0]) };
