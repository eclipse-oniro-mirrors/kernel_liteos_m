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
 * 协议核心的运行期配置（对外新增，上游把根目录固化在编译宏里，见
 * docs/api.md「与上游接口的差异」）。
 */

#ifndef ONECONNECT_CONFIG_H
#define ONECONNECT_CONFIG_H

#include <string>

namespace OHOS {
namespace IotcManagement {

/*
 * 键值存储根目录：必须为绝对路径，且必须在 InitDevice 之前调用
 * （协议核心首次访问存储时目录就要可建）。
 * - 控制中枢应用：传应用沙箱内的可写目录；
 * - 测试：传每个用例独立的临时目录；
 * - 未调用时使用编译期默认值（上游默认 /storage/data/iot_management，
 *   在 PC 与控制中枢上的普通应用里通常不可写，因此应用务必显式配置）。
 * 空串恢复编译期默认值。
 */
void SetKvRootDir(const std::string& rootDir);
std::string GetKvRootDir();

} // namespace IotcManagement
} // namespace OHOS

#endif // ONECONNECT_CONFIG_H
