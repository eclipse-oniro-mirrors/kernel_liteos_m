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

/* YMODEM 接收器：字节流来自板级 uart.h 提供的 UartGetChar/UartPutChar。 */

#include "ymodem.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include "uart.h"

static YMODEM_Packet g_ymodemPacket;

static VOID YmodemSendNak(VOID)
{
    UartPutChar(YMODEM_NAK);
}

static VOID YmodemSendAck(VOID)
{
    UartPutChar(YMODEM_ACK);
}

static VOID YmodemSendAbortCmd(VOID)
{
    UartPutChar(YMODEM_CAN);
    UartPutChar(YMODEM_CAN);
}

static VOID YmodemSendRequestCmd(VOID)
{
    UartPutChar(YMODEM_C);
}

static UINT16 YmodemCalculateCrc16(const UINT8 *data, UINT32 dataSize)
{
    UINT16 crc = CRC_16_YMODEM_INIT_VALUE;
    UINT32 i;
    UINT8 j;

    for (i = 0; i < dataSize; i++) {
        crc ^= (UINT16)((UINT16)data[i] << CHAR_BIT);
        for (j = 0; j < CHAR_BIT; j++) {
            if ((crc & CRC_16_MOST_SIGNIFICANT_BIT) != 0) {
                crc = (UINT16)(crc << 1) ^ CRC_16_YMODEM_POLY;
            } else {
                crc <<= 1;
            }
        }
    }
    return crc;
}

static YMODEM_Status YmodemRecvPacket(YMODEM_Packet *packet)
{
    UINT32 dataSize;
    UINT32 i;
    UINT8 *buf = (UINT8 *)packet;

    if (!UartGetChar(&packet->type, YMODEM_READ_TIMEOUT)) {
        return YMODEM_STATUS_TIMEOUT;
    }
    switch (packet->type) {
        case YMODEM_SOH:
            dataSize = sizeof(packet->soh.data);
            break;
        case YMODEM_STX:
            dataSize = sizeof(packet->stx.data);
            break;
        case YMODEM_EOT:
            return YMODEM_STATUS_OK;
        case YMODEM_CAN:
            if (!UartGetChar(&packet->type, YMODEM_READ_TIMEOUT)) {
                return YMODEM_STATUS_TIMEOUT;
            }
            return (packet->type == YMODEM_CAN) ? YMODEM_STATUS_ABORT_BY_SENDER :
                                                  YMODEM_STATUS_UNKNOWN_CMD;
        case YMODEM_ABORT1:
        case YMODEM_ABORT2:
            return YMODEM_STATUS_ABORT_BY_USER;
        default:
            return YMODEM_STATUS_UNKNOWN_CMD;
    }
    for (i = sizeof(packet->type); i < dataSize + YMODEM_PACKET_OVERHEAD; i++) {
        if (!UartGetChar(&buf[i], YMODEM_READ_TIMEOUT)) {
            return YMODEM_STATUS_TIMEOUT;
        }
    }
    return YMODEM_STATUS_OK;
}

static YMODEM_Status YmodemParseControlFrame(const UINT8 *data, const YMODEM_ReceiveCallback *cb,
                                             YMODEM_Session *session)
{
    const UINT8 *filePtr = data;
    CHAR fileSizeStr[YMODEM_FILE_SIZE_MAX_LEN + 1] = {0};
    UINT32 i;

    /* 空文件头：批量传输结束 */
    if (data[0] == 0) {
        session->isFileEnd = TRUE;
        session->state = YMODEM_SESSION_STATE_DONE;
        YmodemSendAck();
        return YMODEM_STATUS_OK;
    }
    for (i = 0; (i < YMODEM_FILE_NAME_MAX_LEN) && (*filePtr != 0); i++, filePtr++) {
        session->fileName[i] = (CHAR)*filePtr;
    }
    session->fileName[i] = 0;
    filePtr++;
    for (i = 0; (i < YMODEM_FILE_SIZE_MAX_LEN) && (*filePtr != ' ') && (*filePtr != 0); i++, filePtr++) {
        fileSizeStr[i] = (CHAR)*filePtr;
    }
    if (sscanf(fileSizeStr, "%u", &session->totalFileSize) != 1) {
        return YMODEM_STATUS_INVALID_DATA;
    }
    if (cb->recvStartCmd((const CHAR *)session->fileName, session->totalFileSize, cb->userArg) !=
        YMODEM_STATUS_OK) {
        return YMODEM_STATUS_CALLBACK_ERR;
    }
    session->state = YMODEM_SESSION_STATE_BUSY;
    session->seq++;
    YmodemSendAck();
    YmodemSendRequestCmd();
    return YMODEM_STATUS_OK;
}

static YMODEM_Status YmodemParseDataFrame(const UINT8 *data, UINT32 dataSize,
                                          const YMODEM_ReceiveCallback *cb, YMODEM_Session *session)
{
    if (session->curFileSize >= session->totalFileSize) {
        return YMODEM_STATUS_INVALID_DATA;
    } else if (session->curFileSize + dataSize > session->totalFileSize) {
        dataSize = session->totalFileSize - session->curFileSize;
    }
    if (cb->recvFileData(session->seq, data, dataSize, cb->userArg) != YMODEM_STATUS_OK) {
        return YMODEM_STATUS_CALLBACK_ERR;
    }
    session->curFileSize += dataSize;
    session->errCnt = 0;
    session->seq++;
    YmodemSendAck();
    return YMODEM_STATUS_OK;
}

static YMODEM_Status YmodemParseRecvPacket(const YMODEM_Packet *packet,
                                           const YMODEM_ReceiveCallback *cb, YMODEM_Session *session)
{
    const UINT8 *buf = (const UINT8 *)packet;
    const UINT8 *data;
    UINT32 dataSize;
    UINT32 crcOff;
    UINT16 crc;

    /* EOT：回 ACK 并等下一个文件头 */
    if (packet->type == YMODEM_EOT) {
        if (cb->recvEndCmd(cb->userArg) != YMODEM_STATUS_OK) {
            return YMODEM_STATUS_CALLBACK_ERR;
        }
        session->isFileEnd = TRUE;
        session->state = YMODEM_SESSION_STATE_IDLE;
        YmodemSendAck();
        YmodemSendRequestCmd();
        return YMODEM_STATUS_OK;
    }
    data = (packet->type == YMODEM_SOH) ? packet->soh.data : packet->stx.data;
    dataSize = (packet->type == YMODEM_SOH) ? sizeof(packet->soh.data) : sizeof(packet->stx.data);
    /* CRC 字段在 pack(1) 结构的奇数偏移上 (SOH:131 / STX:1027)，必须按字节
     * 读出拼接：直接 16 位读会触发非对齐访问 UsageFault，fault handler
     * 长时间阻塞 RX 中断导致丢字节 */
    crcOff = (packet->type == YMODEM_SOH) ? 131U : 1027U;
    crc = (UINT16)(((UINT16)buf[crcOff] << 8) | (UINT16)buf[crcOff + 1U]);
    if (packet->seq != (UINT8)(packet->seqOc ^ 0xFF)) {
        return YMODEM_STATUS_SEQ_INVALID;
    }
    if (YmodemCalculateCrc16(data, dataSize) != crc) {
        return YMODEM_STATUS_CRC_INVALID;
    }
    if (packet->seq != session->seq) {
        return YMODEM_STATUS_SEQ_MISMATCH;
    }
    if ((session->seq == 0) && (session->state == YMODEM_SESSION_STATE_IDLE)) {
        return YmodemParseControlFrame(data, cb, session);
    }
    return YmodemParseDataFrame(data, dataSize, cb, session);
}

/*
 * 用户中止 -> CAN；发送方中止 -> ACK；序号不符 -> NAK；
 * 其它错误 -> 重发 'C'，累计到 YMODEM_MAX_ERRORS 后放弃。
 */
static VOID YmodemHandleErrorStatus(YMODEM_Status status, YMODEM_Session *session)
{
    switch (status) {
        case YMODEM_STATUS_OK:
            break;
        case YMODEM_STATUS_SEQ_MISMATCH:
            YmodemSendNak();
            break;
        case YMODEM_STATUS_ABORT_BY_SENDER:
            session->isFileEnd = TRUE;
            session->state = YMODEM_SESSION_STATE_DONE;
            YmodemSendAck();
            break;
        case YMODEM_STATUS_CALLBACK_ERR:
        case YMODEM_STATUS_ABORT_BY_USER:
            session->isFileEnd = TRUE;
            session->state = YMODEM_SESSION_STATE_DONE;
            YmodemSendAbortCmd();
            break;
        default:
            if (session->state == YMODEM_SESSION_STATE_BUSY) {
                session->errCnt++;
            }
            if (session->errCnt > YMODEM_MAX_ERRORS) {
                session->isFileEnd = TRUE;
                session->state = YMODEM_SESSION_STATE_DONE;
                YmodemSendAbortCmd();
            } else {
                YmodemSendRequestCmd();
            }
            break;
    }
}

YMODEM_Status YMODEM_ReceiveFile(const YMODEM_ReceiveCallback *cb)
{
    YMODEM_Packet *packet = &g_ymodemPacket;
    YMODEM_Session session;
    YMODEM_Status status = YMODEM_STATUS_OK;

    if ((cb == NULL) || (cb->recvStartCmd == NULL) || (cb->recvFileData == NULL) ||
        (cb->recvEndCmd == NULL)) {
        return YMODEM_STATUS_INVALID_PARAM;
    }
    (VOID)memset(packet, 0, sizeof(*packet));
    /* 先发 'C' 发起 16 位 CRC 握手，不等满一个超时 */
    YmodemSendRequestCmd();
    do {
        (VOID)memset(&session, 0, sizeof(session));
        do {
            status = YmodemRecvPacket(packet);
            if (status == YMODEM_STATUS_OK) {
                status = YmodemParseRecvPacket(packet, cb, &session);
            }
            YmodemHandleErrorStatus(status, &session);
        } while (session.isFileEnd == FALSE);
    } while (session.state != YMODEM_SESSION_STATE_DONE);
    return status;
}
