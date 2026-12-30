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
 * 协议日志开关（对外新增能力，上游没有对应接口，见 docs/api.md）：
 * 控制移植进来的协议代码里 IOTC_LOG* 宏的实际输出，可在运行期随时开关。
 */

#ifndef ONECONNECT_LOG_H
#define ONECONNECT_LOG_H

#include <functional>
#include <string>

namespace OHOS {
namespace IotcManagement {

/* 日志级别，与内部日志门槛一一对应；OFF 表示一条也不输出。 */
enum class LogLevel : int32_t {
    DEBUG = 0,
    INFO = 1,
    WARN = 2,
    ERROR = 3,
    FATAL = 4,
    OFF = 5,
};

/* 总开关：关掉后任何级别都不输出；打开后受级别门槛约束。默认开。 */
void SetProtocolLogEnabled(bool enabled);
bool IsProtocolLogEnabled();

/* 级别门槛：低于该级别的日志不输出。默认 INFO。 */
void SetProtocolLogLevel(LogLevel level);
LogLevel GetProtocolLogLevel();

/*
 * 可替换的输出端：每条日志调用一次，message 为已格式化的整行文本
 * （形如 "[IotcManagement][函数名]:消息"，格式串中的 %{public}/%{private}
 * 标记已剥除）。传空 std::function 恢复默认输出（stderr）。
 * 输出端在日志线程里被调用，实现方自行保证线程安全。
 */
using ProtocolLogOutput = std::function<void(LogLevel level, const std::string& message)>;
void SetProtocolLogOutput(ProtocolLogOutput output);

} // namespace IotcManagement
} // namespace OHOS

#endif // ONECONNECT_LOG_H
