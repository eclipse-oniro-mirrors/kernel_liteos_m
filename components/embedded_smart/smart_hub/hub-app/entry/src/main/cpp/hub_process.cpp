// 家庭中枢应用的原生能力补充。
//
// ArkTS 负责界面和接口转发，但它没有两种承载 Agent 所必需的能力：
// 修改文件权限、启动外部进程。解压出来的 Node 需要可执行位，
// Agent 运行时需要作为子进程启动并在退出后被回收。
// 本文件只提供与这两件事直接相关的四个函数，不含任何业务逻辑。

#include <napi/native_api.h>

#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include <fcntl.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

namespace {

std::string GetString(napi_env env, napi_value value) {
    size_t len = 0;
    if (napi_get_value_string_utf8(env, value, nullptr, 0, &len) != napi_ok) {
        return std::string();
    }
    std::string s(len, '\0');
    napi_get_value_string_utf8(env, value, s.data(), len + 1, &len);
    return s;
}

std::vector<std::string> GetStringArray(napi_env env, napi_value value) {
    std::vector<std::string> out;
    uint32_t len = 0;
    if (napi_get_array_length(env, value, &len) != napi_ok) {
        return out;
    }
    for (uint32_t i = 0; i < len; i++) {
        napi_value item;
        napi_get_element(env, value, i, &item);
        out.push_back(GetString(env, item));
    }
    return out;
}

napi_value MakeBool(napi_env env, bool value) {
    napi_value out;
    napi_get_boolean(env, value, &out);
    return out;
}

napi_value MakeInt(napi_env env, int32_t value) {
    napi_value out;
    napi_create_int32(env, value, &out);
    return out;
}

int32_t GetInt32(napi_env env, napi_value value) {
    int32_t out = 0;
    napi_get_value_int32(env, value, &out);
    return out;
}

// 最近一个被回收的子进程及其结束状态，供上层在进程退出后查询原因
pid_t g_exitedPid = -1;
int g_exitedStatus = 0;

// 进程是否已结束。它若是本进程的子进程就顺带回收，避免留下僵尸进程；
// 若不是子进程（例如应用重启前留下的旧进程），用信号探测。
bool HasExited(pid_t pid) {
    int status = 0;
    const pid_t result = waitpid(pid, &status, WNOHANG);
    if (result == 0) {
        return false;
    }
    if (result == pid) {
        g_exitedPid = pid;
        g_exitedStatus = status;
        return true;
    }
    return kill(pid, 0) != 0;
}

// chmodPath(path, mode) -> 是否成功
napi_value ChmodPath(napi_env env, napi_callback_info info) {
    size_t argc = 2;
    napi_value args[2];
    napi_get_cb_info(env, info, &argc, args, nullptr, nullptr);
    bool ok = false;
    if (argc >= 2) {
        const std::string path = GetString(env, args[0]);
        const int32_t mode = GetInt32(env, args[1]);
        if (!path.empty()) {
            ok = chmod(path.c_str(), static_cast<mode_t>(mode)) == 0;
        }
    }
    return MakeBool(env, ok);
}

// startProcess(path, argv[], cwd, env[], logFile) -> 进程号，-1 表示启动失败
// 子进程脱离当前进程组，标准输入接 /dev/null，标准输出和错误写入 logFile，最后执行 path。
// 传入的 argv 不含 argv[0]，本函数用 path 补上。
napi_value StartProcess(napi_env env, napi_callback_info info) {
    size_t argc = 5;
    napi_value args[5];
    napi_get_cb_info(env, info, &argc, args, nullptr, nullptr);
    if (argc < 5) {
        return MakeInt(env, -1);
    }
    const std::string path = GetString(env, args[0]);
    std::vector<std::string> argStore = GetStringArray(env, args[1]);
    const std::string cwd = GetString(env, args[2]);
    std::vector<std::string> envStore = GetStringArray(env, args[3]);
    const std::string logFile = GetString(env, args[4]);
    if (path.empty()) {
        return MakeInt(env, -1);
    }

    // 指针数组必须在 fork 之前准备好：fork 之后子进程里只能调用异步信号安全的函数
    std::vector<char *> argv;
    argv.push_back(const_cast<char *>(path.c_str()));
    for (auto &item : argStore) {
        argv.push_back(const_cast<char *>(item.c_str()));
    }
    argv.push_back(nullptr);
    std::vector<char *> envp;
    for (auto &item : envStore) {
        envp.push_back(const_cast<char *>(item.c_str()));
    }
    envp.push_back(nullptr);

    const pid_t pid = fork();
    if (pid == 0) {
        setsid();
        const int nullFd = open("/dev/null", O_RDONLY);
        if (nullFd >= 0) {
            dup2(nullFd, STDIN_FILENO);
            close(nullFd);
        }
        const int logFd = open(logFile.c_str(), O_CREAT | O_WRONLY | O_APPEND | O_CLOEXEC, 0644);
        if (logFd >= 0) {
            dup2(logFd, STDOUT_FILENO);
            dup2(logFd, STDERR_FILENO);
            close(logFd);
        }
        if (!cwd.empty()) {
            chdir(cwd.c_str());
        }
        execve(path.c_str(), argv.data(), envp.data());
        // 走到这里说明新程序没有启动成功，把原因写进日志再退出
        char line[160];
        const int length = snprintf(line, sizeof(line), "execve failed, errno=%d (%s)\n", errno, strerror(errno));
        if (length > 0) {
            write(STDERR_FILENO, line, static_cast<size_t>(length));
        }
        _exit(127);
    }
    return MakeInt(env, pid > 0 ? static_cast<int32_t>(pid) : -1);
}

// stopProcess(pid) -> 进程是否已结束。先请求正常退出，超过 1 秒再强制结束。
napi_value StopProcess(napi_env env, napi_callback_info info) {
    size_t argc = 1;
    napi_value args[1];
    napi_get_cb_info(env, info, &argc, args, nullptr, nullptr);
    const int32_t value = argc >= 1 ? GetInt32(env, args[0]) : -1;
    if (value <= 0) {
        return MakeBool(env, true);
    }
    const pid_t pid = static_cast<pid_t>(value);
    if (!HasExited(pid)) {
        kill(pid, SIGTERM);
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(1);
        while (!HasExited(pid) && std::chrono::steady_clock::now() < deadline) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        if (!HasExited(pid)) {
            kill(pid, SIGKILL);
            while (!HasExited(pid)) {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
        }
    }
    return MakeBool(env, true);
}

// getExitStatus(pid) -> 已退出子进程的结束状态：-1 表示未知；正数是退出码；负数表示被信号终止，绝对值为信号编号
napi_value GetExitStatus(napi_env env, napi_callback_info info) {
    size_t argc = 1;
    napi_value args[1];
    napi_get_cb_info(env, info, &argc, args, nullptr, nullptr);
    const int32_t value = argc >= 1 ? GetInt32(env, args[0]) : -1;
    int32_t status = -1;
    if (value > 0 && g_exitedPid == static_cast<pid_t>(value)) {
        status = WIFSIGNALED(g_exitedStatus) ? -WTERMSIG(g_exitedStatus) : WEXITSTATUS(g_exitedStatus);
    }
    return MakeInt(env, status);
}

// isProcessAlive(pid) -> 进程是否仍在运行
napi_value IsProcessAlive(napi_env env, napi_callback_info info) {
    size_t argc = 1;
    napi_value args[1];
    napi_get_cb_info(env, info, &argc, args, nullptr, nullptr);
    const int32_t value = argc >= 1 ? GetInt32(env, args[0]) : -1;
    return MakeBool(env, value > 0 && !HasExited(static_cast<pid_t>(value)));
}

napi_value Init(napi_env env, napi_value exports) {
    napi_property_descriptor desc[] = {
        {"chmodPath", nullptr, ChmodPath, nullptr, nullptr, nullptr, napi_default, nullptr},
        {"startProcess", nullptr, StartProcess, nullptr, nullptr, nullptr, napi_default, nullptr},
        {"stopProcess", nullptr, StopProcess, nullptr, nullptr, nullptr, napi_default, nullptr},
        {"getExitStatus", nullptr, GetExitStatus, nullptr, nullptr, nullptr, napi_default, nullptr},
        {"isProcessAlive", nullptr, IsProcessAlive, nullptr, nullptr, nullptr, napi_default, nullptr},
    };
    napi_define_properties(env, exports, sizeof(desc) / sizeof(desc[0]), desc);
    return exports;
}

napi_module g_module = {
    .nm_version = 1,
    .nm_flags = 0,
    .nm_filename = nullptr,
    .nm_register_func = Init,
    .nm_modname = "hub_process",
    .nm_priv = nullptr,
    .reserved = {0},
};
}  // namespace

extern "C" __attribute__((constructor)) void RegisterModule(void) {
    signal(SIGPIPE, SIG_IGN);
    napi_module_register(&g_module);
}
