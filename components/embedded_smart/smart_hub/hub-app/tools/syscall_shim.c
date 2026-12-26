// 让指定的系统调用返回"不支持"，通过 LD_PRELOAD 加载到 Agent 进程。
//
// 背景：应用进程受系统的"系统调用允许名单"约束，名单之外的调用会直接终止进程。
// Node 内置的事件库初始化时，会经函数库的 syscall() 函数探测 io_uring（编号 425），
// 而它不在名单内。这里让这次探测得到"不支持"（ENOSYS）的结果，事件库就会改用常规方式工作。
//
// 只接管明确列出的编号，其余调用原样转交给函数库。
// 编译（OpenHarmony SDK 自带编译器，不链接任何函数库）：
//   clang --target=aarch64-linux-ohos -O2 -shared -fPIC -nostdlib -o libsyscall_shim.so syscall_shim.c
#include <stdarg.h>

// 这两个函数由 Agent 进程自带的函数库（glibc）提供，加载时自动解析
extern void *dlsym(void *handle, const char *symbol);
extern int *__errno_location(void);

#define RTLD_NEXT ((void *)-1)
#define ENOSYS 38

typedef long (*real_syscall_fn)(long number, ...);

static real_syscall_fn g_real_syscall;

// 需要返回"不支持"的系统调用编号（arm64）
static const long g_unsupported[] = {
    425,  // io_uring_setup
};

static int is_unsupported(long number) {
    for (unsigned long i = 0; i < sizeof(g_unsupported) / sizeof(g_unsupported[0]); i++) {
        if (g_unsupported[i] == number) {
            return 1;
        }
    }
    return 0;
}

long syscall(long number, ...) {
    // 调用方最多传递 6 个参数；多读出的部分只是寄存器里的无关内容，转交后会被内核忽略
    va_list args;
    long values[6];
    va_start(args, number);
    for (int i = 0; i < 6; i++) {
        values[i] = va_arg(args, long);
    }
    va_end(args);

    if (is_unsupported(number)) {
        *__errno_location() = ENOSYS;
        return -1;
    }
    if (g_real_syscall == 0) {
        g_real_syscall = (real_syscall_fn)dlsym(RTLD_NEXT, "syscall");
    }
    if (g_real_syscall == 0) {
        *__errno_location() = ENOSYS;
        return -1;
    }
    return g_real_syscall(number, values[0], values[1], values[2], values[3], values[4], values[5]);
}
