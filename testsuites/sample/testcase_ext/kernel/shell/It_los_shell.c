/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2026 Huawei Device Co., Ltd. All rights reserved.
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

#include "It_los_shell.h"

extern int TestFsVolumeEnsure(void);
extern int TestFsVolumeRelease(void);
#if defined(LOSCFG_FS_LITTLEFS)
#include "shcmd.h"
#include <fcntl.h>
#include <unistd.h>
#endif

VOID ItSuiteLosShell(VOID)
{
#if defined(LOSCFG_FS_LITTLEFS)
    (VOID)TestFsVolumeEnsure();
#if defined(LOSCFG_FS_LITTLEFS)
    {
        INT32 pwFd = open("/littlefs/.prewarm_src", O_CREAT | O_RDWR, 0666);
        if (pwFd >= 0) {
            const CHAR *pwArgv[2] = {"/littlefs/.prewarm_src", "/littlefs/.prewarm_dst"};
            (VOID)close(pwFd);
            (VOID)OsShellCmdCp(2, pwArgv);
            (VOID)unlink("/littlefs/.prewarm_src");
            (VOID)unlink("/littlefs/.prewarm_dst");
        }
    }
#endif
#endif
#ifdef LOSCFG_SHELL_DMESG
    ItLosShell001();
    ItLosShell008();
#endif
#ifdef LOSCFG_SHELL_LK
    ItLosShell002();
    ItLosShell004();
    ItLosShell005();
    ItLosShell006();
    ItLosShell007();
    ItLosShell009();
#endif
#if defined(LOSCFG_SHELL_LK) && defined(LOSCFG_SHELL_DMESG)
    ItLosShell003();
#endif
#ifdef LOSCFG_SHELL
    ItLosShell010();
    ItLosShell016();
#endif
#if defined(LOSCFG_SHELL) && defined(LOSCFG_FS_VFS)
    ItLosShell011();
#endif
#if defined(LOSCFG_SHELL) && defined(LOSCFG_FS_LITTLEFS)
    ItLosShell012();
    (VOID)TestFsVolumeRelease();
    (VOID)TestFsVolumeEnsure();
    ItLosShell013();
    (VOID)TestFsVolumeRelease();
    (VOID)TestFsVolumeEnsure();
    ItLosShell014();
    (VOID)TestFsVolumeRelease();
    (VOID)TestFsVolumeEnsure();
    ItLosShell015();
#endif
#if defined(LOSCFG_SHELL) && defined(LOSCFG_SHELL_LK)
    ItLosShell017();
    ItLosShell018();
#endif
#if defined(LOSCFG_SHELL) && defined(LOSCFG_SHELL_DMESG)
    ItLosShell019();
#endif
#ifdef LOSCFG_SHELL
    ItLosShell020();
    ItLosShell021();
    ItLosShell022();
    ItLosShell023();
    ItLosShell024();
    ItLosShell025();
    ItLosShell026();
#ifdef LOSCFG_USE_SHELL
    ItLosShell027();
#endif
    ItLosShell028();
    ItLosShell029();
    ItLosShell030();
#ifdef LOSCFG_CMD_UNLOAD
    ItLosShell031();
#endif
#ifdef LOSCFG_ENABLE_MAGICKEY
    ItLosShell032();
#endif
    ItLosShell033();
#if (LOSCFG_USE_SHELL == 1)
    ItLosShell034();
    ItLosShell035();
#if (LOSCFG_FS_VFS == 1) && defined(LOSCFG_FS_LITTLEFS)
    ItLosShell036();
#endif
    ItLosShell037();
    ItLosShell038();
#endif
    ItLosShell039();
#if (LOSCFG_USE_SHELL == 1)
    ItLosShell040();
#endif
#ifdef LOSCFG_SHELL_DMESG
    ItLosShell041();
    ItLosShell048();
#endif
    ItLosShell042();
#ifdef LOSCFG_FS_LITTLEFS
    ItLosShell043();
#endif
    ItLosShell044();
#ifdef LOSCFG_SHELL_LK
    ItLosShell045();
#endif
    ItLosShell046();
#ifdef LOSCFG_FS_LITTLEFS
    ItLosShell047();
#endif
#endif
#if defined(LOSCFG_FS_LITTLEFS)
    (VOID)TestFsVolumeRelease();
#endif

}
