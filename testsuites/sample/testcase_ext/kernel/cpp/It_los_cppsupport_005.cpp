/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 * conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 * of conditions and the following disclaimer in the documentation and/or other materials
 * provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 * to endorse or promote products derived from this software without specific prior written
 * permission.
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
 * Description: cppsupport test case 005
 */

/* 005: global destructor semantics (from language-suite 042) */

#include "It_los_cppsupport.h"
#include "It_los_cppsupport_abi.h"

unsigned int g_cppApiDtorCount = 0;
unsigned int g_cppApiDtorFiniFlag = 0;

class TestDtorGlobal {
public:
    TestDtorGlobal() { ++g_cppApiDtorCount; }
    ~TestDtorGlobal() {} /* registered via __cxa_atexit, never auto-runs */
};

TestDtorGlobal g_cppApiDtorObj; /* the global under test */

static void CppApiDtorFiniEntry(void)
{
    g_cppApiDtorFiniFlag = 0x42;
}

__attribute__((section(".fini_array"), used)) static void (*g_cppApiDtorFiniEntry)(void) = CppApiDtorFiniEntry;

static UINT32 TestCase(VOID)
{
    /* 循环重入: 上轮手动 .fini_array 逆走已把 flag 置 0x42, 轮 2 断言
     * "dtor 未自动触发(==0)"误杀(实测 Errline 39/RetCode 0x42)。入口复位。 */
    g_cppApiDtorFiniFlag = 0;

    /* ctor ran once via the walk */
    ICUNIT_ASSERT_EQUAL(g_cppApiDtorCount, 1, g_cppApiDtorCount);

    /* dtor not auto-invoked */
    ICUNIT_ASSERT_EQUAL(g_cppApiDtorFiniFlag, 0, g_cppApiDtorFiniFlag);

    /* manual trigger: reverse walk */
    typedef void (*FiniFn)(void);
    FiniFn *begin = reinterpret_cast<FiniFn *>(&__fini_array_start);
    FiniFn *end = reinterpret_cast<FiniFn *>(&__fini_array_end);
    FiniFn *it;
    for (it = end; it > begin;) {
        --it;
        (*it)();
    }
    ICUNIT_ASSERT_EQUAL(g_cppApiDtorFiniFlag, 0x42, g_cppApiDtorFiniFlag);
    return LOS_OK;
}

VOID ItLosCppsupport005(VOID) // IT_Layer_ModuleORFeature_No
{
    TEST_ADD_CASE((iCHAR *)"ItLosCppsupport005", TestCase, TEST_LOS, TEST_FN_KERNELEXT_CPPSUPPORT,
                  TEST_LEVEL0, TEST_FUNCTION);
}
