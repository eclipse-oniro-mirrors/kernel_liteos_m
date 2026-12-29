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
 * 协议日志开关的对外实现：把公共入口映射到移植日志输出端
 * （common/utils/iotc_log_output.cpp）的状态上。
 */

#include "oneconnect_log.h"

#include "iotc_log.h"

namespace OHOS {
namespace IotcManagement {

namespace {

int LogLevelToInt(LogLevel level)
{
    return static_cast<int>(level);
}

LogLevel IntToLogLevel(int level)
{
    if (level < static_cast<int>(LogLevel::DEBUG) || level > static_cast<int>(LogLevel::OFF)) {
        return LogLevel::OFF;
    }
    return static_cast<LogLevel>(level);
}

} // namespace

void SetProtocolLogEnabled(bool enabled)
{
    IotcLogSetEnabled(enabled);
}

bool IsProtocolLogEnabled()
{
    return IotcLogIsEnabled();
}

void SetProtocolLogLevel(LogLevel level)
{
    IotcLogSetLevel(LogLevelToInt(level));
}

LogLevel GetProtocolLogLevel()
{
    return IntToLogLevel(IotcLogGetLevel());
}

void SetProtocolLogOutput(ProtocolLogOutput output)
{
    if (!output) {
        IotcLogSetOutput(nullptr);
        return;
    }
    IotcLogSetOutput([output](int level, const std::string& line) {
        output(IntToLogLevel(level), line);
    });
}

} // namespace IotcManagement
} // namespace OHOS
