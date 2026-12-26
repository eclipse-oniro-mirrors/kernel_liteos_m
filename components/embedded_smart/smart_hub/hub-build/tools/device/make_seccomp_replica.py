"""生成"系统调用规则复现器"的源码：在调试终端里复现应用进程受到的系统调用过滤规则。

背景：板子上的应用进程带有一份系统调用允许名单，名单之外的调用会以 SIGSYS 终止进程。
在调试终端（root）里没有这层规则，所以"终端里能跑、应用里跑不起来"。这个小程序先给自己
装上同样的规则，再启动指定程序，用来在终端里快速试验某个运行时能否在应用内运行。

规则来源：app-seccomp-blocked.json（在应用内逐个尝试系统调用测得的被拦截编号）。

用法：make_seccomp_replica.py <app-seccomp-blocked.json> <输出 .c 文件>
编译（用 OpenHarmony SDK 自带的编译器）：
  clang --target=aarch64-linux-ohos -O2 -o seccomp_replica seccomp_replica.c
板上用法：
  seccomp_replica <程序> [参数...]          按应用内规则运行，遇到被拦截的调用时进程被终止
  seccomp_replica --trace <程序> [参数...]  每次遇到被拦截的调用都报告"编号 + 发出它的程序库"，
                                           并让该调用返回"不支持"后继续运行，结束时给出汇总
"""
import json
import sys

record = json.load(open(sys.argv[1], encoding='utf-8'))
low, high = record['scanned_range']
blocked = set(record['blocked']) | set(record['not_tested'])
allowed = [nr for nr in range(low, high + 1) if nr not in blocked]

body = []
for nr in allowed:
    # 编号等于 nr 就跳过下一条（放行），否则执行下一条（继续判断）
    body.append('    BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, %d, 0, 1),' % nr)
    body.append('    BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ALLOW),')

TEMPLATE = r'''// 由 make_seccomp_replica.py 生成，不要直接修改。
// 复现板子上应用进程的系统调用过滤规则（允许名单），用于在调试终端里试验运行时。
// SDK 自带的头文件里残留了内核专用的标记，这里把它定义成空
#ifndef __user
#define __user
#endif
#include <stddef.h>
#include <elf.h>
#include <linux/audit.h>
#include <linux/filter.h>
#include <linux/seccomp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/ptrace.h>
#include <sys/syscall.h>
#include <sys/uio.h>
#include <sys/wait.h>
#include <unistd.h>

static struct sock_filter g_filter[] = {
    // 只接受 arm64 的调用编号
    BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(struct seccomp_data, arch)),
    BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, AUDIT_ARCH_AARCH64, 1, 0),
    BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_TRAP),
    BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(struct seccomp_data, nr)),
__FILTER_BODY__
    // 不在允许名单上的调用：以 SIGSYS 终止，与应用内观察到的现象一致
    BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_TRAP),
};

static void install_filter(void) {
    struct sock_fprog program;
    program.len = sizeof(g_filter) / sizeof(g_filter[0]);
    program.filter = g_filter;
    if (prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) != 0) {
        perror("prctl");
        exit(2);
    }
    if (syscall(__NR_seccomp, SECCOMP_SET_MODE_FILTER, 0, &program) != 0) {
        perror("seccomp");
        exit(2);
    }
}

// arm64 用户态寄存器布局（与系统头文件中的 user_pt_regs 相同）
struct arm64_regs {
    unsigned long long x[31];
    unsigned long long sp;
    unsigned long long pc;
    unsigned long long pstate;
};

// 最多记录多少种不同的"被拦截的调用"
#define MAX_SEEN 256
struct seen {
    long long number;
    char where[256];
    int count;
};
static struct seen g_seen[MAX_SEEN];
static int g_seen_count = 0;

// 查找某个地址落在哪个文件映射里，结果写入 out（形如 "文件名+0x偏移"）
static void describe_address(pid_t pid, unsigned long long address, char *out, size_t size) {
    char path[64];
    snprintf(path, sizeof(path), "/proc/%d/maps", (int)pid);
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        snprintf(out, size, "地址 0x%llx（无法读取内存映射表）", address);
        return;
    }
    char line[1024];
    while (fgets(line, sizeof(line), file) != NULL) {
        unsigned long long start = 0;
        unsigned long long end = 0;
        char name[512];
        name[0] = '\0';
        const int fields = sscanf(line, "%llx-%llx %*s %*s %*s %*s %511[^\n]", &start, &end, name);
        if (fields >= 2 && address >= start && address < end) {
            if (fields >= 3 && name[0] != '\0') {
                const char *base = strrchr(name, '/');
                snprintf(out, size, "%s+0x%llx", base != NULL ? base + 1 : name, address - start);
            } else {
                snprintf(out, size, "匿名内存 0x%llx", address);
            }
            fclose(file);
            return;
        }
    }
    fclose(file);
    snprintf(out, size, "地址 0x%llx", address);
}

static void record(long long number, const char *where) {
    for (int i = 0; i < g_seen_count; i++) {
        if (g_seen[i].number == number && strcmp(g_seen[i].where, where) == 0) {
            g_seen[i].count++;
            return;
        }
    }
    if (g_seen_count >= MAX_SEEN) {
        return;
    }
    g_seen[g_seen_count].number = number;
    snprintf(g_seen[g_seen_count].where, sizeof(g_seen[g_seen_count].where), "%s", where);
    g_seen[g_seen_count].count = 1;
    g_seen_count++;
}

int main(int argc, char **argv) {
    int trace = 0;
    int index = 1;
    if (index < argc && strcmp(argv[index], "--trace") == 0) {
        trace = 1;
        index++;
    }
    if (index >= argc) {
        fprintf(stderr, "用法：seccomp_replica [--trace] <程序> [参数...]\n");
        return 2;
    }

    if (!trace) {
        install_filter();
        execv(argv[index], &argv[index]);
        perror("execv");
        return 127;
    }

    // 跟踪模式：子进程装上规则后运行目标程序；父进程在每次被拦截时读出调用编号和发出位置，
    // 然后不让 SIGSYS 传递下去，这个调用就会返回"不支持"，程序得以继续运行
    const pid_t child = fork();
    if (child == 0) {
        if (ptrace(PTRACE_TRACEME, 0, 0, 0) != 0) {
            perror("ptrace");
            _exit(127);
        }
        install_filter();
        execv(argv[index], &argv[index]);
        perror("execv");
        _exit(127);
    }
    int options_set = 0;
    int status = 0;
    while (1) {
        const pid_t stopped = waitpid(-1, &status, 0);
        if (stopped < 0) {
            break;
        }
        if (WIFEXITED(status) || WIFSIGNALED(status)) {
            if (stopped == child) {
                break;
            }
            continue;
        }
        if (!WIFSTOPPED(status)) {
            continue;
        }
        if (!options_set) {
            // 跟踪程序后来创建的所有线程，否则其他线程里的拦截不会被报告
            ptrace(PTRACE_SETOPTIONS, stopped, 0, (void *)(PTRACE_O_TRACECLONE | PTRACE_O_EXITKILL));
            options_set = 1;
        }
        const int signal_number = WSTOPSIG(status);
        int deliver = signal_number;
        if (signal_number == SIGTRAP || signal_number == SIGSTOP) {
            // 启动程序、创建线程时的例行停顿，不向程序传递
            deliver = 0;
        } else if ((signal_number == SIGTRAP) || signal_number == (SIGTRAP | 0x80)) {
            deliver = 0;
        }
        if (signal_number == SIGSYS) {
            siginfo_t info;
            memset(&info, 0, sizeof(info));
            long long number = -1;
            if (ptrace(PTRACE_GETSIGINFO, stopped, 0, &info) == 0) {
                number = (long long)info.si_syscall;
            }
            struct arm64_regs regs;
            memset(&regs, 0, sizeof(regs));
            struct iovec io;
            io.iov_base = &regs;
            io.iov_len = sizeof(regs);
            char where[256];
            if (ptrace(PTRACE_GETREGSET, stopped, (void *)NT_PRSTATUS, &io) == 0) {
                describe_address(stopped, regs.pc, where, sizeof(where));
            } else {
                snprintf(where, sizeof(where), "位置未知");
            }
            record(number, where);
            // 每种情况只打印一次，避免刷屏
            for (int i = 0; i < g_seen_count; i++) {
                if (g_seen[i].number == number && strcmp(g_seen[i].where, where) == 0 && g_seen[i].count == 1) {
                    fprintf(stderr, "[复现器] 被拦截的系统调用 %lld，来自 %s\n", number, where);
                }
            }
            // 不传递 SIGSYS：该调用返回"不支持"，程序继续运行
            deliver = 0;
        }
        if (ptrace(PTRACE_CONT, stopped, 0, deliver) != 0) {
            // 线程可能已经结束
            continue;
        }
    }

    if (WIFEXITED(status)) {
        fprintf(stderr, "[复现器] 程序结束，退出码 %d\n", WEXITSTATUS(status));
    } else if (WIFSIGNALED(status)) {
        fprintf(stderr, "[复现器] 程序被信号 %d 终止\n", WTERMSIG(status));
    }
    fprintf(stderr, "[复现器] 共遇到 %d 种被拦截的调用：\n", g_seen_count);
    for (int i = 0; i < g_seen_count; i++) {
        fprintf(stderr, "  编号 %lld，%d 次，来自 %s\n", g_seen[i].number, g_seen[i].count, g_seen[i].where);
    }
    return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
}
'''.replace('__FILTER_BODY__', '\n'.join(body))

with open(sys.argv[2], 'w', encoding='utf-8', newline='\n') as f:
    f.write(TEMPLATE)
print('allowed syscalls:', len(allowed), '| source:', sys.argv[2])
