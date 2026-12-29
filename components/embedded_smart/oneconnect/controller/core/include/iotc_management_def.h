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

#ifndef IOTC_MANAGEMENT_DEF_H
#define IOTC_MANAGEMENT_DEF_H

#include <cstdint>
#include <string>
#include <vector>
#include <map>

namespace OHOS {
namespace IotcManagement {
namespace ScanAttribute {
static constexpr uint32_t SCAN_WIFI = 0x01;
static constexpr uint32_t SCAN_BLUETOOTH = 0x02;
static constexpr uint32_t SCAN_COAP = 0x04;
static constexpr uint32_t SCAN_NAN = 0x08;
static constexpr uint32_t SCAN_USB = 0x10;
static constexpr uint32_t SCAN_DEVICE_INFO_ROUTER = 0x20;
static constexpr uint32_t SCAN_ALL = 0xFF;
} // namespace ScanAttribute
enum class ScanProtocol : uint32_t {
    WIFI = 0x01,
    BLE = 0x02,
    COAP = 0x04,
    ALL = 0xFF
};

enum class ConnectState : uint32_t {
    DISCONNECTED = 0x00,
    CONNECTED = 0x01
};

enum class ErrorCode : int32_t {
    SERVICE_UNAVAILABLE = 30000001,
    WIFI_DISABLED = 30000101,
    BLE_DISABLED = 30000102,
    WIFI_BLE_BOTH_DISABLED = 30000103,
    DEVICE_NOT_AUTHORIZED = 30000104,

    /* 服务无效 */
    ERR_CODE_SERVICE_INVALID = 1000050,

    /* 无效参数 */
    ERR_CODE_INVALID_PARAM = 1000053,

    /* 设备信息不存在 */
    ERR_CODE_DEVICE_IS_NULL = 1000054,

    /* 客户端CONTEXT未初始化 */
    ERR_CODE_CONTEXT_IS_NULL = 1000055,
};
} // namespace IotcManagement
} // namespace OHOS

#endif // IOTC_MANAGEMENT_DEF_H