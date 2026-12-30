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

/*
 * host_slave.h - host side of the slave-core test scheduling.
 * mica client lifecycle (create/start/stop/delete), rpmsg-mcs-test protocol command frames, and
 * one round of scheduling (wait for the acceptance ACK, then for DONE).
 */
#ifndef HOST_SLAVE_H
#define HOST_SLAVE_H

#include <stdint.h>
#include <semaphore.h>
#include <openamp/rpmsg.h>
#include <mica/mica.h>
#include "mcs_test_proto.h"

struct slave_ctx {
    struct mica_client *cli;
    struct rpmsg_endpoint ept;
    volatile int ept_ok;
    volatile int started;
    sem_t ept_ready;
    sem_t ack_ready;
    sem_t done_ready;
    struct mcs_test_msg ack;   /* latest ACK */
    struct mcs_test_msg done;  /* latest DONE */
    uint32_t last_seq;
};

/* Lifetime (the test thread's five steps: create, start, callback, stop, delete) */
struct slave_ctx *slave_create_start(const char *fw_path, int wait_sec);
void slave_stop_delete(struct slave_ctx *s);   /* both the normal and the killed path go through here */

/* Command: send a frame and wait for the acceptance ACK; 0 when accepted, <0 for an error code or timeout */
int slave_cmd_wait_ack(struct slave_ctx *s, struct mcs_test_msg *msg, int timeout_ms);

/* Wait for DONE (the summary of a finished RUN_*); timeout_ms < 0 waits forever */
int slave_wait_done(struct slave_ctx *s, struct mcs_test_msg *out, int timeout_ms);

/* Send the STOP frame (the slave core stops between cases); asynchronous, does not wait for DONE */
int slave_send_stop(struct slave_ctx *s);

#endif /* HOST_SLAVE_H */
