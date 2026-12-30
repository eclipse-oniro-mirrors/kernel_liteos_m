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

/* it_mcs_combo.c - combo domain registry (the scheduling module array). Adding a case means one extern and
 * one array row; to disable a case, comment out its array row and the count shrinks through sizeof. */
#include "mcs_test_proto.h"
#include "los_typedef.h"

extern VOID ItMcsCombo401(VOID);
extern VOID ItMcsCombo402(VOID);
extern VOID ItMcsCombo403(VOID);
extern VOID ItMcsCombo404(VOID);
extern VOID ItMcsCombo405(VOID);
extern VOID ItMcsCombo406(VOID);
extern VOID ItMcsCombo407(VOID);
extern VOID ItMcsCombo408(VOID);
extern VOID ItMcsCombo409(VOID);
extern VOID ItMcsCombo410(VOID);
extern VOID ItMcsCombo411(VOID);
extern VOID ItMcsCombo412(VOID);
extern VOID ItMcsCombo413(VOID);
extern VOID ItMcsCombo414(VOID);

const mcs_case_fn_t mcs_cases_combo[] = {
    ItMcsCombo401,
    ItMcsCombo402,
    ItMcsCombo403,
    ItMcsCombo404,
    ItMcsCombo405,
    ItMcsCombo406,
    ItMcsCombo407,
    ItMcsCombo408,
    ItMcsCombo409,
    ItMcsCombo410,
    ItMcsCombo411,
    ItMcsCombo412,
    ItMcsCombo413,
    ItMcsCombo414,
};
const int mcs_cases_combo_count = sizeof(mcs_cases_combo) / sizeof(mcs_cases_combo[0]);

/* Module description (sizeof is computed per unit, so the count shrinks when a row is commented out) */
const mcs_module_t mcs_module_combo = { "combo", mcs_cases_combo, sizeof(mcs_cases_combo) / sizeof(mcs_cases_combo[0]) };
