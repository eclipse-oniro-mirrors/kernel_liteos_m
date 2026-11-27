#include <stdarg.h>
#include <stdio.h>
#include <errno.h>
#include <string.h>
#include "securec.h"
#include "uart.h"
#include "los_debug.h"
#include "los_interrupt.h"

static void dputs(char const *s, INT32 (*pFputc)(INT32 c, VOID *cookie), void *cookie)
{
    unsigned int intSave;

    intSave = LOS_IntLock();
    while (*s) {
        pFputc(*s++, cookie);
    }
    LOS_IntRestore(intSave);
}

int printf(char const  *fmt, ...)
{
#define BUFSIZE  256
    char buf[BUFSIZE] = { 0 };
    va_list ap;
    va_start(ap, fmt);
    int len = vsnprintf_s(buf, sizeof(buf), BUFSIZE - 1, fmt, ap);
    va_end(ap);
    if (len > 0) {
        dputs(buf, UartPutc, 0);
    } else {
        dputs("printf error!\n", UartPutc, 0);
    }
    return len;
}

/* Lightweight perror. musl's copy goes through stderr's FILE and its
 * statically initialised pthread mutex, which the BOX build cannot resolve
 * (fault inside OsMuxPendForPosix), so this replacement keeps libmusl's
 * perror.o / stderr.o out of the image and writes to the same UART channel
 * as PRINTK. stderr redirection is not supported by design. */
void perror(char const *msg)
{
    int errNum = errno;                 /* save first: later calls may clobber it */
    char const *errStr = strerror(errNum);

    if ((msg != NULL) && (msg[0] != '\0')) {
        PRINTK("%s: %s\n", msg, errStr);
    } else {
        PRINTK("%s\n", errStr);
    }
}
