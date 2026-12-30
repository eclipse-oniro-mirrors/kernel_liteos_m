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

/*
 * Description: cppsupport test case 004
 */

#include "osTest.h"
#include "It_los_cppsupport.h"

/* ItLosCppsupport004: C++ global-object lifecycle on this firmware.
 *
 * The fixture object in cppsupport_cpp_obj.cpp has BOTH a constructor and a
 * destructor:
 *  - its ctor ran from the .init_array walk in board main()
 *    (LOS_CppSystemInit, NO_SCATTER) exactly once, BEFORE the scheduler
 *    started - asserted via the ctor counter and the magic it stores;
 *  - its dtor registration resolved through the cppsupport
 *    __cxa_atexit/__dso_handle stubs (without them the link would fail with
 *    undefined symbols) - asserted by calling the stub the same way the
 *    compiler-emitted ctor code does;
 *  - the destructor itself NEVER runs (no exit()/fini_array walk) - nothing
 *    to assert positively; the dtor counter staying at 0 over the whole
 *    suite run is the ongoing evidence. */

/* Summary: Cpp; expects OK/1/0xC0DEC0DE. */
static UINT32 TestCase(VOID)
{
    /* Constructor ran exactly once, before the scheduler started. */
    ICUNIT_ASSERT_EQUAL(CppTestCtorCount(), 1, CppTestCtorCount());
    /* Object state written by the constructor is intact. */
    ICUNIT_ASSERT_EQUAL(CppTestMagic(), 0xC0DEC0DE, CppTestMagic());
    /* __cxa_atexit/__dso_handle stub callable exactly like the compiler
     * emits it from a destructor-bearing ctor. */
    ICUNIT_ASSERT_EQUAL(CppTestCxaAtexitCall(), 0, CppTestCxaAtexitCall());

    return LOS_OK;
}

VOID ItLosCppsupport004(VOID) // IT_Layer_ModuleORFeature_No
{
    TEST_ADD_CASE("ItLosCppsupport004", TestCase, TEST_LOS, TEST_FN_KERNELEXT_CPPSUPPORT,
                  TEST_LEVEL0, TEST_FUNCTION);
}
