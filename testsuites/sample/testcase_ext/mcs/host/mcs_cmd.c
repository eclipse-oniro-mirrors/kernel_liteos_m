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

/*
 * mcs_cmd.c - small client tool for mcs tests.
 * Usage (on the board): mcs_cmd <command...>, for example:
 *   mcs_cmd run np 1 / mcs_cmd run np all / mcs_cmd run all
 *   mcs_cmd status / mcs_cmd stop
 * Connects to the AF_UNIX socket of host_server, sends one line, reads one reply line and exits.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>

#define HOST_SOCK_PATH "/data/mcs_test.sock"

int main(int argc, char **argv)
{
    int fd, i;
    struct sockaddr_un addr;
    char buf[512];
    ssize_t n;
    size_t len = 0;

    if (argc < 2) {
        fprintf(stderr, "usage: mcs_cmd <run|status|stop> [args...]\n");
        return 2;
    }
    buf[0] = '\0';
    for (i = 1; i < argc; i++) {
        int w = snprintf(buf + len, sizeof(buf) - len - 1, "%s%s",
                         i > 1 ? " " : "", argv[i]);
        if (w <= 0 || (size_t)w >= sizeof(buf) - len - 1) {
            break;
        }
        len += (size_t)w;
    }

    fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) {
        perror("socket");
        return 1;
    }
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", HOST_SOCK_PATH);
    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        perror("connect " HOST_SOCK_PATH);
        close(fd);
        return 1;
    }
    if (write(fd, buf, len) != (ssize_t)len) {
        perror("write");
        close(fd);
        return 1;
    }
    shutdown(fd, SHUT_WR);
    n = read(fd, buf, sizeof(buf) - 1);
    if (n > 0) {
        buf[n] = '\0';
        printf("%s", buf);
    }
    close(fd);
    return 0;
}
