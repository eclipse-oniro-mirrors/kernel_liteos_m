/*
 * Board build-definition header for hispark_hiditing (HI3322).
 *
 * kernel/base/los_hwi.c includes this by name under LOSCFG_BOX (the
 * stm32f407vet6 / ht6553 boards override the LITE_OS_SEC_* placement there).
 * This board keeps the generic placement: pull in the common definitions so
 * the include resolves.
 */
#ifndef _LOS_BUILDDEF_TARGET_H
#define _LOS_BUILDDEF_TARGET_H

#include "los_builddef.h"

/* BOX-world section names used by the generic kernel sources (los_hwi.c:
 * g_intCount and IntActive), mapped onto this board's link sections: kernel-
 * owned data read by the user world goes to the user read-only window, code
 * shared by both worlds goes to COMMON_TEXT. */
#ifndef LITE_OS_SEC_RODATA_USRSPACE
#define LITE_OS_SEC_RODATA_USRSPACE             __attribute__((section(".USER_READONLY_DATA")))
#endif

#ifndef LITE_OS_SEC_BOX_COMMSPACE
#define LITE_OS_SEC_BOX_COMMSPACE               __attribute__((section(".COMMON_TEXT")))
#endif

/* PMP entries of the dynamic box switch (board/pmp_init.c leaves them OFF and
 * unlocked). arch/risc-v/box/los_box_dispatch.h uses them by name. */
#ifndef BOX_PMP_RODATA_ENTRY
#define BOX_PMP_RODATA_ENTRY                    16
#endif

#ifndef BOX_PMP_TEXT_ENTRY
#define BOX_PMP_TEXT_ENTRY                      21
#endif

#ifndef BOX_PMP_DATA_ENTRY
#define BOX_PMP_DATA_ENTRY                      22
#endif

#endif /* _LOS_BUILDDEF_TARGET_H */
