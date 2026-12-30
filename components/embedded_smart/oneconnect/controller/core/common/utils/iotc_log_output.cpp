/*
 * Copyright (c) 2026 OneConnect Project Contributors
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/*
 * 日志输出端（移植新增，见 docs/porting-notes.md）：
 * 上游的 IOTC_LOG* 宏走 hilog；这里提供等价的输出实现，格式串中的
 * %{public}/%{private} 标记在运行期剥掉，再按 printf 风格格式化，
 * 输出到可替换的输出函数（默认 stderr）。
 */

#include "iotc_log.h"

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

namespace OHOS {
namespace IotcManagement {
namespace {

std::atomic<bool> g_logEnabled {true};
std::atomic<int> g_logLevel {IOTC_LOG_LEVEL_INFO};
std::mutex g_outputMutex;
std::function<void(int level, const std::string& line)> g_output;

constexpr size_t MAX_LOG_LENGTH = 4096;

char LevelToChar(int level)
{
    switch (level) {
        case IOTC_LOG_LEVEL_DEBUG:
            return 'D';
        case IOTC_LOG_LEVEL_INFO:
            return 'I';
        case IOTC_LOG_LEVEL_WARN:
            return 'W';
        case IOTC_LOG_LEVEL_ERROR:
            return 'E';
        case IOTC_LOG_LEVEL_FATAL:
            return 'F';
        default:
            return '?';
    }
}

/*
 * hilog 的 %{public}s / %{private}d 等隐私标记不属于 printf 语法，
 * 输出前剥掉标记，只留 %s、%d 等标准转换符。
 */
std::string StripHilogPrivacyMarks(const char* fmt)
{
    std::string result;
    if (fmt == nullptr) {
        return result;
    }
    result.reserve(std::strlen(fmt));
    const char* cursor = fmt;
    while (*cursor != '\0') {
        if (cursor[0] == '%' && cursor[1] == '{') {
            const char* end = std::strchr(cursor + 2, '}');
            if (end != nullptr && end[1] != '\0') {
                /* hilog 的写法是 %{public}s，等价于 printf 的 %s：
                 * 保留 '%'，去掉 '{public}'/'{private}' 标记段。 */
                result.push_back('%');
                cursor = end + 1;
                continue;
            }
        }
        result.push_back(*cursor);
        ++cursor;
    }
    return result;
}

void WriteToStderr(int level, const std::string& line)
{
    (void)fprintf(stderr, "%c/%s: %s\n", LevelToChar(level), IOTC_LOG_TAG, line.c_str());
}

} // namespace

void IotcLogSetEnabled(bool enabled)
{
    g_logEnabled.store(enabled);
}

bool IotcLogIsEnabled()
{
    return g_logEnabled.load();
}

void IotcLogSetLevel(int level)
{
    if (level < IOTC_LOG_LEVEL_DEBUG || level > IOTC_LOG_LEVEL_NONE) {
        return;
    }
    g_logLevel.store(level);
}

int IotcLogGetLevel()
{
    return g_logLevel.load();
}

void IotcLogSetOutput(std::function<void(int level, const std::string& line)> output)
{
    std::lock_guard<std::mutex> lock(g_outputMutex);
    g_output = std::move(output);
}

void IotcLogOutput(int level, const char* func, const char* fmt, ...)
{
    if (!g_logEnabled.load()) {
        return;
    }
    int currentLevel = g_logLevel.load();
    if (currentLevel >= IOTC_LOG_LEVEL_NONE || level < currentLevel) {
        return;
    }

    std::string plainFmt = StripHilogPrivacyMarks(fmt);
    std::vector<char> buffer(MAX_LOG_LENGTH);
    va_list args;
    va_start(args, fmt);
    int written = vsnprintf(buffer.data(), buffer.size(), plainFmt.c_str(), args);
    va_end(args);
    if (written < 0) {
        return;
    }

    // 与上游 hilog 格本一致："[标签][函数名]:消息"，前面加上级别字符。
    std::string line = "[";
    line += IOTC_LOG_TAG;
    line += "][";
    line += (func != nullptr) ? func : "";
    line += "]:";
    if (written > 0) {
        // vsnprintf 返回的是"本应写入"的长度：消息超长被截断时，written 会大于
        // 缓冲区里的实际字符数（buffer.size() - 1），append 前必须钳住，否则
        // 会越过缓冲区读堆内存（ASAN 下复现为 heap-buffer-overflow）。
        size_t count = static_cast<size_t>(written);
        if (count > buffer.size() - 1) {
            count = buffer.size() - 1;
        }
        line.append(buffer.data(), count);
    }

    std::lock_guard<std::mutex> lock(g_outputMutex);
    if (g_output) {
        g_output(level, line);
    } else {
        WriteToStderr(level, line);
    }
}

} // namespace IotcManagement
} // namespace OHOS
