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

#include "configured_version_info.h"
#include "iotc_constants.h"

namespace OHOS {
namespace IotcManagement {

std::string ConfiguredVersionInfo::defaultVersion_;
std::string ConfiguredVersionInfo::minVersion_;
std::vector<std::string> ConfiguredVersionInfo::supportVersions_;

void ConfiguredVersionInfo::Init()
{
    supportVersions_.clear();
    supportVersions_.push_back(CommonConstants::VERSION);
    supportVersions_.push_back(CommonConstants::VERSION_V2);
    // 默认版本与最低版本保持 V1 以兼容未升级的设备；支持列表包含 V2。
    defaultVersion_ = CommonConstants::VERSION;
    minVersion_ = CommonConstants::VERSION;
}

std::string ConfiguredVersionInfo::GetDefaultVersion()
{
    return defaultVersion_;
}

std::vector<std::string> ConfiguredVersionInfo::GetSupportVersions()
{
    return supportVersions_;
}

std::string ConfiguredVersionInfo::GetMinVersion()
{
    return minVersion_;
}

} // namespace IotcManagement
} // namespace OHOS