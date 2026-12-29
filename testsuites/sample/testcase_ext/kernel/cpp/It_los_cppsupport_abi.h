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
 * Description: cppsupport ABI symbols shared by C++ test cases
 */

#ifndef IT_LOS_CPPSUPPORT_ABI_H
#define IT_LOS_CPPSUPPORT_ABI_H

/*
 * C++ 运行时 ABI 符号集中声明（测试专用，用例统一经本头引用，勿在用例内散落 extern 声明）：
 *   __fini_array_start / __fini_array_end —— 链接脚本定义的 .fini_array 段边界符号，
 *       用例（It_los_cppsupport_005.cpp）白盒遍历全局析构注册表；
 *   __cxa_atexit / __dso_handle —— __cxa_atexit 析构注册 ABI（注册函数 + DSO 标识），
 *       内核 cppsupport（kernel/extended/cppsupport）提供其 C 实现，无对外头文件。
 */
#ifdef __cplusplus
extern "C" {
#endif

typedef void (*CppTestExitFunc)(void *);
void __cxa_atexit(CppTestExitFunc func, void *arg1, void *arg2);

extern char __fini_array_start;
extern char __fini_array_end;
extern void *__dso_handle;

#ifdef __cplusplus
}
#endif

#endif /* IT_LOS_CPPSUPPORT_ABI_H */
