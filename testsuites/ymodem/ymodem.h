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

#ifndef _YMODEM_H
#define _YMODEM_H

#include "los_compiler.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif

#define CRC_16_MOST_SIGNIFICANT_BIT   0x8000U
#define CRC_16_YMODEM_POLY            0x1021U
#define CRC_16_YMODEM_INIT_VALUE      0x0000U
#define YMODEM_PACKET_OVERHEAD        5       /* type/seq/seqOc/crc 两字节 */
#define YMODEM_DATA_SIZE_128B         128
#define YMODEM_DATA_SIZE_1024B        1024
#define YMODEM_FILE_NAME_MAX_LEN      64
#define YMODEM_FILE_SIZE_MAX_LEN      9
#define YMODEM_READ_TIMEOUT           2000    /* 毫秒 */
#define YMODEM_MAX_ERRORS             5

/* 小端 MCU：CRC 两字节需要交换 */
#define YMODEM_NTOHS(x) ((((x) & 0x00FFU) << 8) | (((x) & 0xFF00U) >> 8))

typedef enum {
    YMODEM_STATUS_OK = 0,
    YMODEM_STATUS_ERROR,
    YMODEM_STATUS_OUT_OF_MEMORY,
    YMODEM_STATUS_INVALID_PARAM,
    YMODEM_STATUS_TIMEOUT,
    YMODEM_STATUS_ABORT_BY_SENDER,
    YMODEM_STATUS_ABORT_BY_USER,
    YMODEM_STATUS_UNKNOWN_CMD,
    YMODEM_STATUS_INVALID_DATA,
    YMODEM_STATUS_SEQ_MISMATCH,
    YMODEM_STATUS_SEQ_INVALID,
    YMODEM_STATUS_CRC_INVALID,
    YMODEM_STATUS_CALLBACK_ERR,
    YMODEM_STATUS_FILE_NAME_INVALID,
    YMODEM_STATUS_MAX
} YMODEM_Status;

typedef struct {
    YMODEM_Status (*recvStartCmd)(const CHAR *fileName, UINT32 fileSize, VOID *userArg);
    YMODEM_Status (*recvFileData)(UINT8 seq, const UINT8 *buf, UINT32 bufSize, VOID *userArg);
    YMODEM_Status (*recvEndCmd)(VOID *userArg);
    VOID *userArg;
} YMODEM_ReceiveCallback;

typedef enum {
    YMODEM_SOH    = 0x01U, /* 128 字节数据包 */
    YMODEM_STX    = 0x02U, /* 1024 字节数据包 */
    YMODEM_EOT    = 0x04U, /* 传输结束 */
    YMODEM_ACK    = 0x06U,
    YMODEM_NAK    = 0x15U,
    YMODEM_CAN    = 0x18U, /* 连续两个 CAN 中止传输 */
    YMODEM_C      = 0x43U, /* 请求首包，16 位 CRC 模式 */
    YMODEM_ABORT1 = 0x41U, /* 'A' */
    YMODEM_ABORT2 = 0x61U  /* 'a' */
} YMODEM_Type;

#pragma pack(1)
typedef struct {
    UINT8 type;
    UINT8 seq;
    UINT8 seqOc;
    union {
        struct {
            UINT8 data[YMODEM_DATA_SIZE_128B];
            UINT16 crc;
        } soh;
        struct {
            UINT8 data[YMODEM_DATA_SIZE_1024B];
            UINT16 crc;
        } stx;
    };
} YMODEM_Packet;
#pragma pack()

typedef enum {
    YMODEM_SESSION_STATE_IDLE,
    YMODEM_SESSION_STATE_BUSY,
    YMODEM_SESSION_STATE_DONE,
    YMODEM_SESSION_STATE_MAX
} YMODEM_SessionState;

typedef struct {
    UINT8 seq;
    UINT8 errCnt;
    BOOL isFileEnd;
    YMODEM_SessionState state;
    CHAR fileName[YMODEM_FILE_NAME_MAX_LEN + 1];
    UINT32 totalFileSize;
    UINT32 curFileSize;
} YMODEM_Session;

/* 接收一个文件（批量传输时下一个文件头会重启会话）。
 * 数据去向由调用方回调决定。 */
YMODEM_Status YMODEM_ReceiveFile(const YMODEM_ReceiveCallback *cb);

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif

#endif /* _YMODEM_H */
