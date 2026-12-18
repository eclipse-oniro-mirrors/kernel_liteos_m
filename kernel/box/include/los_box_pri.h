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

#ifndef LOS_BOX_PRI_H
#define LOS_BOX_PRI_H

#ifdef LOSCFG_BOX

#include "los_typedef.h"
#include "los_list.h"
#include "los_task.h"
#include "los_task_base.h"
#include "los_error.h"
#include "los_sec_pri.h"
#include "arch_generic/barrier.h"
#include "los_box_param.h"   /* user-parameter hooks shared with kernel/base */
#ifdef LOSCFG_BOX
#include "los_arch_box.h"
#endif

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

#ifndef LOSCFG_BASE_BOX_MAX_LIMIT
#define LOSCFG_BASE_BOX_MAX_LIMIT       2
#endif
#ifndef OS_BOX_MEM_LAYOUT_NUM
#define OS_BOX_MEM_LAYOUT_NUM           1
#endif
#ifndef LOS_BOX_BASE_ID
#define LOS_BOX_BASE_ID                 0
#endif

#define OS_BOX_SERVICE_LIMIT            10

#define LOS_MOD_BOX                     0x2A
#define LOS_ERRNO_BOX_BOXID_ERR         LOS_ERRNO_OS_ERROR(LOS_MOD_BOX, 0x00)
#define LOS_ERRNO_BOX_STATUS_ERR        LOS_ERRNO_OS_ERROR(LOS_MOD_BOX, 0x01)
#define LOS_ERRNO_BOX_TSK_INIT_ERR      LOS_ERRNO_OS_ERROR(LOS_MOD_BOX, 0x03)
#define LOS_ERRNO_BOX_INVALID_ADDR      LOS_ERRNO_OS_ERROR(LOS_MOD_BOX, 0x04)
#define LOS_ERRNO_BOX_MEMCPY_ERR        LOS_ERRNO_OS_ERROR(LOS_MOD_BOX, 0x05)

#define OS_BOX_UNINIT                   ((UINT8)0U)
#define OS_BOX_INIT                     ((UINT8)1U)
#define OS_BOX_INITING                  ((UINT8)2U)
#define OS_BOX_SET_TIME                 ((UINT8)0x10)
#define OS_BOX_TRUST                    ((UINT8)0x20)
#define OS_BOX_NOLOAD                   ((UINT8)0x80)

#define BOX_SHPERM_DENY                 0U
#define OS_BOX_SHPERM_DENY              0U
#define OS_BOX_SHPERM_ALLOW             1U
#define OS_KERNEL_BOX                   0xFFU

#define OS_BOX_INIT_STATUS_MASK         ((UINT8)0x3)
#define BOX_SET_TIME_RIGHT(boxStatus)   (((boxStatus) & OS_BOX_SET_TIME) == OS_BOX_SET_TIME)
#define BOX_IS_NOLOAD(boxStatus)        (((boxStatus) & OS_BOX_NOLOAD) == OS_BOX_NOLOAD)
#define BOX_IS_INIT(boxStatus)          (((boxStatus) & OS_BOX_INIT_STATUS_MASK) == OS_BOX_INIT)
#define BOX_IS_INITING(boxStatus)       (((boxStatus) & OS_BOX_INIT_STATUS_MASK) == OS_BOX_INITING)
#define BOX_IS_UNINIT(boxStatus)        (((boxStatus) & OS_BOX_INIT_STATUS_MASK) == OS_BOX_UNINIT)
#define BOX_IS_TRUST(boxStatus)         (((boxStatus) & OS_BOX_TRUST) == OS_BOX_TRUST)
#define BOX_SET_INIT_STATUS(boxStatus, initStatus) \
    ((boxStatus) = ((boxStatus) & ~OS_BOX_INIT_STATUS_MASK) | (initStatus))

#define OS_BOX_GET_BID(id)              ((((id) >> 16) & (UINT32)0xFFFF) - (UINT32)1)
#define OS_BOX_GET_ID(id)               ((id) & (UINT32)0xFFFF)
#define OS_BOX_SET_ID(boxId, id)        (((UINT32)((boxId) + (UINT32)1) << 16) | (id & (UINT32)0xFFFF))
#define OS_TASK_ID_IS_KER(taskId)       ((((taskId) >> 16) & (UINT32)0xFFFF) == (UINT32)0)

#ifndef LITE_OS_SEC_USER_RO_DATA
#define LITE_OS_SEC_USER_RO_DATA        __attribute__((section(".USER_READONLY_DATA")))
#endif

#ifndef LITE_OS_SEC_USER_RO_BSS
#define LITE_OS_SEC_USER_RO_BSS         __attribute__((section(".USER_READONLY_BSS")))
#endif

#define LITE_OS_SEC_USRROM_TEXT     __attribute__((section(".usrtcm.text")))

#ifndef LITE_OS_SEC_TEXT_USRSPACE
#define LITE_OS_SEC_TEXT_USRSPACE   __attribute__((section(".usr.text")))
#endif

#define SYS_MODE_DEFAULT_KERNEL     0

#ifndef KERNEL_BOX_LIMIT
#define KERNEL_BOX_LIMIT                LOSCFG_BASE_BOX_MAX_LIMIT
#endif
#define LOS_IN_KERNEL                   (g_sysMode == 0)
#define IS_USER_ADDR()                  IsParamAddrInUserspace()   /* arch: los_arch_box.h */
#define IS_DRV_BOX(boxid)               0
#define IS_TRUST_CONTEXT(boxCB)         (((boxCB) == NULL) || (IS_DRV_BOX((boxCB)->boxId)) || !IS_USER_ADDR())
#define OS_SID_BOX_INIT(box)            OsSIdBoxInit(NULL, NULL, (box)->boxSIdPool, (box)->boxSIdPoolSize)

typedef struct SysMemLayoutTag {
    union {
        struct {
            UINTPTR sysUsrTextStartAddr;
            UINTPTR sysUsrTextEndAddr;
            UINTPTR sysUsrRodataStartAddr;
            UINTPTR sysUsrRodataEndAddr;
            UINTPTR sysUsrDataStartAddr;
            UINTPTR sysUsrDataEndAddr;
        };
        struct {
            UINTPTR textStartAddr;
            UINTPTR textEndAddr;
            UINTPTR rodataStartAddr;
            UINTPTR rodataEndAddr;
            UINTPTR dataStartAddr;
            UINTPTR dataEndAddr;
        };
    };
} SysMemLayout;

typedef struct BoxMemLayoutTag {
    UINTPTR boxTextStartAddr;
    UINTPTR boxTextEndAddr;
    UINTPTR boxRodataStartAddr;
    UINTPTR boxRodataEndAddr;
    UINTPTR boxDataStartAddr;
    UINTPTR boxDataEndAddr;
    VOID *boxMemPoolAddr;
    VOID *boxMemPoolEndAddr;
    UINT32 boxMemPoolSize;
    UINTPTR boxDataLoadStartAddr;
    UINTPTR boxDataLoadEndAddr;
    UINT32 boxDataLoadSize;
    UINTPTR boxBssStartAddr;
    UINTPTR boxBssEndAddr;
    UINT32 boxBssSize;
} BoxMemLayout;

#include "los_percpu_pri.h"

#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
typedef enum {
    DL_STATUS_NOT_LOADED = 0,
    DL_STATUS_LOADING,
    DL_STATUS_LOADED,
} DlLoadStatus;

struct DynModuleInfo;
typedef struct BoxDlInfoTag {
    struct DynModuleInfo *moduleHandle;
    UINTPTR codeStart;
    UINT32  codeSize;
    UINTPTR dataStart;
    UINT32  dataSize;
#ifndef LOSCFG_DYNLOAD_SPLIT_LOAD
    UINTPTR bgRegionStart;
    UINT32  bgRegionSize;
#else
    UINTPTR bgCodeStart;
    UINT32  bgCodeSize;
    UINTPTR bgDataStart;
    UINT32  bgDataSize;
    UINTPTR gotBase;   /* the active module's GOT base */
#endif
    UINT8   status;
} BoxDlInfo;

extern BoxDlInfo g_kernelDlInfo;
extern VOID OsDlMemProtSwitch(VOID);
#ifdef LOSCFG_DYNLOAD_SPLIT_LOAD
extern VOID OsBoxTskSetRegByGot(VOID *usrStackSP, UINTPTR gotBase);
#endif
#endif

typedef struct LosBoxCBtag {
    UINT16 boxId;
    BoxMemLayout layout[OS_BOX_MEM_LAYOUT_NUM];
    LOS_DL_LIST taskCBList;
    TSK_ENTRY_FUNC boxEntryTask;
    UINT8 boxStatus;
    UINT32 swtmrTaskId;
#ifdef LOSCFG_BASE_CORE_SWTMR
    ExpiryList swtmrExpiryList;
#endif
    UINT32 boxPerm;
    SIdObj *boxSIdPool;
    UINT32 boxSIdPoolSize;
    UINT32 entryTaskStackSize;
    UINT8 *stack;
    CHAR entryTaskName[LOS_TASK_NAMELEN];
    UINT16 entryTaskPrio;
    UINT32 dynboxWord;
    UINT32 shellPerm;
    UINT32 enableLms;
#ifndef LOSCFG_TASK_STACK_REUSE
    VOID *boxResRecycleStackList;
    UINT32 boxResRecycleStackNum;
#endif
    UINTPTR boxResStartAddr;
    UINTPTR boxResEndAddr;
    VOID *boxResTaskList;
    VOID *boxResStackList;
    UINT32 boxResTaskNum;
    VOID *boxResEvtList;
    VOID *boxResEvtEntityList;
    UINT32 boxResEvtNum;
    VOID *boxResCondList;
    VOID *boxResCondEntityList;
    UINT32 boxResCondNum;
    VOID *boxResMuxList;
    VOID *boxResMuxEntityList;
    UINT32 boxResMuxNum;
    VOID *boxResQueList;
    VOID *boxResQueEntityList;
    UINT32 boxResQueNum;
    VOID *boxResSemList;
    VOID *boxResSemEntityList;
    UINT32 boxResSemNum;
    VOID *boxResShmList;
    VOID *boxResShmEntityList;
    UINT32 boxResShmNum;
    VOID *boxResSwtList;
    UINTPTR boxResSwtQueue;
    UINT32 boxResSwtNum;
    UINT32 boxResSwtQueueLen;
    UINTPTR perboxData;
#ifdef LOSCFG_DYNLOAD_MEM_PROT_ENABLE
    BoxDlInfo dlInfo;
#endif
} LosBoxCB;

typedef struct {
    VOID *service[OS_BOX_SERVICE_LIMIT];
} BOX_SERVICE_TABLE;

extern LosBoxCB *g_boxCBArr;
extern LosBoxCB g_userBoxCBArr[LOSCFG_BASE_BOX_MAX_LIMIT];
extern SysMemLayout *g_sysMemLayout;
extern SysMemLayout g_sysMemLayoutArr[OS_BOX_MEM_LAYOUT_NUM];
extern BOX_SERVICE_TABLE g_boxServiceTable[LOSCFG_BASE_BOX_MAX_LIMIT];
extern LOS_DL_LIST g_boxFreeTask[LOSCFG_BASE_BOX_MAX_LIMIT];
/* current-context globals: kernel writes, user world reads */
extern UINT32 g_sysMode;
extern volatile UINT32 g_curBoxId;
extern UINTPTR g_boxLocalPool[OS_BOX_MEM_LAYOUT_NUM];
extern volatile UINT64 g_usrTickCount;

STATIC INLINE UINT64 OsUsrTickCountGet(VOID)
{
    UINT64 tickA;
    UINT64 tickB;

    do {
        tickA = g_usrTickCount;
        DMB();
        tickB = g_usrTickCount;
        DMB();
    } while (tickA != tickB);
    return tickA;
}

extern UINT32 OsBoxInit(LosBoxCB * const userBoxArr, SysMemLayout * const sysMemLayoutArr);
extern LosBoxCB *OsGetCurBoxCB(VOID);
extern VOID MpuLayoutInit(VOID);
extern VOID BoxMpuSwitch(const LosBoxCB *boxCB);
#ifdef LOSCFG_BASE_IPC_SHMEM
extern VOID BoxShmRegionSwitch(const LosTaskCB *taskCB);
#endif
extern VOID *OsBoxTskUserStackInit(LosTaskCB *taskCB, VOID *userStackBase, UINT32 userStackSize);
extern UINT32 OsBoxUsrStackWaterLine(const LosTaskCB *taskCB);
extern VOID OsExcSvcCall(VOID);

extern UINT32 OsBoxTaskInit(UINT16 boxId, LosTaskCB *taskList, LosTaskStack *stackList, UINT32 taskNum);
#define STACK_TYPE_STATIC    0
#define STACK_TYPE_DYNAMIC   1
extern UINT32 OsUsrTaskCreateOnly(UINT32 *taskId, TSK_INIT_PARAM_S *initParam, VOID *usrTopStack,
                                  LosBoxCB *boxCB, BOOL taskStackType);
extern BOOL OsBoxTaskIdCheckInvalid(UINT32 taskId);
extern UINT32 OsBoxTaskGetFreeTaskCB(LosTaskCB **taskCB, const LosBoxCB *boxCB);
extern VOID OsBoxTaskFreeUsedTaskCB(LosTaskCB *taskCB, const LosBoxCB *boxCB);
extern VOID *OsBoxKernelStackAlloc(const LosBoxCB *boxCB, UINT32 stackSize);
extern VOID OsBoxKernelStackFree(LosTaskCB *taskCB);
extern VOID OsBoxKernelStackFreeNode(VOID *stackBase, const LosBoxCB *boxCB);
extern VOID OsBoxUserStackRecycle(LosTaskCB *taskCB);
extern UINT32 OsFirstBoxTaskCreate(UINT32 *taskId, TSK_INIT_PARAM_S *initParam, VOID *topStack,
                                   LosBoxCB *boxCB);

extern UINT32 OsTaskCreateOnlyDynamic(UINT32 *taskId, TSK_INIT_PARAM_S *initParam, VOID *usrTopStack);
extern UINT32 OsTaskKernelCreateDynamicDo(UINT32 *taskId, TSK_INIT_PARAM_S *initParam, VOID *topStack);
extern VOID  *OsTaskGetRecycleStack(VOID);

extern UINT32 OsBoxResInit(LosBoxCB *box);

extern UINT32 OsGetBoxAndSetStatus(UINT16 boxId, LosBoxCB **boxCB);
extern UINT32 OsBoxRestart(UINT16 boxId);
extern VOID OsBoxDestroy(UINT16 boxId);
extern VOID OsTaskDestroy(LosBoxCB *boxCB);

extern VOID OsSIdDrvBoxIpcRelease(const LosBoxCB *boxCB);
extern VOID OsSIdBoxResDestroy(const LosBoxCB *boxCB);
extern VOID OsSwtmrDestroy(const LosBoxCB *boxCB);

/* OsCheckValidXxx / OsCopyXxx short-circuit in interrupt/exception/trust context */
extern UINT32 OsCheckValidAddrWithSection(UINTPTR address, UINT32 len, const LosBoxCB *boxCB);
extern UINT32 OsCheckValidAddrWithBox(UINTPTR address, UINT32 len);
extern UINT32 OsCheckValidTextAddr(UINTPTR address, UINT32 len);
extern UINT32 OsCheckValidRodataAddr(UINTPTR address, UINT32 len);
extern UINT32 OsCheckValidPoolAddr(UINTPTR address, UINT32 len);
extern UINT32 OsCheckValidDataAddr(UINTPTR address, UINT32 len);
extern UINT32 OsCheckValidAddr(UINTPTR address, UINT32 len);
extern UINT32 OsCopyFromUser(VOID *to, const VOID *from, UINT32 size);
extern UINT32 OsCopyToUser(VOID *to, const VOID *from, UINT32 size);
extern UINT32 OsStrlenFromUser(const CHAR *src, UINT32 count);

#if defined(LOSCFG_FS_VFS)
/* user-world file syscalls (kernel/box/los_fs_box.c): SVC-path wrappers
 * that validate and copy user pointers, then call the kernel VFS. */
extern INT32 SYS_FsOpen(const char *path, INT32 flags, INT32 mode);
extern INT32 SYS_FsClose(INT32 fd);
extern INT32 SYS_FsRead(INT32 fd, void *buf, UINT32 nbyte);
extern INT32 SYS_FsWrite(INT32 fd, const void *buf, UINT32 nbyte);
extern INT32 SYS_FsLseek(INT32 fd, INT32 offset, INT32 whence);
extern INT32 SYS_FsAccess(const char *path, INT32 mode);
extern INT32 SYS_FsStat(const char *path, INT32 *size);
#endif

#ifdef __cplusplus
}
#endif /* __cplusplus */

#else /* !LOSCFG_BOX */
#include "los_typedef.h"

/* The one fold macro with a consumer outside kernel/box/: los_queue.c's
 * LOS_QueueCreate argument check compiles without a BOX gate, so a
 * BOX=off build resolves the name to a pass-through. The other six
 * OsCheckValid* folds had consumers only inside kernel/box/ (never
 * compiled with BOX off) and were removed as dead folds. */
#define OsCheckValidDataAddr(address, len)                ((UINT32)LOS_OK)
#endif /* LOSCFG_BOX */

#endif /* LOS_BOX_PRI_H */
