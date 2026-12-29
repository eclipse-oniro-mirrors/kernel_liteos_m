/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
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

#include "time_util.h"
#include "iotc_log.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <string>

namespace OHOS {
namespace IotcManagement {

int64_t TimeUtil::GetTimestampMs()
{
    auto now = std::chrono::system_clock::now();
    auto duration = now.time_since_epoch();
    return std::chrono::duration_cast<std::chrono::milliseconds>(duration).count();
}

int64_t TimeUtil::GetTimestampSec()
{
    auto now = std::chrono::system_clock::now();
    auto duration = now.time_since_epoch();
    return std::chrono::duration_cast<std::chrono::seconds>(duration).count();
}

std::string TimeUtil::GetTimestampString()
{
    return MillisecondsToTimeString(GetTimestampMs());
}

std::string TimeUtil::MillisecondsToTimeString(int64_t timestampMs)
{
    if (timestampMs <= 0) {
        IOTC_LOGW("timestampMs invalid");
        return "";
    }
    std::time_t timeSec = static_cast<std::time_t>(timestampMs / 1000);
    std::tm* tmInfo = std::localtime(&timeSec);
    if (tmInfo == nullptr) {
        IOTC_LOGW("localtime failed");
        return "";
    }
    char buffer[32] = {0};
    if (std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", tmInfo) == 0) {
        IOTC_LOGW("strftime failed");
        return "";
    }
    int32_t ms = static_cast<int32_t>(timestampMs % 1000);
    (void)std::snprintf(buffer + std::strlen(buffer), sizeof(buffer) - std::strlen(buffer), ".%03d", ms);
    return std::string(buffer);
}

int64_t TimeUtil::GetYear(int64_t timestampMs)
{
    if (timestampMs <= 0) {
        return -1;
    }
    std::time_t timeSec = static_cast<std::time_t>(timestampMs / 1000);
    std::tm* tmInfo = std::localtime(&timeSec);
    if (tmInfo == nullptr) {
        return -1;
    }
    return tmInfo->tm_year + 1900;
}

int32_t TimeUtil::GetMonth(int64_t timestampMs)
{
    if (timestampMs <= 0) {
        return -1;
    }
    std::time_t timeSec = static_cast<std::time_t>(timestampMs / 1000);
    std::tm* tmInfo = std::localtime(&timeSec);
    if (tmInfo == nullptr) {
        return -1;
    }
    return tmInfo->tm_mon + 1;
}

int32_t TimeUtil::GetDay(int64_t timestampMs)
{
    if (timestampMs <= 0) {
        return -1;
    }
    std::time_t timeSec = static_cast<std::time_t>(timestampMs / 1000);
    std::tm* tmInfo = std::localtime(&timeSec);
    if (tmInfo == nullptr) {
        return -1;
    }
    return tmInfo->tm_mday;
}

int32_t TimeUtil::GetHour(int64_t timestampMs)
{
    if (timestampMs <= 0) {
        return -1;
    }
    std::time_t timeSec = static_cast<std::time_t>(timestampMs / 1000);
    std::tm* tmInfo = std::localtime(&timeSec);
    if (tmInfo == nullptr) {
        return -1;
    }
    return tmInfo->tm_hour;
}

int32_t TimeUtil::GetMinute(int64_t timestampMs)
{
    if (timestampMs <= 0) {
        return -1;
    }
    std::time_t timeSec = static_cast<std::time_t>(timestampMs / 1000);
    std::tm* tmInfo = std::localtime(&timeSec);
    if (tmInfo == nullptr) {
        return -1;
    }
    return tmInfo->tm_min;
}

int32_t TimeUtil::GetSecond(int64_t timestampMs)
{
    if (timestampMs <= 0) {
        return -1;
    }
    std::time_t timeSec = static_cast<std::time_t>(timestampMs / 1000);
    std::tm* tmInfo = std::localtime(&timeSec);
    if (tmInfo == nullptr) {
        return -1;
    }
    return tmInfo->tm_sec;
}

bool TimeUtil::IsExpired(int64_t timestampMs, int64_t timeoutMs)
{
    if (timestampMs <= 0 || timeoutMs < 0) {
        return true;
    }
    int64_t currentMs = GetTimestampMs();
    return (currentMs - timestampMs) > timeoutMs;
}

} // namespace IotcManagement
} // namespace OHOS
