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

#include "version_info.h"
#include "iotc_log.h"

namespace OHOS {
namespace IotcManagement {

VersionInfo::VersionInfo()
{
}

VersionInfo VersionInfo::ConstructorByJson(const std::map<std::string, std::string>& jsonVersion)
{
    VersionInfo info;
    if (jsonVersion.empty()) {
        IOTC_LOGE("VersionInfo::ConstructorByJson jsonVersion is null");
        return info;
    }

    auto getValue = [&](const std::string& key) -> std::string {
        auto it = jsonVersion.find(key);
        if (it == jsonVersion.end()) {
            IOTC_LOGW("VersionInfo::ConstructorByJson key not found: %s", key.c_str());
            return "";
        }
        return it->second;
    };

    info.currentComponentVersion_ = getValue(CommonConstants::KEY_CURRENT_VERSION);
    info.supportComponentMinVersion_ = getValue(CommonConstants::KEY_MIN_VERSION);
    std::string supportVer = getValue(CommonConstants::KEY_SUPPORT_VERSION);
    if (!supportVer.empty()) {
        info.supportComponentVersionList_.push_back(supportVer);
    }
    return info;
}

VersionInfo VersionInfo::ConstructorByOther(const std::string& currentVersion, const std::string& supportMinVersion,
    const std::vector<std::string>& supportVersionList)
{
    VersionInfo versionInfo;
    versionInfo.currentComponentVersion_ = currentVersion;
    versionInfo.supportComponentMinVersion_ = supportMinVersion;
    versionInfo.supportComponentVersionList_ = supportVersionList;
    return versionInfo;
}

std::map<std::string, std::string> VersionInfo::GetJsonVersionInfo() const
{
    std::map<std::string, std::string> jsonVersion;
    jsonVersion[CommonConstants::KEY_CURRENT_VERSION] = currentComponentVersion_;
    jsonVersion[CommonConstants::KEY_MIN_VERSION] = supportComponentMinVersion_;
    return jsonVersion;
}

std::string VersionInfo::GetCurrentVersion() const
{
    return currentComponentVersion_;
}

void VersionInfo::SetCurrentVersion(const std::string& version)
{   
    if (version.empty()) {
        return;
    }
    currentComponentVersion_ = version;
}

std::string VersionInfo::GetSupportMinVersion() const
{
    return supportComponentMinVersion_;
}

void VersionInfo::SetSupportMinVersion(const std::string& version)
{   
    if (version.empty()) {
        return;
    }
    supportComponentMinVersion_ = version;
}

std::vector<std::string> VersionInfo::GetSupportVersionList() const
{
    return supportComponentVersionList_;
}

void VersionInfo::SetSupportVersionList(const std::vector<std::string>& versionList)
{   
    supportComponentVersionList_ = versionList;
}

} // namespace IotcManagement
} // namespace OHOS