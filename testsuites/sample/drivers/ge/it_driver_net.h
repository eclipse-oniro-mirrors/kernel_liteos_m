/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/* it_driver_net.h — net 驱动域自持头（2026-11-14 自 It_mcs_drv.h 拆分，域间解耦） */
#ifndef _IT_DRIVER_NET_H_
#define _IT_DRIVER_NET_H_

#include "osTest.h"
#include <stdint.h>
#include <string.h>
#include "los_compiler.h"
#include "los_debug.h"
#include "los_task.h"

#ifdef LOSCFG_MCS_NET
#include "net.h"

/* autoneg default config. NOTE: netConfig zero-filled means autoneg=0 +
 * speedMbps=0 which NetInit rejects with -EINVAL; autoneg must be set. */
static inline void ItDriverNetCfgAutoneg(netConfig *cfg)
{
    (void)memset_s(cfg, sizeof(*cfg), 0, sizeof(*cfg));
    cfg->portId = NET_PORT_GMAC1_RK3568;
    cfg->mode = NET_MODE_IRQ;
    cfg->autoneg = 1;
    cfg->promisc = 1;
}

/* build a complete ethernet frame (dst broadcast, src local admin,
 * ethertype 0x88AB test protocol), len must be 14..1514 */
static inline void ItDriverNetFillFrame(uint8_t *frame, uint32_t len)
{
    /* 以太网帧头模板（IEEE 802.3，14 字节）：
     * 目的 MAC = FF:FF:FF:FF:FF:FF：全 1 广播地址，验证驱动广播收发路径；
     * 源 MAC = 02:11:22:33:44:55：本地管理测试地址，首字节 0x02 置
     * locally administered 位，避免占用真实厂商 OUI；
     * EtherType = 0x88AB：测试自定义私有协议号（大端），与真实业务报文区分。
     * 帧头按模板整体拷入，避免逐字节下标魔数 */
    static const uint8_t ethHdr[] = {
        0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, /* 目的 MAC：广播地址 */
        0x02, 0x11, 0x22, 0x33, 0x44, 0x55, /* 源 MAC：本地管理测试地址 */
        0x88, 0xAB,                         /* EtherType：测试私有协议 */
    };
    uint32_t i;
    for (i = 0; i < len; i++) {
        frame[i] = (uint8_t)(i + 1);
    }
    (void)memcpy_s(frame, len, ethHdr, sizeof(ethHdr));
}

/* 域聚合 */
VOID ItDriverNetSuite(VOID);
/* 用例（api 001-005 / 功能 201-214 / 压力 301-303） */
VOID ItDriverNet001(VOID);
VOID ItDriverNet002(VOID);
VOID ItDriverNet003(VOID);
VOID ItDriverNet004(VOID);
VOID ItDriverNet005(VOID);
VOID ItDriverNet201(VOID);
VOID ItDriverNet202(VOID);
VOID ItDriverNet203(VOID);
VOID ItDriverNet204(VOID);
VOID ItDriverNet205(VOID);
VOID ItDriverNet206(VOID);
VOID ItDriverNet207(VOID);
VOID ItDriverNet208(VOID);
VOID ItDriverNet209(VOID);
VOID ItDriverNet210(VOID);
VOID ItDriverNet211(VOID);
VOID ItDriverNet212(VOID);
VOID ItDriverNet213(VOID);
VOID ItDriverNet214(VOID);
VOID ItDriverNet301(VOID);
VOID ItDriverNet302(VOID);
VOID ItDriverNet303(VOID);
#endif /* LOSCFG_MCS_NET */
#endif
