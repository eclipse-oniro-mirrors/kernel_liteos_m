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

#ifndef TIME_UTIL_H
#define TIME_UTIL_H

#include <cstdint>
#include <string>

namespace OHOS {
namespace IotcManagement {

class TimeUtil {
public:
    static int64_t GetTimestampMs();

    static int64_t GetTimestampSec();

    static std::string GetTimestampString();

    static std::string MillisecondsToTimeString(int64_t timestampMs);

    static int64_t GetYear(int64_t timestampMs);

    static int32_t GetMonth(int64_t timestampMs);

    static int32_t GetDay(int64_t timestampMs);

    static int32_t GetHour(int64_t timestampMs);

    static int32_t GetMinute(int64_t timestampMs);

    static int32_t GetSecond(int64_t timestampMs);

    static bool IsExpired(int64_t timestampMs, int64_t timeoutMs);

private:
    TimeUtil() = default;
    ~TimeUtil() = default;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // TIME_UTIL_H
