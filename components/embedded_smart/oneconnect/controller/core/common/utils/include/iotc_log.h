/*
 * Copyright (c) 2024-2024 Huawei Device Co., Ltd.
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

#ifndef OHOS_IOTC_LOG_H
#define OHOS_IOTC_LOG_H

/*
 * 移植适配（见 docs/porting-notes.md）：
 * 上游此处包含 "hilog/log.h"，由 hilog 输出日志。电脑版与控制中枢上的普通应用运行环境
 * 都拿不到 hilog_lite，因此改为调用本组件自带的 IotcLogOutput()：它先把 hilog 的
 * %{public}/%{private} 标记从格式串里去掉，再做 printf 风格格式化，最后交给
 * 可替换的输出端（默认 stderr）。输出的开关与级别由对外接口 oneconnect_log.h
 * 在运行时控制。宏名与调用点保持与上游一致，便于比对。
 */

#include <cstddef>
#include <inttypes.h>
#include <functional>
#include <string>

namespace OHOS {
namespace IotcManagement {

#define IOTC_LOG_TAG "IotcManagement"

constexpr uint32_t IOTC_LOG_DOMAIN = 0xFFFF;

#ifndef IOTC_LOG_LEVEL
#define IOTC_LOG_LEVEL 0
#endif

#define IOTC_LOG_LEVEL_DEBUG 0
#define IOTC_LOG_LEVEL_INFO 1
#define IOTC_LOG_LEVEL_WARN 2
#define IOTC_LOG_LEVEL_ERROR 3
#define IOTC_LOG_LEVEL_FATAL 4
#define IOTC_LOG_LEVEL_NONE 5

/*
 * 日志输出实现（docs/porting-notes.md 新增）。宏只在编译期按 IOTC_LOG_LEVEL
 * 裁剪（默认 0，全部编入），运行期由输出端的总开关与级别门槛统一控制。
 * 注意：格式串沿用 hilog 写法（可含 %{public}/%{private} 标记），因此不能加
 * printf 格式属性让编译器检查。
 */
void IotcLogOutput(int level, const char* func, const char* fmt, ...);

/* 供对外日志开关（oneconnect_log.h）调用的状态接口。 */
void IotcLogSetEnabled(bool enabled);
bool IotcLogIsEnabled();
void IotcLogSetLevel(int level);
int IotcLogGetLevel();
void IotcLogSetOutput(std::function<void(int level, const std::string& line)> output);

#if IOTC_LOG_LEVEL <= IOTC_LOG_LEVEL_DEBUG
#define IOTC_LOGD(fmt, ...) IotcLogOutput(IOTC_LOG_LEVEL_DEBUG, __FUNCTION__, fmt, ##__VA_ARGS__)
#else
#define IOTC_LOGD(fmt, ...) ((void)0)
#endif

#if IOTC_LOG_LEVEL <= IOTC_LOG_LEVEL_INFO
#define IOTC_LOGI(fmt, ...) IotcLogOutput(IOTC_LOG_LEVEL_INFO, __FUNCTION__, fmt, ##__VA_ARGS__)
#else
#define IOTC_LOGI(fmt, ...) ((void)0)
#endif

#if IOTC_LOG_LEVEL <= IOTC_LOG_LEVEL_WARN
#define IOTC_LOGW(fmt, ...) IotcLogOutput(IOTC_LOG_LEVEL_WARN, __FUNCTION__, fmt, ##__VA_ARGS__)
#else
#define IOTC_LOGW(fmt, ...) ((void)0)
#endif

#if IOTC_LOG_LEVEL <= IOTC_LOG_LEVEL_ERROR
#define IOTC_LOGE(fmt, ...) IotcLogOutput(IOTC_LOG_LEVEL_ERROR, __FUNCTION__, fmt, ##__VA_ARGS__)
#else
#define IOTC_LOGE(fmt, ...) ((void)0)
#endif

#if IOTC_LOG_LEVEL <= IOTC_LOG_LEVEL_FATAL
#define IOTLOGF(fmt, ...) IotcLogOutput(IOTC_LOG_LEVEL_FATAL, __FUNCTION__, fmt, ##__VA_ARGS__)
#else
#define IOTLOGF(fmt, ...) ((void)0)
#endif

} // namespace IotcManagement
} // namespace OHOS

#endif // OHOS_IOTC_LOG_H
