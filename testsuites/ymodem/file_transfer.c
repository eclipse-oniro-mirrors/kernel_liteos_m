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

/* YMODEM 回调：把数据流写入 VFS 文件（littlefs）。
 * 命令在任务上下文执行，因此 POSIX open/write/close 可用。 */

#include "file_transfer.h"
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include "los_fs.h"
#include "ymodem.h"

typedef struct {
    INT32 fd;
    UINT32 totalFileLen;
    UINT32 curFileLen;
    const CHAR *destPath;
    CHAR fileName[YMODEM_FILE_NAME_MAX_LEN + 1];
} FILE_DownloadInfo;

static YMODEM_Status RecvStartCmdCallback(const CHAR *fileName, UINT32 fileSize, VOID *userArg)
{
    FILE_DownloadInfo *info = (FILE_DownloadInfo *)userArg;
    UINT32 i;

    if ((fileName == NULL) || (fileSize == 0) || (userArg == NULL)) {
        return YMODEM_STATUS_INVALID_PARAM;
    }
    if (info->fd >= 0) {
        (VOID)close(info->fd);
    }
    info->fd = open(info->destPath, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (info->fd < 0) {
        printf("ymodem: open(%s) failed, errno=%d\n", info->destPath, errno);
        return YMODEM_STATUS_ERROR;
    }
    for (i = 0; (i < YMODEM_FILE_NAME_MAX_LEN) && (fileName[i] != 0); i++) {
        info->fileName[i] = fileName[i];
    }
    info->fileName[i] = 0;
    info->curFileLen = 0;
    info->totalFileLen = fileSize;
    return YMODEM_STATUS_OK;
}

static YMODEM_Status RecvFileDataCallback(UINT8 seq, const UINT8 *buf, UINT32 bufSize, VOID *userArg)
{
    FILE_DownloadInfo *info = (FILE_DownloadInfo *)userArg;
    UINT32 done = 0;

    (VOID)seq;
    if ((buf == NULL) || (bufSize == 0) || (userArg == NULL)) {
        return YMODEM_STATUS_INVALID_PARAM;
    }
    if (info->fd < 0) {
        return YMODEM_STATUS_ERROR;
    }
    while (done < bufSize) {
        INT32 n = (INT32)write(info->fd, buf + done, bufSize - done);
        if (n <= 0) {
            printf("ymodem: write failed at %u, errno=%d\n", info->curFileLen + done, errno);
            return YMODEM_STATUS_ERROR;
        }
        done += (UINT32)n;
    }
    info->curFileLen += bufSize;
    return YMODEM_STATUS_OK;
}

static YMODEM_Status RecvEndCmdCallback(VOID *userArg)
{
    FILE_DownloadInfo *info = (FILE_DownloadInfo *)userArg;

    if (userArg == NULL) {
        return YMODEM_STATUS_INVALID_PARAM;
    }
    if (info->fd >= 0) {
        (VOID)close(info->fd);
        info->fd = -1;
    }
    if ((info->totalFileLen == 0) || (info->curFileLen != info->totalFileLen)) {
        return YMODEM_STATUS_INVALID_DATA;
    }
    return YMODEM_STATUS_OK;
}

INT32 YmodemDownloadFile(const CHAR *destPath)
{
    FILE_DownloadInfo info;
    YMODEM_ReceiveCallback cb;
    YMODEM_Status status;

    if (destPath == NULL) {
        printf("ymodem: file name is empty\n");
        return -1;
    }
    (VOID)memset(&info, 0, sizeof(info));
    info.fd = -1;
    info.destPath = destPath;

    cb.recvStartCmd = RecvStartCmdCallback;
    cb.recvFileData = RecvFileDataCallback;
    cb.recvEndCmd = RecvEndCmdCallback;
    cb.userArg = &info;

    status = YMODEM_ReceiveFile(&cb);
    if (info.fd >= 0) {
        (VOID)close(info.fd);
        info.fd = -1;
    }
    if (status == YMODEM_STATUS_OK) {
        printf("ymodem: %s saved, %u bytes (sender name: %s)\n",
               destPath, info.curFileLen, info.fileName);
        return 0;
    }
    printf("ymodem: receive failed, err=%d\n", (INT32)status);
    if (info.curFileLen != info.totalFileLen) {
        (VOID)unlink(destPath);   /* 不留下残缺文件 */
    }
    return -1;
}
