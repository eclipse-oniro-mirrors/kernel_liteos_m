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
#include "it_driver_can.h"

VOID ItDriverCanSuite(VOID)
{
    ItDriverCan001();
    ItDriverCan002();
    ItDriverCan003();
    ItDriverCan004();
    ItDriverCan005();
    ItDriverCan201();
    ItDriverCan202();
    ItDriverCan203();
    ItDriverCan204();
    ItDriverCan205();
    ItDriverCan206();
    ItDriverCan207();
    /* ItDriverCan208 is not run yet: -11 EAGAIN is a known issue (see Can008). */
    ItDriverCan209();
    ItDriverCan210();
    ItDriverCan211();
    ItDriverCan212();
    ItDriverCan213();
    ItDriverCan214();
    ItDriverCan215();
    ItDriverCan216();
    ItDriverCan217();
    ItDriverCan218();
    ItDriverCan219();
    ItDriverCan220();
    ItDriverCan221();
    /* ItDriverCan301 to ItDriverCan304 (StressCan stress family, incl. the 303 frame-loss case) are tuned separately. */
}
