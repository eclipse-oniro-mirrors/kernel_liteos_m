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

#include <poll.h>
#include <sys/select.h>
#include <sys/time.h>
#include <errno.h>
#include <limits.h>
#include <string.h>
#include "poll_impl.h"
#include "los_memory.h"

int select(int nfds, fd_set *readfds, fd_set *writefds, fd_set *exceptfds,
           struct timeval *timeout)
{
    struct pollfd *pollset = NULL;
    int fd;
    int npfds;
    int msec;
    int ndx;
    int ret;

    if ((nfds < 0) || (nfds > FD_SETSIZE)) {
        errno = EINVAL;
        return -1;
    }

    for (fd = 0, npfds = 0; fd < nfds; fd++) {
        if (((readfds != NULL) && FD_ISSET(fd, readfds)) ||
            ((writefds != NULL) && FD_ISSET(fd, writefds)) ||
            ((exceptfds != NULL) && FD_ISSET(fd, exceptfds))) {
            npfds++;
        }
    }

    if (timeout != NULL) {
        if ((timeout->tv_sec < 0) || (timeout->tv_usec < 0)) {
            errno = EINVAL;
            return -1;
        }
        long long msec64 = (long long)timeout->tv_sec * 1000 + timeout->tv_usec / 1000;
        msec = (msec64 > INT_MAX) ? INT_MAX : (int)msec64;
    } else {
        msec = -1;
    }

    if (npfds > 0) {
        pollset = (struct pollfd *)LOS_MemAlloc(OS_SYS_MEM_ADDR,
                                               (UINT32)npfds * sizeof(struct pollfd));
        if (pollset == NULL) {
            errno = ENOMEM;
            return -1;
        }
        (void)memset(pollset, 0, (size_t)npfds * sizeof(struct pollfd));
    }

    for (fd = 0, ndx = 0; fd < nfds; fd++) {
        int incr = 0;

        if ((readfds != NULL) && FD_ISSET(fd, readfds)) {
            pollset[ndx].fd = fd;
            pollset[ndx].events |= POLLIN;
            incr = 1;
        }

        if ((writefds != NULL) && FD_ISSET(fd, writefds)) {
            pollset[ndx].fd = fd;
            pollset[ndx].events |= POLLOUT;
            incr = 1;
        }

        if ((exceptfds != NULL) && FD_ISSET(fd, exceptfds)) {
            pollset[ndx].fd = fd;
            incr = 1;
        }

        ndx += incr;
    }

    ret = poll(pollset, (nfds_t)npfds, msec);

    if (readfds != NULL) {
        (void)memset(readfds, 0, sizeof(fd_set));
    }
    if (writefds != NULL) {
        (void)memset(writefds, 0, sizeof(fd_set));
    }
    if (exceptfds != NULL) {
        (void)memset(exceptfds, 0, sizeof(fd_set));
    }

    if (ret > 0) {
        ret = 0;
        for (ndx = 0; ndx < npfds; ndx++) {
            if ((readfds != NULL) && ((pollset[ndx].revents & (POLLIN | POLLHUP)) != 0)) {
                FD_SET(pollset[ndx].fd, readfds);
                ret++;
            }
            if ((writefds != NULL) && ((pollset[ndx].revents & (POLLOUT | POLLHUP)) != 0)) {
                FD_SET(pollset[ndx].fd, writefds);
                ret++;
            }
            if ((exceptfds != NULL) && ((pollset[ndx].revents & POLLERR) != 0)) {
                FD_SET(pollset[ndx].fd, exceptfds);
                ret++;
            }
        }
    }

    if (pollset != NULL) {
        (void)LOS_MemFree(OS_SYS_MEM_ADDR, pollset);
    }
    return ret;
}
