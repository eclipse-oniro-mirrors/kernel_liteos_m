#ifndef _HWLITEOS_POSIX_PPRIVATE_H_
#define _HWLITEOS_POSIX_PPRIVATE_H_

#include "pthread.h"
#include "limits.h"
#include "sys/types.h"
#include "los_sem_pri.h"
#include "los_task_pri.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ERROR    (-1)
#define PTHREAD_DATA_NAME_MAX  20

typedef struct _pthread_data_tag {
    pthread_attr_t      attr;
    pthread_t           id;
    LosTaskCB           *task;
    CHAR                name[PTHREAD_DATA_NAME_MAX];
    UINT8               cancelstate;
    volatile UINT8      canceltype;
    volatile UINT8      canceled;
    UINT8 tsd_used : 1;
    struct pthread_cleanup_buffer *cancelbuf;
    UINT32              freestack;
    UINT32              stackmem;
    VOID                **thread_data;
    VOID                *tsd[PTHREAD_KEYS_MAX];
#ifdef LOSCFG_BOX
    INT32               threadErrno;
#endif
#if defined(LOSCFG_COMPAT_POSIX) && defined(LOSCFG_COMPAT_POSIX_THREAD_LOCAL)
    locale_t locale;
#endif
} _pthread_data;

#define PTHREAD_CANCEL_STATE_INIT   0
#define PTHREAD_CANCEL_STATE_PEND   1

extern _pthread_data *pthread_get_self_data(void);
#define __pthread_self()    pthread_get_self_data();

#define USER_THREAD_PRIORITY_LOWEST      LOS_TASK_PRIORITY_LOWEST
#define USER_THREAD_PRIORITY_HIGHEST     LOS_TASK_PRIORITY_HIGHEST

#ifdef __cplusplus
}
#endif

#endif

