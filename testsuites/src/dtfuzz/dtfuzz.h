/*
 * Copyright (c) 2026 Huawei Device Co., Ltd. All rights reserved.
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
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used to
 *    endorse or promote products derived from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED
 * WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
 * PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR
 * ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR
 * TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#ifndef _DTFUZZ_H
#define _DTFUZZ_H

#include <stdint.h>
#include <stddef.h>

/* 打印路由（板无关铁律）：测试框架惯例同款（osTest.h `#ifndef dprintf ->
 * #define dprintf PRINTK`）。引擎源文件不含 osTest.h，若不路由，newlib 板
 * （qemu）会把 dprintf 链接到 newlib 的 int dprintf(int fd, ...) →
 * _write_r → _write（ecall 半主机桩）→ "ecall form M-mode" 异常挂死；
 * musl 板（WS63/hi3322）恰好无此坑故未暴露。宏展开发生在使用点，
 * PRINTK（los_debug.h）届时已定义。 */
#ifndef dprintf
#define dprintf PRINTK
#endif

#ifdef __cplusplus
extern "C" {
#endif

/*
 * dtfuzz.h -- coverage-guided fuzzing engine for LiteOS-M (DTFuzz-on-MCU).
 *
 * 与 test_developertest/libs/fuzzlib (DTFuzz/libFuzzer) 的关系：
 *   libFuzzer 依赖 LLVM 插桩运行时 + Linux 主机环境，无法原生跑在 WS63
 *   (GCC riscv32, 无 OS 文件/信号面)。本引擎把 DTFuzz 的核心机制落到板上：
 *     - 插桩:   GCC -fsanitize-coverage=trace-pc（每个基本块回调
 *               __sanitizer_cov_trace_pc，见 dtfuzz_cov.c）
 *     - 反馈:   AFL 式边覆盖 bitmap，发现新边即把输入收入 RAM 语料库
 *     - 变异:   havoc 字节级变异（位翻转/有趣值/算术/增删块/语料拼接）
 *     - 用例:   README 标准入口 LLVMFuzzerTestOneInput(data, size)，
 *               一目标一接口，data/size 为标准化参数不可修改
 *   用例源码与主机 libFuzzer 形态保持同构，后续可平移到 DTFuzz 主机框架。
 *
 * 崩溃处置：引擎注册 LOS_RegExcHook，异常时打印目标名 + 触发输入 hex
 * （可复现序列）；挂死由系统看门狗复位兜底（tick 被停喂即复位）。
 */

#define DTFUZZ_MAX_LEN          256   /* max input length (bytes) */
#define DTFUZZ_MAP_BITS         13    /* coverage map: 8192 edges */
#define DTFUZZ_MAP_SIZE         (1u << DTFUZZ_MAP_BITS)
#define DTFUZZ_CORPUS_SLOTS     64    /* RAM corpus capacity */
#define DTFUZZ_EXECS_PER_TARGET 10000000 /* default exec budget per target (正式轮: 一千万次) */
/* 正式轮时间预算: 每目标物理 1 小时（声明值）。tick 准确板（hi3322/qemu）声明=物理；
 * WS63 板级 tick 物理周期是声明值 2 倍（上游 targets/ws63_m 声明 OS_SYS_CLOCK=80M +
 * TICK=100/s 即 10ms/tick，实测物理 20ms/tick；根因在板级代码，红线禁改），由引擎在
 * dtfuzz_engine.c 按 LOSCFG_PLATFORM_WS63_M 将 tick 预算折半补偿（声明 3600s → 物理 3600s）。
 * 实证: 2026-12-14 dtfuzz_ws63 正式轮 task_join/backtrace/sem_pend 三个时间预算型目标
 * 各精确跑 1:59:59.6（=声明 3600s 的 2 倍物理时长）；hi3322/qemu 同引擎精确 3600s 截断。 */
#define DTFUZZ_SECS_PER_TARGET  3600 /* declared secs, physical on ws63 compensated in engine */
#define DTFUZZ_HEARTBEAT_EVERY  4096 /* UART stats period (printing is costly) */
#define DTFUZZ_YIELD_EVERY      256   /* LOS_TaskDelay(1) period: let idle task
                                       * reclaim terminated-thread stacks etc. */

/* README 标准 fuzzer 入口形态（每目标一个入口函数，主机 libFuzzer 形态下
 * 即该 fuzzer 的 LLVMFuzzerTestOneInput；板上多目标共存故用唯一名） */
typedef int (*DtfuzzEntry)(const uint8_t *data, size_t size);

typedef struct {
    const char    *name;    /* target display name */
    DtfuzzEntry    entry;   /* fuzz entry of this target */
    const uint8_t *seed;    /* initial corpus seed (valid minimal input) */
    size_t         seedLen;
    uint32_t       maxExecs; /* 0 = DTFUZZ_EXECS_PER_TARGET (正式轮 64 目标统一走默认) */
    uint32_t       maxSecs;  /* 0 = DTFUZZ_SECS_PER_TARGET */
} DtfuzzTarget;

/* 从输入字节流 off 处读小端 u32（越界补 0）：字节驱动参数的标准取法 */
static inline uint32_t DtfuzzRdU32(const uint8_t *data, size_t size, size_t off)
{
    uint32_t v = 0;
    for (size_t i = 0; i < 4; i++) { /* 4: uint32_t 的字节数 */
        if ((off + i) < size) {
            v |= (uint32_t)data[off + i] << (8 * i); /* 8: 每字节的位数, 小端低位在前 */
        }
    }
    return v;
}

/* iCunit 注册宏：一目标一用例（与旧模拟 fuzz 套件 1:1 对应）。
 * 引擎返回非零（契约违约）→ 用例 [Failed]。须在包含 osTest.h 之后使用。 */
#define DTFUZZ_CASE(fn, caseName, target, layer, mod) \
    static UINT32 fn##Body(VOID) { return (UINT32)DtfuzzRunTarget(&(target)); } \
    VOID fn(VOID) { TEST_ADD_CASE(caseName, fn##Body, layer, mod, TEST_LEVEL0, TEST_FUNCTION); }

/* ---- coverage runtime (dtfuzz_cov.c, NOT instrumented itself) ---- */
void     DtfuzzCovBeginExec(void);  /* advance generation before each exec */
uint32_t DtfuzzCovCollect(void);    /* merge run map, return NEW edge count */
uint32_t DtfuzzCovTotalEdges(void); /* cumulative unique edges */

/* ---- havoc mutator (dtfuzz_mut.c) ---- */
void   DtfuzzMutSeed(uint32_t seed);
/* mutate buf[0..len) in place, splice source may be NULL; returns new len */
size_t DtfuzzHavoc(uint8_t *buf, size_t len, const uint8_t *splice, size_t spliceLen);

/* ---- engine (dtfuzz_engine.c) ---- */
/* 返回 0=正常；非 0=契约违约（入口返回非零），触发输入已打印可复现 */
int  DtfuzzRunTarget(const DtfuzzTarget *t);
void DtfuzzStatsPrint(void);        /* cumulative summary before Test End */

#ifdef __cplusplus
}
#endif

#endif /* _DTFUZZ_H */
