/* Cortex-M BOX context shared with the kernel/box code (this directory is
 * on the kernel include path through arch:public): the user-space
 * probe behind IS_USER_ADDR(), and the user stack frame check. */
#ifndef LOS_ARCH_BOX_H
#define LOS_ARCH_BOX_H
#include "los_typedef.h"
#ifdef __cplusplus
extern "C" {
#endif
BOOL OsBoxUserStackSizeValid(UINT32 size);
BOOL IsParamAddrInUserspace(VOID);
#ifdef __cplusplus
}
#endif
#endif
