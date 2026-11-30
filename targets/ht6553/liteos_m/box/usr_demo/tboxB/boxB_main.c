#include "stdio.h"
#if defined(LOSCFG_BOX) && (LOSCFG_BASE_IPC_EVENT == 1)
#include "los_event_sid.h"       /* LosEventCB (cfg externs below) */
#endif
#include "boxes_conf.h"
#include "boxes_res_conf.h"
#include "los_memory.h"
#include "los_debug.h"
#include "syscalls.h"
#if defined(LOSCFG_BOX) && defined(LOSCFG_BASE_CORE_SWTMR)
#include "los_swtmr_usr_pri.h"   /* LosSwtmrCB / BoxSwtmrInit wiring */
#endif

LOS_TASK_STACK_ALIGN UINT8 g_boxbStack[LOS_BOXB_STACK_SIZE]
    __attribute__((section(".boxB.bss"), used));

LITE_OS_SEC_BOX_RESSPACE LosTaskCB     g_boxbTaskCB[LOSCFG_BOXB_TASK_LIMIT];
LITE_OS_SEC_BOX_RESSPACE LosTaskStack  g_boxbKerStack[LOSCFG_BOXB_TASK_LIMIT];
LITE_OS_SEC_BOX_RESSPACE UINTPTR       g_boxbRecycleStack[LOSCFG_BOXB_TASK_LIMIT];
LITE_OS_SEC_BOX_RESSPACE LosMuxCB      g_boxbMuxCB[LOSCFG_BOXB_MUX_LIMIT];
LITE_OS_SEC_BOX_RESSPACE EntityObj     g_boxbMuxEntity[LOSCFG_BOXB_MUX_LIMIT];
LITE_OS_SEC_BOX_RESSPACE SIdObj        g_boxbSIdPool[LOSCFG_BOXB_SID_LIMIT];
#if defined(LOSCFG_BOX) && defined(LOSCFG_BASE_CORE_SWTMR)
/* This box's timer pool and deferred-callback ring. The ring buffer holds
 * SwtmrHandlerItem values, 2 words each. */
LITE_OS_SEC_BOX_RESSPACE LosSwtmrCB    g_boxbSwtCB[LOSCFG_BOXB_SWT_LIMIT];
LITE_OS_SEC_BOX_RESSPACE UINTPTR       g_boxbSwtQueue[LOSCFG_BOXB_SWT_QUEUE_LEN * 2U];

#endif /* LOSCFG_BOX && LOSCFG_BASE_CORE_SWTMR */

VOID boxBEntry(VOID)
{
    /* Box heap + this box's swtmr task are brought up by the entry task
     * (user mode; a restart re-runs this and re-registers the pool).
     * The demo then only heartbeat-prints: the timer/lifecycle suites are
     * not part of the default build any more, they live in the
     * LOSCFG_KERNEL_TEST build. */
    UINT32 ret = LOS_MemInit((VOID *)OS_BOXB_POOL_ADDR, (UINT32)BOXB_HEAP_SIZE);

    if (ret != LOS_OK) {
        LOS_PrintStr("LOS_MemInit init Failed!\n");
        return;
    }
#if defined(LOSCFG_BOX) && defined(LOSCFG_BASE_CORE_SWTMR)
    ret = BoxSwtmrInit(LOS_BOXB_ID, 1024);
    if (ret != LOS_OK) {
        PRINTK("boxB BoxSwtmrInit FAIL 0x%x\n", ret);
    }
#endif

    /* Steady state: one line every 60s at the low priority from boxes_auto.cfg. */
    UINT32 ticks = 0;
    while (1) {
        if (++ticks >= 60) {            /* 60 x 1s poll = 60s */
            ticks = 0;
            LOS_PrintStr("Hello boxB!\n");
        }
        LOS_TaskDelay(1000);
    }
}
