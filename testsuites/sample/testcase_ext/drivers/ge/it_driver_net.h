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
    static const uint8_t ethHdr[] = {
        0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
        0x02, 0x11, 0x22, 0x33, 0x44, 0x55,
        0x88, 0xAB,
    };
    uint32_t i;
    for (i = 0; i < len; i++) {
        frame[i] = (uint8_t)(i + 1);
    }
    (void)memcpy_s(frame, len, ethHdr, sizeof(ethHdr));
}

VOID ItDriverNetSuite(VOID);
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
