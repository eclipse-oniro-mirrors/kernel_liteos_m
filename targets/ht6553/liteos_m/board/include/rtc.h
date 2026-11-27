/*
 * HT655x RTC 驱动对外接口。
 *
 * 板载 32.768kHz 晶振不起振（RTCDSTA.OSC_RDY 恒为 0），RTC 时钟改用
 * HSE 24MHz 经 CMU.RTCCLKCFG.HSECLKDIV 分频得到（HSEDIVCLK）。
 */
#ifndef _RTC_H
#define _RTC_H

#include "los_compiler.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif

/* 初始化 RTC 时钟（HSE + HSEDIVCLK）并注册 POSIX 时间 hook。
 * 返回 0 成功，-1 失败（HSE 未起振等，此时不注册 hook）。 */
extern INT32 RtcInit(VOID);

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif
#endif
