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

/* 键值存储根目录配置的对外实现，转给移植的 KV 后端（iotc_kv_root）。 */

#include "oneconnect_config.h"

#include "iotc_kv_root.h"

namespace OHOS {
namespace IotcManagement {

void SetKvRootDir(const std::string& rootDir)
{
    IotcKvSetRootDir(rootDir);
}

std::string GetKvRootDir()
{
    return IotcKvGetRootDir();
}

} // namespace IotcManagement
} // namespace OHOS
