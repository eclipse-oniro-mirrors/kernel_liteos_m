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
 */

#ifndef MCS_TEST_PROTO_H
#define MCS_TEST_PROTO_H

#include <stdint.h>


typedef void (*mcs_case_fn_t)(void);

typedef struct {
    const char *name;
    const mcs_case_fn_t *cases;
    int count;
} mcs_module_t;

extern const mcs_module_t *const g_mcs_modules[];
extern const int g_mcs_module_count;
const mcs_module_t *mcs_find_module(const char *name);

#ifdef __cplusplus
extern "C" {
#endif

#define MCS_TEST_EPT_NAME "rpmsg-mcs-test"
#define MCS_TEST_MAGIC    0x4D43 /* "MC" */

enum {
    MCS_TEST_CMD_PING = 1,
    MCS_TEST_CMD_RUN_CASE,
    MCS_TEST_CMD_RUN_MODULE,
    MCS_TEST_CMD_RUN_ALL,
    MCS_TEST_CMD_STOP,
    MCS_TEST_CMD_STAT,
    MCS_TEST_RSP = 0x80,
};

enum {
    MCS_TEST_ST_IDLE = 0,
    MCS_TEST_ST_RUNNING,
    MCS_TEST_ST_STOPPING,
};

#pragma pack(push, 1)
struct mcs_test_msg {
    uint16_t magic;          /* MCS_TEST_MAGIC */
    uint8_t cmd;
    uint8_t ver;
    uint32_t seq;
    int32_t status;
    uint32_t index;
    uint32_t total;
    uint32_t failed;
    char module[12];
};
#pragma pack(pop)

#define MCS_TEST_MSG_SIZE sizeof(struct mcs_test_msg)

#define MCS_TEST_RSP_ACK(cmd)  (((cmd) & 0x7f) | MCS_TEST_RSP)

int mcs_test_init_service(void);
int mcs_test_service_is_ready(void);

#ifdef __cplusplus
}
#endif

#endif /* MCS_TEST_PROTO_H */
