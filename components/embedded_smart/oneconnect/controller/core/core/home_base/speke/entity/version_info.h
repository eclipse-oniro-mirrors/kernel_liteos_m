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

#ifndef VERSION_INFO_H
#define VERSION_INFO_H

#include <string>
#include <vector>
#include <map>
#include "iotc_constants.h"

namespace OHOS {
namespace IotcManagement {

class PayloadResponse;

class VersionInfo {
public:
    friend class PayloadResponse;

    static VersionInfo ConstructorByJson(const std::map<std::string, std::string>& jsonVersion);

    static VersionInfo ConstructorByOther(const std::string& currentVersion, const std::string& supportMinVersion,
        const std::vector<std::string>& supportVersionList);

    std::map<std::string, std::string> GetJsonVersionInfo() const;

    std::string GetCurrentVersion() const;
    void SetCurrentVersion(const std::string& version);

    std::string GetSupportMinVersion() const;
    void SetSupportMinVersion(const std::string& version);

    std::vector<std::string> GetSupportVersionList() const;
    void SetSupportVersionList(const std::vector<std::string>& versionList);

private:
    VersionInfo();

    std::string currentComponentVersion_;
    std::string supportComponentMinVersion_;
    std::vector<std::string> supportComponentVersionList_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // VERSION_INFO_H