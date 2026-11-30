/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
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

#include "shcmd.h"
#include "shell.h"
#include "stdlib.h"
#include "sys/time.h"
#include "sys/stat.h"
#include "securec.h"
#include <string.h>
#include <time.h>

/* sys/time.h 未导出该声明（内核 time.c 内部自带一份）；时区参数这里恒为 NULL */
extern int settimeofday(const struct timeval *tv, const void *tz);

#define  DATE_ERR           (-1)
#define  DATE_OK            0

static INT32 DateGetNum(const CHAR *s, INT32 len, INT32 *out)
{
    INT32 v = 0;
    INT32 i;

    for (i = 0; i < len; i++) {
        if ((s[i] < '0') || (s[i] > '9')) {
            return DATE_ERR;
        }
        v = v * 10 + (s[i] - '0');
    }
    *out = v;
    return DATE_OK;
}

/* 解析 "YYYY-MM-DD" + "HH:MM:SS"，按本地时区填 struct tm。 */
static INT32 DateParse(const CHAR *ds, const CHAR *ts, struct tm *tmv)
{
    INT32 y, mo, d, h, mi, s;

    if ((strlen(ds) != 10) || (ds[4] != '-') || (ds[7] != '-')) {
        return DATE_ERR;
    }
    if ((strlen(ts) != 8) || (ts[2] != ':') || (ts[5] != ':')) {
        return DATE_ERR;
    }
    if ((DateGetNum(ds, 4, &y) != DATE_OK) || (DateGetNum(ds + 5, 2, &mo) != DATE_OK) ||
        (DateGetNum(ds + 8, 2, &d) != DATE_OK) || (DateGetNum(ts, 2, &h) != DATE_OK) ||
        (DateGetNum(ts + 3, 2, &mi) != DATE_OK) || (DateGetNum(ts + 6, 2, &s) != DATE_OK)) {
        return DATE_ERR;
    }
    if ((y < 2000) || (y > 2099) || (mo < 1) || (mo > 12) || (d < 1) || (d > 31) ||
        (h > 23) || (mi > 59) || (s > 59)) {
        return DATE_ERR;
    }
    (VOID)memset_s(tmv, sizeof(*tmv), 0, sizeof(*tmv));
    tmv->tm_year = y - 1900;
    tmv->tm_mon = mo - 1;
    tmv->tm_mday = d;
    tmv->tm_hour = h;
    tmv->tm_min = mi;
    tmv->tm_sec = s;
    tmv->tm_isdst = 0;
    return DATE_OK;
}

INT32 OsShellCmdDate(INT32 argc, const CHAR **argv)
{
    struct timeval nowTime;
    struct tm tmv;
    time_t sec;

    if (argc == 1) { /* 1:count of parameters */
        if (gettimeofday(&nowTime, NULL)) {
            return DATE_ERR;
        }
        PRINTK("%s\n", ctime(&nowTime.tv_sec));
        return DATE_OK;
    }

    /* date YYYY-MM-DD HH:MM:SS：按本地时区校时（mktime 转 UTC 后写入 RTC） */
    if (argc == 3) { /* 3:count of parameters */
        if (DateParse(argv[1], argv[2], &tmv) != DATE_OK) {
            PRINTK("usage: date [YYYY-MM-DD HH:MM:SS]\n");
            return DATE_ERR;
        }
        sec = mktime(&tmv);
        if (sec == (time_t)(-1)) {
            PRINTK("date: invalid time\n");
            return DATE_ERR;
        }
        nowTime.tv_sec = sec;
        nowTime.tv_usec = 0;
        if (settimeofday(&nowTime, NULL) != 0) {
            PRINTK("date: set failed\n");
            return DATE_ERR;
        }
        if (gettimeofday(&nowTime, NULL) == 0) {
            PRINTK("%s\n", ctime(&nowTime.tv_sec));
        }
        return DATE_OK;
    }

    PRINTK("usage: date [YYYY-MM-DD HH:MM:SS]\n");
    return DATE_ERR;
}

