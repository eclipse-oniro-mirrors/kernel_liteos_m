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
 * 键值存储根目录配置（移植新增，见 docs/porting-notes.md）：
 * 上游把根目录固化成编译宏 IOTC_KV_ROOT_DIR。这里保留该宏作为默认值，
 * 另外允许在运行期（InitDevice 之前）改写根目录：控制中枢上是应用沙箱路径，
 * 测试里是临时目录。对外入口见 oneconnect_config.h。
 */

#ifndef IOTC_KV_ROOT_H
#define IOTC_KV_ROOT_H

#include <string>

namespace OHOS {
namespace IotcManagement {

/* 返回当前生效的根目录：运行期值优先，否则用编译期默认值 IOTC_KV_ROOT_DIR。 */
std::string IotcKvGetRootDir();

/* 设置运行期根目录（须为绝对路径；空串表示恢复编译期默认值）。 */
void IotcKvSetRootDir(const std::string& rootDir);

/* 创建（校验）根目录，InitDevice 用它提前发现存储不可用的问题。 */
int32_t IotcKvPrepareRootDir();

} // namespace IotcManagement
} // namespace OHOS

#endif // IOTC_KV_ROOT_H
