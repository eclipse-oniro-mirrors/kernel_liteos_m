#if defined(LOSCFG_BOX) && (LOSCFG_BASE_IPC_EVENT == 1)
#include "los_event_sid.h"   /* LosEventCB: must precede boxes_res_conf.h */
#endif
#include "boxes_conf.h"
#include "boxes_res_conf.h"
#include "los_memory.h"
#include "los_debug.h"
#include "syscalls.h"
#if defined(LOSCFG_BOX) && defined(LOSCFG_BASE_CORE_SWTMR)
#include "los_swtmr_usr_pri.h"   /* BoxSwtmrInit */
#endif

/* Per-box resource tables. boxes_auto.cfg references every one of them, so
 * they stay here even though the demo no longer runs a test suite. The
 * functional box cases (task/sem/mux/queue/event/swtmr/tick/condvar/mem)
 * live in testsuites/sample/usr/box and run from the test.config build. */

LOS_TASK_STACK_ALIGN UINT8 g_boxaStack[LOS_BOXA_STACK_SIZE]
    __attribute__((section(".boxA.bss"), used));

LITE_OS_SEC_BOX_RESSPACE LosTaskCB     g_boxaTaskCB[LOSCFG_BOXA_TASK_LIMIT];
LITE_OS_SEC_BOX_RESSPACE LosTaskStack  g_boxaKerStack[LOSCFG_BOXA_TASK_LIMIT];
LITE_OS_SEC_BOX_RESSPACE UINTPTR       g_boxaRecycleStack[LOSCFG_BOXA_TASK_LIMIT];
LITE_OS_SEC_BOX_RESSPACE LosMuxCB      g_boxaMuxCB[LOSCFG_BOXA_MUX_LIMIT];
LITE_OS_SEC_BOX_RESSPACE EntityObj     g_boxaMuxEntity[LOSCFG_BOXA_MUX_LIMIT];
LITE_OS_SEC_BOX_RESSPACE LosQueueCB    g_boxaQueCB[LOSCFG_BOXA_QUEUE_LIMIT];
LITE_OS_SEC_BOX_RESSPACE EntityObj     g_boxaQueEntity[LOSCFG_BOXA_QUEUE_LIMIT];
LITE_OS_SEC_BOX_RESSPACE LosSemCB      g_boxaSemCB[LOSCFG_BOXA_SEM_LIMIT];
LITE_OS_SEC_BOX_RESSPACE EntityObj     g_boxaSemEntity[LOSCFG_BOXA_SEM_LIMIT];
LITE_OS_SEC_BOX_RESSPACE SIdObj        g_boxaSIdPool[LOSCFG_BOXA_SID_LIMIT];
/* This box's timer pool + deferred-callback ring. The
 * queue buffer holds SwtmrHandlerItem values (2 words each). */
LITE_OS_SEC_BOX_RESSPACE LosSwtmrCB  g_boxaSwtCB[LOSCFG_BOXA_SWT_LIMIT];
LITE_OS_SEC_BOX_RESSPACE UINTPTR     g_boxaSwtQueue[LOSCFG_BOXA_SWT_QUEUE_LEN * 2U];
LITE_OS_SEC_BOX_RESSPACE LosEventCB  g_boxaEvtCB[LOSCFG_BOXA_EVENT_LIMIT];
LITE_OS_SEC_BOX_RESSPACE EntityObj   g_boxaEvtEntity[LOSCFG_BOXA_EVENT_LIMIT];
#ifdef LOSCFG_BASE_IPC_CONDVAR
LITE_OS_SEC_BOX_RESSPACE LosCondVarCB g_boxaCondCB[LOSCFG_BOXA_COND_LIMIT];
LITE_OS_SEC_BOX_RESSPACE EntityObj   g_boxaCondEntity[LOSCFG_BOXA_COND_LIMIT];
#endif

#ifdef LOSCFG_SHELL
/* "shell" demo case, kept on request. Everything else the demo used to
 * exercise is covered by testsuites/sample/usr/box. */
STATIC __attribute__((unused)) UINT32 OsShellCmdTest(UINT32 argc, const CHAR **argv)
{
    PRINTK("OsShellCmdTest: boxA\n");
    return 0;
}
#endif

VOID boxAEntry(VOID)
{
    /* The box heap is brought up BY the entry task (user mode,
     * LOS_MemInit -> LOS_MemPoolInit veneer); a restart re-runs this and
     * re-registers the pool (OsBoxDestroy unlinked it via
     * OsBoxMulPoolHeadClear). */
    UINT32 ret = LOS_MemInit((VOID *)OS_BOXA_POOL_ADDR, (UINT32)BOXA_HEAP_SIZE);
    if (ret != LOS_OK) {
        LOS_PrintStr("LOS_MemInit init Failed!\n");
        return;
    }
#if defined(LOSCFG_BOX) && defined(LOSCFG_BASE_CORE_SWTMR)
    /* Bring up this box's swtmr task (the deferred-callback
     * consumer). Runs in box context so the task create routes into this
     * box's pools. */
    ret = BoxSwtmrInit(LOS_BOXA_ID, 1024);
    if (ret != LOS_OK) {
        LOS_PrintStr("BoxSwtmrInit Failed!\n");
    }
#endif
    /* Demo entry: init + heartbeat. The box suite runs only in the
     * LOSCFG_KERNEL_TEST build (testsuites/sample/usr). One line every 60s
     * at the low priority set in boxes_auto.cfg (.entryTaskPrio). */
    UINT32 ticks = 0;
    while (1) {
        if (++ticks >= 60) {            /* 60 x 1s poll = 60s */
            ticks = 0;
            LOS_PrintStr("Hello boxA!\n");
        }
        LOS_TaskDelay(1000);
    }
}
