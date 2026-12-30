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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <signal.h>
#include "host_slave.h"

/* Dump the scene on a segfault (a way to locate the intermittent crash seen in v4) */
#include <ucontext.h>
static void on_host_fatal(int sig, siginfo_t *si, void *uc)
{
    ucontext_t *u = uc;
    (void)sig;
    fprintf(stderr, "[host][FATAL] sig=%d addr=%p pc=0x%llx sp=0x%llx\n",
            sig, si->si_addr,
            (unsigned long long)u->uc_mcontext.pc,
            (unsigned long long)u->uc_mcontext.sp);
    _exit(99);
}

#define HOST_SOCK_PATH "/data/mcs_test.sock"
#define DEFAULT_FW     "/data/liteos-m.elf"

/* Test thread (single instance, mutually exclusive) */
static pthread_t g_test_tid;
static volatile int g_test_running;
static volatile int g_test_want_stop;

/* Killed-case safety net: the cleanup routine guarantees stop and delete on both the normal and the killed path */
static void test_thread_cleanup(void *arg)
{
    struct slave_ctx *s = arg;
    printf("[host] test thread cleanup: stop+delete slave\n");
    slave_stop_delete(s);
    g_test_running = 0;
}

struct test_arg {
    int type;                 /* 0 = slave-core case scheduling, 1 = E2e (C2) */
    char module[12];
    uint32_t index;           /* 0=all */
    int run_all;
    char fw[256];
};

static void *test_thread_fn(void *arg)
{
    struct test_arg *a = arg;
    struct slave_ctx *s;
    struct mcs_test_msg msg, rsp;
    int ret;

    s = slave_create_start(a->fw, 30);
    if (!s) {
        printf("[host] slave create/start failed\n");
        g_test_running = 0;
        free(a);
        return NULL;
    }
    pthread_cleanup_push(test_thread_cleanup, s);

    memset(&msg, 0, sizeof(msg));
    msg.cmd = a->run_all ? MCS_TEST_CMD_RUN_ALL :
              (a->index ? MCS_TEST_CMD_RUN_CASE : MCS_TEST_CMD_RUN_MODULE);
    snprintf(msg.module, sizeof(msg.module), "%s", a->module);
    msg.index = a->index;

    printf("[host] RUN cmd=%d module=%s index=%u -> slave\n", msg.cmd, msg.module, msg.index);
    ret = slave_cmd_wait_ack(s, &msg, 5000);
    if (ret != 0) {
        printf("[host] ACK fail/timeout: %d\n", ret);
        goto out;
    }
    printf("[host] ACK: status=%d\n", msg.status);

    /* Wait for DONE indefinitely (case duration varies); an external stop goes through the protocol STOP frame */
    ret = slave_wait_done(s, &rsp, -1);
    if (ret == 0) {
        printf("[host] DONE: total=%u failed=%u\n", rsp.total, rsp.failed);
    }
out:
    pthread_cleanup_pop(1);
    free(a);
    return NULL;
}

/* boot-only thread: returns as soon as the core is pulled up (the slave-core firmware runs its own batch; the end is detected by the serial Test End) */
static void *boot_thread_fn(void *arg)
{
    struct test_arg *a = arg;
    struct slave_ctx *s;

    s = slave_create_start(a->fw, 30);
    if (!s) {
        printf("[host] slave create/start failed\n");
        g_test_running = 0;
        free(a);
        return NULL;
    }
    printf("[host] slave core up; firmware batch self-running (form A)\n");
    /* Keep ctx without teardown: the slave core is running during the test; it is reclaimed on board reboot */
    sleep(86400);
    return NULL;
}

/* Passive service thread (moved here from mcs_test_server in stage C2) */
extern int host_passive_start(void); /* host_passive.c; a weak stub when absent */

__attribute__((weak)) int host_passive_start(void)
{
    printf("[host] passive service: stub (stage C2)\n");
    return 0;
}

static void reply(int fd, const char *fmt, ...)
{
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (fd >= 0) {
        (void)write(fd, buf, strlen(buf));
    }
    printf("[host] rsp: %s", buf);
}

static void handle_conn(int fd, const char *fw)
{
    char line[256];
    ssize_t n;
    char mod[16] = "";
    char arg2[32] = "";

    n = read(fd, line, sizeof(line) - 1);
    if (n <= 0) {
        return;
    }
    line[n] = '\0';
    line[strcspn(line, "\r\n")] = '\0';
    printf("[host] cmd: %s\n", line);

    if (strncmp(line, "status", 6) == 0) {
        reply(fd, "state=%s\n", g_test_running ? "RUNNING" : "IDLE");
        return;
    }
    if (strncmp(line, "stop", 4) == 0) {
        if (g_test_running) {
            g_test_want_stop = 1;
            reply(fd, "OK stop requested\n");
        } else {
            reply(fd, "OK idle\n");
        }
        return;
    }
    if (strncmp(line, "run ", 4) == 0) {
        struct test_arg *a;
        int cnt = sscanf(line + 4, "%15s %31s", mod, arg2);
        if (cnt < 1) {
            reply(fd, "ERR usage: run <module> <index|all> | run all\n");
            return;
        }
        if (g_test_running) {
            reply(fd, "ERR busy\n");
            return;
        }
        a = calloc(1, sizeof(*a));
        if (!a) {
            reply(fd, "ERR nomem\n");
            return;
        }
        snprintf(a->fw, sizeof(a->fw), "%s", fw);
        if (strcmp(mod, "all") == 0 && (cnt < 2 || arg2[0] == '\0')) {
            a->run_all = 1;
        } else {
            snprintf(a->module, sizeof(a->module), "%s", mod);
            if (cnt >= 2 && strcmp(arg2, "all") == 0) {
                a->index = 0;
            } else if (cnt >= 2) {
                a->index = (uint32_t)atoi(arg2);
            } else {
                a->index = 0;
            }
        }
        g_test_running = 1;
        g_test_want_stop = 0;
        if (pthread_create(&g_test_tid, NULL, test_thread_fn, a) != 0) {
            g_test_running = 0;
            free(a);
            reply(fd, "ERR thread\n");
            return;
        }
        pthread_detach(g_test_tid);
        reply(fd, "OK started\n");
        return;
    }
    reply(fd, "ERR unknown cmd\n");
}

int main(int argc, char **argv)
{
    const char *fw = DEFAULT_FW;
    const char *sock = HOST_SOCK_PATH;
    int srv, cli;
    struct sockaddr_un addr;
    int i;
    int boot_only = 0;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-f") == 0 && i + 1 < argc) {
            fw = argv[++i];
        } else if (strcmp(argv[i], "-s") == 0 && i + 1 < argc) {
            sock = argv[++i];
        } else if (strcmp(argv[i], "-boot") == 0) {
            boot_only = 1;
        }
    }
    setvbuf(stdout, NULL, _IOLBF, 0); /* line-buffered so that logs are live under nohup redirection */
    printf("[host] mcs host_server start: fw=%s sock=%s\n", fw, sock);

    host_passive_start();

    unlink(sock);
    srv = socket(AF_UNIX, SOCK_STREAM, 0);
    if (srv < 0) {
        perror("socket");
        return 1;
    }
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", sock);
    if (bind(srv, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        perror("bind");
        return 1;
    }
    if (listen(srv, 4) != 0) {
        perror("listen");
        return 1;
    }
    printf("[host] listening on %s\n", sock);

    if (boot_only) {
        struct test_arg *a = calloc(1, sizeof(*a));

        if (!a) {
            return 1;
        }
        snprintf(a->fw, sizeof(a->fw), "%s", fw);
        a->type = 2;
        printf("[host] boot-only: pulling slave core, firmware self-tests...\n");
        g_test_running = 1;
        if (pthread_create(&g_test_tid, NULL, boot_thread_fn, a) != 0) {
            g_test_running = 0;
            return 1;
        }
        pthread_detach(g_test_tid);
    }

    signal(SIGPIPE, SIG_IGN);
    {
        struct sigaction sa;
        memset(&sa, 0, sizeof(sa));
        sa.sa_sigaction = on_host_fatal;
        sa.sa_flags = SA_SIGINFO;
        sigaction(SIGSEGV, &sa, NULL);
        sigaction(SIGABRT, &sa, NULL);
        sigaction(SIGBUS, &sa, NULL); /* a write crash in the umt mmap is SIGBUS (signal 7);
                                         no post-mortem was printed, so add a hook */
    }
    for (;;) {
        cli = accept(srv, NULL, NULL);
        if (cli < 0) {
            perror("accept (ignored)");
            sleep(1); /* a signal inside the mica library may interrupt accept: do not exit, keep the service resident */
            continue;
        }
        handle_conn(cli, fw);
        close(cli);
    }
    /* not reached */
}
