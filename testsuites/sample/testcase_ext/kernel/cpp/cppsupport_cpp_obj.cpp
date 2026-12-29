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
 * Description: cppsupport C++ test fixture
 */

#include "It_los_cppsupport_abi.h"

extern "C" {
unsigned int CppTestCtorCount(void);
unsigned int CppTestMagic(void);
unsigned int CppTestCxaAtexitCall(void);
}

namespace {
const unsigned int CPP_TEST_MAGIC = 0xC0DEC0DEU;
unsigned int g_cppTestCtorCount = 0;
unsigned int g_cppTestMagic = 0;

void CppTestNeverRuns(void *)
{
    /* Destructor body — registered via __cxa_atexit, never executed. */
    g_cppTestMagic = 0xDEADBEEFU;
}
} // namespace

class CppTestGlobalObject {
public:
    CppTestGlobalObject() : guard_(CPP_TEST_MAGIC)
    {
        ++g_cppTestCtorCount;
        g_cppTestMagic = CPP_TEST_MAGIC;
    }

    ~CppTestGlobalObject()
    {
        /* Intentionally empty: it must never run. CppTestNeverRuns above is
         * the observable stand-in for "would the dtor machinery fire". */
    }

private:
    unsigned int guard_;
};

static CppTestGlobalObject g_cppTestObj;

unsigned int CppTestCtorCount(void)
{
    return g_cppTestCtorCount;
}

unsigned int CppTestMagic(void)
{
    return g_cppTestMagic;
}

unsigned int CppTestCxaAtexitCall(void)
{
    /* Same call shape the compiler emits from a destructor-bearing ctor. */
    __cxa_atexit(CppTestNeverRuns, 0, &__dso_handle);
    return 0;
}
