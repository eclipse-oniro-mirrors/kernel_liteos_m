/*
 * Copyright (c) 2025-2025 Huawei Device Co., Ltd.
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
 * OneConnect 协议核心对外接口（基于上游 inner_kits 头文件 iotc_device_manager.h
 * 修改，逐条差异见 docs/api.md「与上游接口的差异」）：
 * - InitDevice / ReleaseDevice / ConnectSession 的订阅方法改为返回 int32_t 错误码；
 * - ConfigureNetwork：用于 CoAP 设备的 PIN 配对与凭据交付
 *   （SPEKE 协商后经官方配网报文 CloudSetup/v2 下发凭据，凭据来源可替换，见
 *   oneconnect_credential.h）；Wi-Fi 配网字段留空（摄像头自行接入家庭网络）；
 * - 其余方法名与形状保持与上游一致。
 */

#ifndef IOTC_DEVICE_MANAGER_H
#define IOTC_DEVICE_MANAGER_H

#include <string>
#include <vector>
#include <map>
#include <memory>
#include <mutex>
#include "iotc_management_callback.h"
#include "iotc_management_device.h"
#include "iotc_management_def.h"
#include "iotc_management.h"

namespace OHOS {
namespace IotcManagement {

class ConnectSession {
public:
    ConnectSession(std::string udid, ScanProtocol scannedProtocol)
        : udid(udid), scannedProtocol(scannedProtocol) {}

    std::string GetUdid() const;
    ScanProtocol GetScannedProtocol() const;

    /* 订阅设备上报。成功返回 0，失败返回错误码；报告经 observer->OnEvent 送出。 */
    int32_t SubscribeEvent(std::shared_ptr<EventObserver> observer);
    /* 取消订阅：给定 observer 时只移除该观察者，为空时移除全部。 */
    int32_t UnsubscribeEvent(std::shared_ptr<EventObserver> observer = nullptr);
    /* 订阅连接状态变化。 */
    int32_t SubscribeConnectState(std::shared_ptr<ConnectStateObserver> observer);
    int32_t UnsubscribeConnectState(std::shared_ptr<ConnectStateObserver> observer = nullptr);
    /* 发送控制指令；返回值只表示提交结果，不代表设备执行结果。 */
    int32_t SendCommand(const std::string& serviceName, const std::string& body);
    /* 断开与设备的连接；成功后本会话不可再用。 */
    int32_t Release();

private:
    std::string udid;
    ScanProtocol scannedProtocol;
    std::vector<std::weak_ptr<EventObserver>> eventObservers_;
    std::vector<std::weak_ptr<ConnectStateObserver>> connectStateObservers_;
    std::mutex observerMutex_;
};

class DeviceManager {
public:
    /*
     * 初始化协议核心：校验并创建键值存储根目录（先经 SetKvRootDir 配置，见
     * oneconnect_config.h）。成功返回 0；存储不可用返回错误码。
     */
    int32_t InitDevice();
    /* 释放协议核心：停止扫描、退订全部上报、清空缓存。可重复调用。 */
    int32_t ReleaseDevice();

    /*
     * 扫描局域网内的 OneConnect 设备（CoAP 组播）。结果经
     * callback 异步报告；请求不带 CoAP 扫描位会同步回调 OnFailure(COMMON_NOT_SUPPORT)；
     * 本机没有任何可用本地 IP 时同样同步回调 OnFailure(IOTC_SCAN_ERR_NO_LOCAL_IP)
     * （上游此场景静默跳过，调用方无从提示「未联网」）。
     */
    void StartScanDevice(const ScanRequest& request,
        std::shared_ptr<DeviceScanCallback> callback);
    void StopScanDevice();

    /*
     * 清空扫描缓存（本仓库新增，上游无此方法）。扫描缓存是进程内
     * 暂存的发现应答（含已配对设备的凭据标识）；「同进程内移除设备再重新
     * 配对」会换发新 devId，旧纪元条目留在缓存里会让新凭据汇合不到连接要读
     * 的条目上（重连每轮 1031，重启应用才恢复）。应用在移除设备完成时调用；
     * 之后的下一轮扫描自动重建缓存（清空的代价=一轮扫描）。
     */
    void ClearScanCache();

    /*
     * 与设备建立会话（凭据路径，上游同形）：目标设备由扫描结果给出（udid），
     * 凭据（AuthInfo）核对通过后经 /.sys/sessMngr 注册会话，密钥由 authCode
     * 派生。结果经 callback 异步报告：成功拿到 ConnectSession，失败带错误码
     * （1030=设备不在发现缓存，1031=凭据核对不过）。仅给 pinCode 的 PIN 路径
     * 与上游一致：只做 SPEKE 协商、不交付凭据（凭据交付走 ConfigureNetwork，
     * 见下）。凭据的可替换来源见 oneconnect_credential.h。
     */
    void ConnectDevice(const ConnectRequest& request, std::shared_ptr<DeviceConnectCallback> callback);

    /*
     * PIN 配对与凭据交付（上游同名入口）：
     * 对 CoAP 设备先做 SPEKE 协商，成功后经官方配网报文 CloudSetup/v2 把凭据
     * 交付设备，设备存储后即进入已配对状态。结果经 callback 异步报告：
     * 进度（code=2，data 含 status 101/102/103）→ 成功（code=0）或失败
     * （其余错误码）。请求未带凭据时，向已装配的 ICredentialIssuer 签发
     * （第一版由控制中枢自行签发，凭据来源可替换）。
     */
    void ConfigureNetwork(const ConfigureNetworkRequest& request, std::shared_ptr<BaseCallback> callback);
};

} // namespace IotcManagement
} // namespace OHOS

#endif // IOTC_DEVICE_MANAGER_H
