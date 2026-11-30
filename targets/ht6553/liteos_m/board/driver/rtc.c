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

/*
 * HT655x 实时时钟（RTC）驱动。
 * 板载 32.768kHz 晶振不起振（RTCDSTA.OSC_RDY 恒为 0），改用 HSEDIVCLK：
 * HSE 24MHz/(HSECLKDIV+1)，HSECLKDIV=731 -> 32786.9Hz。
 * 读：RTCRD=1 -> 等清零 -> 读 WEEKR..SECR；写：RTCWR=0 -> 写 7 寄存器（周在前）
 * -> RTCWR=1 -> 等 RTCWR_BUSY 清零。寄存器为二进制（非 BCD），年份 2000~2099。
 */
#include <stdint.h>
#include <stdio.h>
#include "rtc.h"
#include "rtc_time_hook.h"

#define REG32(addr)             (*(volatile uint32_t *)(uintptr_t)(addr))

/* CMU（写保护，WPREG 写 0xA55A 解锁） */
#define CMU_WPREG               REG32(0x40023800UL)
#define CMU_CLKSTA              REG32(0x40023818UL)
#define CMU_CLKCTRL0            REG32(0x4002382CUL)
#define CMU_RTCCLKCFG           REG32(0x40023878UL)
#define CMU_APB1CLKCTRL         REG32(0x400238B0UL)

#define CMU_APB1_RTC_BIT        (1UL << 20)     /* VRTCDAPBEN */
#define CMU_CLKCTRL0_HSEEN      (1UL << 1)
#define CMU_CLKSTA_HSERDY       (1UL << 3)

/* HSE 24MHz：HSEDIVCLK = 24MHz / (731 + 1) = 32786.9Hz */
#define HSE_HZ                  24000000UL
#define RTC_HSECLKDIV           (HSE_HZ / 32768UL - 1UL)    /* 731 */

/* 分频误差补偿：24MHz/732 = 32786.885Hz，比 32768Hz 快 18.885Hz。
 * DFi 每 LSB = 1/512Hz，正值使时钟变慢，故写入 +9669 = 18.885 * 512。 */
#define RTC_DFI_TRIM            9669L

/* RTC @ 0x40002800 */
#define RTC_CON                 REG32(0x40002800UL)
#define RTC_SECR                REG32(0x40002818UL)
#define RTC_MINR                REG32(0x4000281CUL)
#define RTC_HOURR               REG32(0x40002820UL)
#define RTC_DAYR                REG32(0x40002824UL)
#define RTC_MONTHR              REG32(0x40002828UL)
#define RTC_YEARR               REG32(0x4000282CUL)
#define RTC_WEEKR               REG32(0x40002830UL)
#define RTC_RD                  REG32(0x4000283CUL)
#define RTC_WR                  REG32(0x40002840UL)
#define RTC_DFIH                REG32(0x40002888UL)
#define RTC_DFIL                REG32(0x4000288CUL)
#define RTC_WREG                REG32(0x40002914UL)
#define RTC_DSTA                REG32(0x40002920UL)

#define RTC_CON_RTCEN           (1UL << 15)
#define RTC_CON_CLKSEL_MSK      (3UL << 12)
#define RTC_CON_CLKSEL_HSE      (2UL << 12)     /* HSEDIVCLK */
#define RTC_CON_AUTOC           (1UL << 0)      /* 1 = 手动补偿，误差取 DFiH/DFiL */

#define RTC_WREG_UNPROTECT      1UL
#define RTC_DSTA_RTCWRBUSY      (1UL << 4)

#define RTC_SEC_MASK            0x3FUL
#define RTC_MIN_MASK            0x3FUL
#define RTC_HOUR_MASK           0x1FUL
#define RTC_DAY_MASK            0x1FUL
#define RTC_MONTH_MASK          0x0FUL
#define RTC_YEAR_MASK           0x7FUL
#define RTC_WEEK_MASK           0x07UL

#define RTC_YEAR_BASE           2000U
#define RTC_YEAR_MAX            2099U
#define RTC_RD_TIMEOUT          100000UL
#define RTC_WR_TIMEOUT          100000UL
#define RTC_HSE_TIMEOUT         5000000UL     /* 24MHz 晶振起振通常 <10ms，留足余量 */

typedef struct {
    uint8_t week;
    uint8_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t min;
    uint8_t sec;
} RtcCal;

static VOID CmuUnlock(VOID)
{
    for (UINT32 i = 0; i < 16U; i++) {
        CMU_WPREG = 0x0000A55AUL;
        if (CMU_WPREG == 0x1UL) {
            return;
        }
    }
}

/* 公历 -> 1970-01-01 起的天数 */
static UINT32 DaysFromCivil(UINT32 y, UINT32 m, UINT32 d)
{
    UINT32 era;
    UINT32 yoe;
    UINT32 doy;
    UINT32 doe;

    y -= (m <= 2U) ? 1U : 0U;
    era = y / 400U;
    yoe = y - era * 400U;
    doy = (153U * ((m > 2U) ? (m - 3U) : (m + 9U)) + 2U) / 5U + d - 1U;
    doe = yoe * 365U + yoe / 4U - yoe / 100U + doy;
    return era * 146097U + doe - 719468U;
}

/* 1970-01-01 起的天数 -> 公历 */
static VOID CivilFromDays(UINT32 z, UINT32 *y, UINT32 *m, UINT32 *d)
{
    UINT32 era;
    UINT32 doe;
    UINT32 yoe;
    UINT32 doy;
    UINT32 mp;

    z += 719468U;
    era = z / 146097U;
    doe = z - era * 146097U;
    yoe = (doe - doe / 1460U + doe / 36524U - doe / 146096U) / 365U;
    *y = yoe + era * 400U;
    doy = doe - (365U * yoe + yoe / 4U - yoe / 100U);
    mp = (5U * doy + 2U) / 153U;
    *d = doy - (153U * mp + 2U) / 5U + 1U;
    *m = (mp < 10U) ? (mp + 3U) : (mp - 9U);
    if (*m <= 2U) {
        (*y)++;
    }
}

static INT32 RtcHwRead(RtcCal *c)
{
    UINT32 i;

    RTC_RD = 1UL;
    for (i = 0; i < RTC_RD_TIMEOUT; i++) {
        if ((RTC_RD & 1UL) == 0UL) {
            break;
        }
    }
    if ((RTC_RD & 1UL) != 0UL) {
        return -1;
    }

    c->week  = (uint8_t)(RTC_WEEKR & RTC_WEEK_MASK);
    c->year  = (uint8_t)(RTC_YEARR & RTC_YEAR_MASK);
    c->month = (uint8_t)(RTC_MONTHR & RTC_MONTH_MASK);
    c->day   = (uint8_t)(RTC_DAYR & RTC_DAY_MASK);
    c->hour  = (uint8_t)(RTC_HOURR & RTC_HOUR_MASK);
    c->min   = (uint8_t)(RTC_MINR & RTC_MIN_MASK);
    c->sec   = (uint8_t)(RTC_SECR & RTC_SEC_MASK);
    return 0;
}

static INT32 RtcHwWrite(const RtcCal *c)
{
    UINT32 old = RTC_WREG;
    UINT32 i;

    RTC_WREG = RTC_WREG_UNPROTECT;
    RTC_CON |= RTC_CON_RTCEN;

    RTC_WR = 0UL;
    RTC_WEEKR  = c->week;
    RTC_YEARR  = c->year;
    RTC_MONTHR = c->month;
    RTC_DAYR   = c->day;
    RTC_HOURR  = c->hour;
    RTC_MINR   = c->min;
    RTC_SECR   = c->sec;
    RTC_WR = 1UL;

    for (i = 0; i < RTC_WR_TIMEOUT; i++) {
        if ((RTC_DSTA & RTC_DSTA_RTCWRBUSY) == 0UL) {
            break;
        }
    }
    RTC_WREG = old;
    return ((RTC_DSTA & RTC_DSTA_RTCWRBUSY) != 0UL) ? -1 : 0;
}

static INT32 RtcGetTimeHook(UINT64 *usec)
{
    RtcCal c;
    UINT32 year;
    UINT32 days;
    UINT64 sec;

    if (usec == NULL) {
        return -1;
    }
    if (RtcHwRead(&c) != 0) {
        return -1;
    }
    year = RTC_YEAR_BASE + c.year;
    if ((c.month < 1U) || (c.month > 12U) || (c.day < 1U) || (c.day > 31U) ||
        (c.hour > 23U) || (c.min > 59U) || (c.sec > 59U)) {
        return -1;
    }
    days = DaysFromCivil(year, c.month, c.day);
    sec = (UINT64)days * 86400ULL + (UINT64)c.hour * 3600ULL +
          (UINT64)c.min * 60ULL + (UINT64)c.sec;
    *usec = sec * 1000000ULL;
    return 0;
}

static INT32 RtcSetTimeHook(UINT64 msec, UINT64 *usec)
{
    RtcCal c;
    UINT64 us;
    UINT32 days;
    UINT32 rem;
    UINT32 year;
    UINT32 month;
    UINT32 day;

    us = (usec != NULL) ? *usec : msec * 1000ULL;
    days = (UINT32)(us / 1000000ULL / 86400ULL);
    rem = (UINT32)(us / 1000000ULL % 86400ULL);

    CivilFromDays(days, &year, &month, &day);
    if ((year < RTC_YEAR_BASE) || (year > RTC_YEAR_MAX)) {
        return -1;
    }

    c.year  = (uint8_t)(year - RTC_YEAR_BASE);
    c.month = (uint8_t)month;
    c.day   = (uint8_t)day;
    c.hour  = (uint8_t)(rem / 3600UL);
    c.min   = (uint8_t)((rem % 3600UL) / 60UL);
    c.sec   = (uint8_t)(rem % 60UL);
    c.week  = (uint8_t)(((days + 3UL) % 7UL) + 1UL);   /* 1=周一 ... 7=周日 */
    return RtcHwWrite(&c);
}

static struct RtcTimeHook g_rtcHook = {
    .RtcGetTickHook = NULL,
    .RtcGetTimeHook = RtcGetTimeHook,
    .RtcSetTimeHook = RtcSetTimeHook,
    .RtcGetTimezoneHook = NULL,
    .RtcSetTimezoneHook = NULL,
};

INT32 RtcInit(VOID)
{
    UINT32 i;
    UINT32 old;

    /* RTC 寄存器组的 APB1 时钟 */
    CmuUnlock();
    CMU_APB1CLKCTRL |= CMU_APB1_RTC_BIT;
    CMU_WPREG = 0UL;

    /* 打开 HSE（HSEIN/HSEOUT 上的 24MHz 晶振） */
    CmuUnlock();
    CMU_CLKCTRL0 |= CMU_CLKCTRL0_HSEEN;
    CMU_WPREG = 0UL;

    for (i = 0; i < RTC_HSE_TIMEOUT; i++) {
        if ((CMU_CLKSTA & CMU_CLKSTA_HSERDY) != 0UL) {
            break;
        }
    }
    if ((CMU_CLKSTA & CMU_CLKSTA_HSERDY) == 0UL) {
        printf("[rtc] HSE not ready, RTC disabled\n");
        return -1;
    }

    /* HSECLKDIV = 731 -> 24MHz/732 = 32786.9Hz */
    CmuUnlock();
    CMU_RTCCLKCFG = (RTC_HSECLKDIV & 0x3FFUL) << 8;
    CMU_WPREG = 0UL;

    /* RTC 时钟源选择 HSEDIVCLK 并使能 RTC */
    old = RTC_WREG;
    RTC_WREG = RTC_WREG_UNPROTECT;
    RTC_CON = (RTC_CON & ~RTC_CON_CLKSEL_MSK) | RTC_CON_CLKSEL_HSE | RTC_CON_RTCEN;
    RTC_WREG = old;

    /* 手动补偿 HSEDIVCLK 的 +577ppm 偏差（AutoC=1，先写 DFiH 再写 DFiL） */
    old = RTC_WREG;
    RTC_WREG = RTC_WREG_UNPROTECT;
    RTC_CON |= RTC_CON_AUTOC;
    RTC_DFIH = ((UINT32)RTC_DFI_TRIM >> 16) & 0x1FUL;
    RTC_DFIL = (UINT32)RTC_DFI_TRIM & 0xFFFFUL;
    RTC_WREG = old;

    /* 注册 POSIX 时间 hook */
    LOS_RtcHookRegister(&g_rtcHook);
    printf("[rtc] HSEDIVCLK = HSE(%uHz)/%u, trim DFi=%d/512Hz\n", (unsigned int)HSE_HZ,
           (unsigned int)(RTC_HSECLKDIV + 1UL), (int)RTC_DFI_TRIM);
    return 0;
}
