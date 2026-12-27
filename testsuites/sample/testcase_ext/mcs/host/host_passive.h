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
 * host_passive.h — mcs host 被动服务（np socket 代理 / pfs 代理 / echo / E2E 配合）
 *
 * 生命周期模型（新架构 host_server 三线程）：
 *   host_passive_start()  常驻线程：请求 worker + UDP/TCP echo + connect-back。
 *                         进程存活期间一直在（幂等，重复调用 no-op）。
 *   host_passive_attach() rpmsg 端点挂载：测试线程每轮 mica_start 后调用，
 *                         注册 NS match（rpmsg-rpc / rpmsg-tty / rpmsg-umt），
 *                         从核 announce 到达即建端点。
 *   host_passive_detach() 端点解挂：slave_stop_delete 前调用（destroy ept +
 *                         清标志，防残留帧派发/响应到已销毁 rdev）。
 *   host_passive_tx_lock() rpmsg 发送串行化锁——host_slave 的 RUN/STOP 帧
 *                         与 worker 响应帧共用同一 vring，必须互斥（openamp
 *                         无内部锁，并发 send 竞态损坏 virtqueue）。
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
