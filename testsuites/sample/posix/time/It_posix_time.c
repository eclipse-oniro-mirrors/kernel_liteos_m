#include "It_posix_time.h"

VOID ItSuitePosixTime(void)
{
    dprintf("*********** Begin sample posix time test ************\n");
    ItPosixTime001();
    ItPosixTime002();
    ItPosixTime003();
    ItPosixTime004();
    ItPosixTime005();
    ItPosixTime006();
    ItPosixTime007();
    ItPosixTime008();
    ItPosixTime009();
    ItPosixTime010();
    ItPosixTime011();
    ItPosixTime012();
    ItPosixTime013();
    ItPosixTime014();
    ItPosixTime015();
    ItPosixTime016();
    ItPosixTime017();
    ItPosixTime018();
    ItPosixTime019();
    ItPosixTime020();
    ItPosixTime021();
    ItPosixTime022();
    ItPosixTime023();
    ItPosixTime024();
    ItPosixTime025();
    ItPosixTime026();
    ItPosixTime027();
    ItPosixTime028();
    ItPosixTime029();
    ItPosixTime030();
    ItPosixTime031();
    ItPosixTime032();
    ItPosixTime033();
    ItPosixTime034();
    ItPosixTime035();
    ItPosixTime036();
    ItPosixTime037();
    ItPosixTime038();
    ItPosixTime039();
#if defined(POSIX_BUG_28_TIMER_GET_NOVALID) && POSIX_BUG_28_TIMER_GET_NOVALID == 1
    /* BUG 宏见 bug_isolate.h: 修复前隔离(不注册不执行), 修复后置 1 恢复 */
    ItPosixTime040();
#endif
    ItPosixTime041();
    ItPosixTime042();
    ItPosixTime043();
    ItPosixTime044();
    ItPosixTime045();
    ItPosixTime046();
    ItPosixTime047();
    ItPosixTime048();
}
