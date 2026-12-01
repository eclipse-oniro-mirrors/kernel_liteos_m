/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted under the conditions listed in the accompanying LICENSE file.
 *
 * Implementation of busy-wait calibration (OsTestCalibrateBusyDelay)
 * and the g_itersPerTick global used by TEST_BUSY_DELAY.
 */

#include "test_common.h"
#include "los_debug.h"
#include "los_swtmr.h"

volatile UINT32 g_itersPerTick = 0;

/* ===========================================================================
 * Busy-wait calibration
 *
 * Two implementations selected at compile time:
 *   - LOSCFG_BASE_CORE_SWTMR == 1  → software-timer approach (preferred)
 *   - else                          → LOS_SysCycleGet fallback
 *
 * The swtmr approach measures actual CPU instruction throughput by counting
 * loop iterations between two swtmr triggers (exactly 10 ticks apart).
 * This works on QEMU where CPU speed != SysTick virtual clock frequency.
 *
 * The fallback uses LOS_SysCycleGet() across LOS_TaskDelay(10) and assumes
 * CPU frequency == g_sysClock (true on real hardware, not on QEMU).
 * ======================================================================== */
#if (LOSCFG_BASE_CORE_SWTMR == 1)

/* --- swtmr-based calibration --- */
/*
 * State machine: swtmr (period=10 ticks) drives the calibration.
 *   IDLE     → 1st trigger → COUNTING  (task starts counting loop iterations)
 *   COUNTING → 2nd trigger → DONE      (task stops, computes iters_per_tick)
 *   DONE     → subsequent triggers ignored
 */
#define CALIB_IDLE      0
#define CALIB_COUNTING   1
#define CALIB_DONE       2

static volatile UINT32 g_calibState = CALIB_IDLE;
static volatile UINT32 g_calibCount = 0;

static VOID OsTestCalibSwtmrHandler(UINTPTR arg)
{
    (void)arg;
    if (g_calibState == CALIB_IDLE) {
        g_calibState = CALIB_COUNTING;          /* 1st trigger: start */
    } else if (g_calibState == CALIB_COUNTING) {
        g_calibState = CALIB_DONE;              /* 2nd trigger: stop */
    }
    /* DONE: further triggers are no-ops */
}

VOID OsTestCalibrateBusyDelay(VOID)
{
    UINT32 swTmrID;
    UINT32 ret;

    g_calibState = CALIB_IDLE;
    g_calibCount = 0;
    g_itersPerTick = 0;

    ret = LOS_SWTMR_CREATE(10, LOS_SWTMR_MODE_PERIOD | LOS_SWTMR_ALIGN_FLAG,
                          (SWTMR_PROC_FUNC)OsTestCalibSwtmrHandler,
                          &swTmrID, 0);
    if (ret != LOS_OK) {
        PRINTK("[calibrate] swtmr create failed, fallback to g_sysClock\n");
        return;
    }

    ret = LOS_SwtmrStart(swTmrID);
    if (ret != LOS_OK) {
        LOS_SwtmrDelete(swTmrID);
        PRINTK("[calibrate] swtmr start failed, fallback to g_sysClock\n");
        return;
    }

    /* Phase 1: spin-wait for 1st trigger (IDLE → COUNTING) */
    while (g_calibState == CALIB_IDLE) {
    }

    /* Phase 2: count iterations until 2nd trigger (COUNTING → DONE) */
    while (g_calibState == CALIB_COUNTING) {
        g_calibCount++;
    }

    /* Exactly 10 ticks elapsed between 1st and 2nd trigger */
    g_itersPerTick = g_calibCount / 10;

    LOS_SwtmrStop(swTmrID);
    LOS_SwtmrDelete(swTmrID);

    PRINTK("[calibrate] count=%u iters_per_tick=%u\n",
            g_calibCount, g_itersPerTick);
}

#else /* LOSCFG_BASE_CORE_SWTMR == 0 */

/* --- fallback: LOS_SysCycleGet across LOS_TaskDelay(10) --- */
VOID OsTestCalibrateBusyDelay(VOID)
{
    UINT64 before, after;
    UINT32 cyclesPerTick;

    before = LOS_SysCycleGet();
    LOS_TaskDelay(10); /* 10, delay 10 ticks for measurement */
    after = LOS_SysCycleGet();

    cyclesPerTick = (UINT32)((after - before) / 10); /* 10, ticks delayed */
    g_itersPerTick = cyclesPerTick / TEST_BUSY_DELAY_CYCLES_PER_ITER;

    PRINTK("[calibrate] cycles_per_tick=%u iters_per_tick=%u\n",
            cyclesPerTick, g_itersPerTick);
}

#endif /* LOSCFG_BASE_CORE_SWTMR */

/*
 * 板级按需挂卷钩子的弱默认实现（声明见 kernel_test.h）：恒成功（返回 0），
 * 语义为"卷已由启动流程挂载"（qemu 产品的 LfsLowLevelInit 路径）。
 * hi3322_testsuits 的 ram_lfs_backend.c / nand_yaffs_test_backend.c 提供
 * 强符号覆盖（按套件挂/卸）。放在 test_init 公共层：所有测试目录组合下
 * 均可用（shell 的 vfs 用例族与 posix fs 族都依赖该钩子，不再绑定
 * unittest/posix 目录开关）。
 * qemu 例外: 板级无强符号且循环下真实卸载, 弱默认"说谎"致 r2+ 大族全灭,
 * 故 qemu+littlefs 分支直接给出回挂实现(见下 #if)。
 */
#if defined(LOSCFG_PLATFORM_QEMU_ARM_VIRT_CM4) && (LOSCFG_SUPPORT_LITTLEFS == 1)
/* qemu 专用回挂后端(#190 板级缺陷的测试侧补全, 仅 testsuites, 不改商用板级代码):
 * 循环耐久下 LfsRamUmountRoot 用例直接 umount("/littlefs")(不经板级后端),
 * 轮末依赖 TestFsVolumeEnsure 回挂。stat 探测真实挂载态, 已挂载直接返回;
 * 已卸载复用启动时 LfsLowLevelInit 注册的 "flash0" 分区与 virt_flash 盘体
 * (superblock 仍在, 不重格式化, DSO 等文件内容保留)直接重挂。
 * hi3322 板级自带强符号(其 g_ramLfsMounted 标志说谎缺陷无法测试侧覆盖,
 * 触发用例按 POSIX_BUG_35 隔离); WS63 无 littlefs, 走 ram_lfs_backend.c。
 * 头文件 "flash/ram_virt_flash.h" 经 qemu board public config 的 "driver"
 * include 目录解析。板级/弱默认的真实挂载态探测修复合入上游后应移除本分支。 */
#include <stdio.h>
#include <sys/stat.h>
#include "los_fs.h"
#include "flash/ram_virt_flash.h"

#define TEST_QEMU_LFS_MOUNT_POINT "/littlefs"

int TestFsVolumeEnsure(void)
{
    struct PartitionCfg cfg = {0};
    struct stat st;
    INT32 ret;

    /* 真实挂载态探测: stat 成功即已挂载(含启动首挂), 直接返回 */
    if (stat(TEST_QEMU_LFS_MOUNT_POINT, &st) == 0) {
        return 0;
    }

    /* 已卸载: 复用启动时注册的 flash0 分区与 virt_flash 盘体,
     * 几何与启动挂载完全一致; superblock 仍在, mount 不触发格式化 */
    cfg.partNo = FLASH_PARTITION_DATA0;
    cfg.blockSize = 4096; /* 4096, 同启动挂载几何 */
    cfg.blockCount = 2048;
    /* virt_flash_* 首参为 HalPartition(enum), PartitionCfg 回调首参为 int;
     * ARM ABI 下 enum 与 int 同宽同传参, 显式转型适配(testsuites -Werror
     * 不允许隐式函数指针类型转换) */
    cfg.readFunc = (int (*)(int, UINT32 *, void *, UINT32))virt_flash_read;
    cfg.writeFunc = (int (*)(int, UINT32 *, const void *, UINT32))virt_flash_write;
    cfg.eraseFunc = (int (*)(int, UINT32, UINT32))virt_flash_erase;
    cfg.readSize = 256;
    cfg.writeSize = 256;
    cfg.cacheSize = 256;
    cfg.lookaheadSize = 16;
    cfg.blockCycles = 1000;

    ret = mount(NULL, TEST_QEMU_LFS_MOUNT_POINT, "littlefs", 0, &cfg);
    if (ret != 0) {
        printf("test_fs_volume_qemu: remount %s failed ret=%d\n", TEST_QEMU_LFS_MOUNT_POINT, ret);
        return -1;
    }
    return 0;
}
#else
__attribute__((weak)) int TestFsVolumeEnsure(void)
{
    return 0;
}
#endif /* LOSCFG_PLATFORM_QEMU_ARM_VIRT_CM4 && LOSCFG_SUPPORT_LITTLEFS */

__attribute__((weak)) int TestFsVolumeRelease(void)
{
    return 0;
}

__attribute__((weak)) int TestYaffsVolumeEnsure(void)
{
    return 0;
}

__attribute__((weak)) int TestYaffsVolumeRelease(void)
{
    return 0;
}
