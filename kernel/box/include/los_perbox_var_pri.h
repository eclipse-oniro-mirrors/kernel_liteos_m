#ifndef LOS_PERBOX_VAR_PRI_H
#define LOS_PERBOX_VAR_PRI_H

#include "los_typedef.h"
#if defined(LOSCFG_BOX) && defined(LOSCFG_POSIX_THREAD_API)
#include "../../../lib/posix/src/box/pthread/pprivate.h"
#endif
#ifdef LOSCFG_LIB_LIBC
#include "time.h"
#endif

#ifdef __cplusplus
extern "C" {
#endif

#ifdef LOSCFG_LIB_LIBC
typedef struct PerboxPrngSeed_S {
    UINT64 randSeed;
} PerboxPrngSeed;
typedef struct perboxTime_S{
    CHAR returnString[35];
    CHAR asctimeBuf[26];
    struct tm returnDate;
    struct tm localtm;
    struct tm gmtm;
} PerboxTime;
#endif

typedef void (*PthreadKeysFunc)(void *);
typedef void (*pthread_keys_func)(void *);
typedef struct PerboxPthreadKey_S {
    pthread_mutex_t keyLock;
    pthread_key_t nextKey;
    PthreadKeysFunc keys[PTHREAD_KEYS_MAX];
} PerboxPthreadKey, perbox_pthread_key;

typedef struct PerboxPthreadData_S {
    UINT16 pthreadNameNumber;
    pthread_mutex_t pthreadsDataMutex;
    _pthread_data *pthreadData;
} PerboxPthreadData;

typedef struct PerboxData_S {
    UINT16 boxId;
    PerboxPthreadData *pthreadDataCb;
    PerboxPthreadKey *pthreadKey;
#ifdef LOSCFG_LIB_LIBC
    PerboxPrngSeed *prngSeed;
    CHAR *strtokPtr;
    PerboxTime *timeData;
#endif
} PerboxData, perbox_data;

extern UINTPTR g_curPerBoxData;

STATIC INLINE UINTPTR OsPerboxDataAddrGet(UINT32 taskId)
{
    UINT32 boxId = 0;
    const PerboxData *perboxData = (PerboxData *)g_curPerBoxData;
    if ((perboxData == NULL) || (boxId != (UINT32)perboxData->boxId)) {
        return 0;
    }
    return g_curPerBoxData;
}

#define PERBOX_STR(x) #x

#define PERBOX_GLOBAL_VAR_ALIAS_DEFINE(name) \
    asm(".global " PERBOX_STR(name##Alias)); \
    asm(PERBOX_STR(name##Alias) " = " PERBOX_STR(name))

#ifdef __cplusplus
}
#endif

#endif
