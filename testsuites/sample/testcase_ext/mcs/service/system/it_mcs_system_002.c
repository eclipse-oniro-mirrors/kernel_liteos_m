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
#include "it_mcs.h"

/* 用例简要描述: ItMcsSystem002 np_system 命令落盘与 pfs_read 回读组合验证 */
static UINT32 Testcase(VOID)
{
    uint8_t buf[64];
    int fd = -1;
    int ret;

    (void)memset(buf, 0, sizeof(buf));
    /* 主核 system() 执行重定向落盘，从核经 pfs 路径回读校验 */
    ret = np_system("echo proxysvc_ok > /mnt/np_sys_t1.txt");
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    fd = pfs_open("/mnt/np_sys_t1.txt", 0, 0); /* O_RDONLY */
    ICUNIT_GOTO_EQUAL(fd >= 0, 1, fd, EXIT);
    ret = pfs_read(fd, buf, sizeof(buf) - 1); /* 留 1B 保 NUL 终止供 strstr 检索 */
    ICUNIT_GOTO_EQUAL(ret > 0, 1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(strstr((const char *)buf, "proxysvc_ok") != NULL, 1, ret, EXIT);
    ret = pfs_close(fd);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    fd = -1;
    ret = pfs_unlink("/mnt/np_sys_t1.txt");
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    /* cmd=NULL：从核侧 -EINVAL */
    ret = np_system(NULL);
    ICUNIT_GOTO_EQUAL((ret < 0), 1, ret, EXIT);
    return LOS_OK;
EXIT:
    if (fd >= 0) {
        (void)pfs_close(fd);
    }
    (void)pfs_unlink("/mnt/np_sys_t1.txt");
    return LOS_NOK;
}

VOID ItMcsSystem002(VOID)
{
    TEST_ADD_CASE("ItMcsSystem002", Testcase, TEST_LOS, TEST_FN_RK3568SMCS_MICA, TEST_LEVEL0, TEST_FUNCTION);
}
