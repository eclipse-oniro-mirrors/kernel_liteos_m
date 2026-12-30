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

#include "iotc_kv_root.h"

#include <mutex>

/* 与上游 iotc_kv_backend_posix.cpp 相同的编译期默认值。 */
#ifndef IOTC_KV_ROOT_DIR
#define IOTC_KV_ROOT_DIR "/storage/data/iot_management"
#endif

namespace OHOS {
namespace IotcManagement {
namespace {
std::mutex g_rootDirMutex;
std::string g_rootDirOverride;
} // namespace

std::string IotcKvGetRootDir()
{
    std::lock_guard<std::mutex> lock(g_rootDirMutex);
    if (!g_rootDirOverride.empty()) {
        return g_rootDirOverride;
    }
    return IOTC_KV_ROOT_DIR;
}

void IotcKvSetRootDir(const std::string& rootDir)
{
    std::lock_guard<std::mutex> lock(g_rootDirMutex);
    g_rootDirOverride = rootDir;
}

} // namespace IotcManagement
} // namespace OHOS
