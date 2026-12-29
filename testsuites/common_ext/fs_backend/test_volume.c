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
 * 测试卷挂载 / 卸载接口（声明见 unittest/posix/src/kernel_test.h）。
 * 文件系统用例在访问文件前调用 TestFsVolumeEnsure / TestYaffsVolumeEnsure，
 * 结束后调用对应的 Release。默认实现恒返回成功，语义为"卷已由启动流程挂载好"；
 * 平台可提供同名强符号覆盖（如 WS63 的 ram_lfs_backend.c）。
 *
 * 编译隔离：通用文件系统接口在启用 LOSCFG_FS_VFS 时编译，其中 QEMU 且启用
 * littlefs 时给出真实的回挂实现；yaffs 接口在启用 LOSCFG_FS_YAFFS 时编译。
 * 未启用任何文件系统的平台（如 hi3516）本文件编译为空，这些平台上也没有调用方。
 */
#if defined(LOSCFG_FS_VFS)

/*
 * 板级按需挂卷钩子的弱默认实现（声明见 kernel_test.h）：恒成功（返回 0），
 * 语义为"卷已由启动流程挂载"（qemu 产品的 LfsLowLevelInit 路径）。
 * hi3322_testsuits 的板级后端、WS63 的 ram_lfs_backend.c 提供
 * 强符号覆盖（按套件挂/卸）。放在 test_init 公共层：启用了文件系统的测试目录组合下
 * 均可用（shell 的 vfs 用例族与 posix fs 族都依赖该钩子，不再绑定
 * unittest/posix 目录开关）。
 * qemu 例外: 板级无强符号且循环下真实卸载, 弱默认"说谎"致 r2+ 大族全灭,
 * 故 qemu+littlefs 分支直接给出回挂实现(见下 #if)。
 */
#if defined(LOSCFG_PLATFORM_QEMU_ARM_VIRT_CM4) && defined(LOSCFG_SUPPORT_LITTLEFS)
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
#endif

__attribute__((weak)) int TestFsVolumeRelease(void)
{
    return 0;
}
#endif /* LOSCFG_FS_VFS */

#if defined(LOSCFG_FS_YAFFS)

__attribute__((weak)) int TestYaffsVolumeEnsure(void)
{
    return 0;
}

__attribute__((weak)) int TestYaffsVolumeRelease(void)
{
    return 0;
}

#endif /* LOSCFG_FS_YAFFS */
