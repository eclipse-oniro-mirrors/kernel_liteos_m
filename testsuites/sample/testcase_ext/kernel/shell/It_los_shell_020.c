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

#include <stdio.h>

#include "It_los_shell.h"
#include "shcmd.h"
#include "shcmdparse.h"
#include "los_memory.h"

#if defined(LOSCFG_SHELL)

/* Summary: OsShellKeyInit/OsShellKeyDeInit(NULL); expects OK/(UINT32)OS_ERROR, buf="ab c". */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    CHAR buf[CMD_KEY_LEN];
    CmdParsed cmdParsed;
    CmdKeyLink *keyLink = NULL;
    CmdKeyLink *node1 = NULL;
    CmdKeyLink *node2 = NULL;

#define S20_SNAP(tag) PRINTK("[S20Leak] %s used=%u\n", (tag), LOS_MemTotalUsedGet(m_aucSysMem0))

    S20_SNAP("entry");

    ret = OsCmdKeyShift(NULL, buf, sizeof(buf));
    ICUNIT_GOTO_EQUAL(ret, (UINT32)OS_ERROR, ret, EXIT);

    ret = OsCmdKeyShift("abc", NULL, sizeof(buf));
    ICUNIT_GOTO_EQUAL(ret, (UINT32)OS_ERROR, ret, EXIT);

    ret = OsCmdKeyShift("abcdef", buf, 4);
    ICUNIT_GOTO_EQUAL(ret, (UINT32)OS_ERROR, ret, EXIT);

    ret = OsCmdKeyShift("  ab  c ", buf, sizeof(buf));
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    ICUNIT_GOTO_STRING_EQUAL(buf, "ab c", 0, EXIT);

    ret = OsCmdParse(NULL, NULL);
    ICUNIT_GOTO_EQUAL(ret, (UINT32)OS_ERROR, ret, EXIT);
    ret = OsCmdParse((CHAR *)"", &cmdParsed);
    ICUNIT_GOTO_EQUAL(ret, (UINT32)OS_ERROR, ret, EXIT);
    S20_SNAP("post-parse");

    ret = OsShellKeyInit(NULL);
    ICUNIT_GOTO_EQUAL(ret, (UINT32)OS_ERROR, ret, EXIT);
    S20_SNAP("post-keyinit");

    OsShellKeyDeInit(NULL);

    keyLink = (CmdKeyLink *)LOS_MemAlloc(m_aucSysMem0, sizeof(CmdKeyLink));
    ICUNIT_GOTO_NOT_EQUAL(keyLink, NULL, 0, EXIT);
    (VOID)memset_s(keyLink, sizeof(CmdKeyLink), 0, sizeof(CmdKeyLink));
    keyLink->count = 0;
    LOS_ListInit(&(keyLink->list));
    OsShellKeyDeInit(keyLink);
    keyLink = NULL;

    keyLink = (CmdKeyLink *)LOS_MemAlloc(m_aucSysMem0, sizeof(CmdKeyLink));
    ICUNIT_GOTO_NOT_EQUAL(keyLink, NULL, 0, EXIT);
    (VOID)memset_s(keyLink, sizeof(CmdKeyLink), 0, sizeof(CmdKeyLink));
    keyLink->count = 0;
    LOS_ListInit(&(keyLink->list));
    node1 = (CmdKeyLink *)LOS_MemAlloc(m_aucSysMem0, sizeof(CmdKeyLink));
    node2 = (CmdKeyLink *)LOS_MemAlloc(m_aucSysMem0, sizeof(CmdKeyLink));
    if ((node1 == NULL) || (node2 == NULL)) {
        goto EXIT;
    }
    (VOID)memset_s(node1, sizeof(CmdKeyLink), 0, sizeof(CmdKeyLink));
    (VOID)memset_s(node2, sizeof(CmdKeyLink), 0, sizeof(CmdKeyLink));
    LOS_ListTailInsert(&(keyLink->list), &(node1->list));
    LOS_ListTailInsert(&(keyLink->list), &(node2->list));
    keyLink->count = 2;
    OsShellKeyDeInit(keyLink);
    keyLink = NULL;
    node1 = NULL;
    node2 = NULL;
    S20_SNAP("post-deinit-nodes");

    return LOS_OK;
EXIT:
    if (node2 != NULL) {
        (VOID)LOS_MemFree(m_aucSysMem0, node2);
    }
    if (node1 != NULL) {
        (VOID)LOS_MemFree(m_aucSysMem0, node1);
    }
    if (keyLink != NULL) {
        (VOID)LOS_MemFree(m_aucSysMem0, keyLink);
    }
    return LOS_OK;
}

VOID ItLosShell020(VOID)
{
    TEST_ADD_CASE("ItLosShell020", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_SHELL */
