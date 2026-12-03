/*
 * Copyright (c) 2026 Huawei Device Co., Ltd. All rights reserved.
 * Description: cppsupport test suite entry
 */

#include "osTest.h"
#include "It_los_cppsupport.h"

VOID ItSuiteLosCppsupport(void)
{
    ItLosCppsupport001();
    ItLosCppsupport002();
#ifndef LOSCFG_OBSOLETE_API
    ItLosCppsupport003();
#endif
    ItLosCppsupport004();
    ItLosCppsupport005();
}
