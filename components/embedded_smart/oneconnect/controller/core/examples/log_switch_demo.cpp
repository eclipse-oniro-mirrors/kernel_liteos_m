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
 * 日志开关演示（只经对外接口，见 docs/api.md）：先关掉协议日志做一次扫描
 * 尝试（无输出），再打开做一次（stderr 上能看到移植代码沿途的日志）。
 * 用法：oneconnect_log_demo <kv根目录>   （任一可写临时目录）
 */

#include <cstdio>
#include <string>

#include "iotc_device_manager.h"
#include "iotc_management.h"
#include "oneconnect_config.h"
#include "oneconnect_log.h"

namespace {

using namespace OHOS::IotcManagement;

class QuietScanCallback : public DeviceScanCallback {
public:
    void OnDeviceDiscovered(const std::vector<DeviceInfo>&) override {}
    void OnDeviceDiscoveryFinished() override {}
    void OnFailure(int32_t errorCode, const std::string& msg) override
    {
        (void)fprintf(stdout, "  [demo] 扫描结果：%s（错误码 %d）\n", msg.c_str(), errorCode);
    }
};

void AttemptScan(DeviceManager& manager)
{
    auto callback = std::make_shared<QuietScanCallback>();
    ScanRequest request;
    request.scanType = ScanProtocol::COAP;
    manager.StartScanDevice(request, callback);
}

} // namespace

int main(int argc, char* argv[])
{
    if (argc < 2) {
        (void)fprintf(stderr, "用法：%s <kv根目录>\n", argv[0]);
        return 1;
    }
    SetKvRootDir(argv[1]);

    DeviceManager manager;
    if (manager.InitDevice() != 0) {
        (void)fprintf(stderr, "[demo] 初始化失败：检查 kv 根目录 %s\n", argv[1]);
        return 1;
    }

    (void)fprintf(stdout, "== 协议日志关闭时发起一次扫描（应无协议日志输出） ==\n");
    SetProtocolLogEnabled(false);
    AttemptScan(manager);

    (void)fprintf(stdout, "\n== 协议日志打开（INFO 级）时发起一次扫描 ==\n");
    SetProtocolLogEnabled(true);
    SetProtocolLogLevel(LogLevel::INFO);
    AttemptScan(manager);

    (void)fprintf(stdout, "\n== 级别提到 ERROR 后再试（INFO/WARN 日志消失，只剩 ERROR） ==\n");
    SetProtocolLogLevel(LogLevel::ERROR);
    AttemptScan(manager);

    (void)manager.ReleaseDevice();
    return 0;
}
