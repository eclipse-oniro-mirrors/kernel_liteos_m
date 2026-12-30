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
 * host_passive.h - passive host-side services for mcs (np socket proxy, pfs proxy, echo, E2E support).
 *
 * Lifetime model (the three threads of the new host_server):
 *   host_passive_start()   Resident threads: the request worker, the UDP/TCP echo and connect-back.
 *                          They live as long as the process (idempotent, a second call is a no-op).
 *   host_passive_attach()  rpmsg endpoint attach: called by the test thread after each mica_start;
 *                          registers the NS matches (rpmsg-rpc / rpmsg-tty / rpmsg-umt) and creates the
 *                          endpoints when the slave-core announce arrives.
 *   host_passive_detach()  Endpoint detach: called before slave_stop_delete (destroys the epts and
 *                          clears the flags so no residual frame reaches a destroyed rdev).
 *   host_passive_tx_lock() rpmsg send serialization lock: host_slave RUN/STOP frames and the worker
 *                          replies share one vring and must be mutually exclusive (openamp has no
 *                          internal lock, and concurrent sends corrupted the virtqueue).
 */
#ifndef HOST_PASSIVE_H
#define HOST_PASSIVE_H

#include <pthread.h>
#include <openamp/rpmsg.h>
#include <mica/mica.h>

int host_passive_start(void);
int host_passive_attach(struct mica_client *c);
void host_passive_detach(void);
pthread_mutex_t *host_passive_tx_lock(void);

#endif /* HOST_PASSIVE_H */
