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
#ifndef LOCAL_COAP_SERVER_H
#define LOCAL_COAP_SERVER_H

#include <cstdint>
#include <string>
#include <unordered_set>
#include <unordered_map>
#include <mutex>
#include <functional>
#include <memory>

#include "coap_server.h"
#include "coap_client.h"
#include "iotc_coap_constant.h"

namespace OHOS {
namespace IotcManagement {

/**
 * @brief LocalCoapServer请求回调返回结构（对标TS的CoapRequestCallback返回值）
 */
struct LocalCoapResponse {
    int32_t errorCode;
    std::string responseData;
};

/**
 * @brief LocalCoapServer请求回调签名，对标TS的CoapRequestCallback.onRequest
 * @param options 请求Options（JSON字符串）
 * @param value 请求Payload（文本）
 * @return LocalCoapResponse 包含errorCode与responseData
 */
using CoapRequestCallback = std::function<LocalCoapResponse(const std::string& options,
                                                            const std::string& value)>;

/**
 * @brief 本地CoAP服务器封装，对标ETS的LocalCoapServer
 * @attention 内部独占一个CoapServer实例；多线程安全通过内部mutex保证
 */
class LocalCoapServer {
public:
    LocalCoapServer(const std::string& ip, int32_t port);
    ~LocalCoapServer();

    /**
     * @brief 启动服务器，超时时间内轮询至RUNNING
     * @param timeout 超时毫秒数，默认5000
     * @return COMMON_SUCCESS / COMMON_FAILED / COMMON_TIMEOUT / ERR_CODE_COAP_SERVER_START
     */
    int32_t Start(int32_t timeout = 5000);

    /**
     * @brief 停止服务器，超时时间内轮询至非RUNNING
     * @param timeout 超时毫秒数，默认5000
     * @return COMMON_SUCCESS / COMMON_FAILED / COMMON_TIMEOUT
     */
    int32_t Stop(int32_t timeout = 5000);

    /**
     * @brief 注册资源监听
     * @param method 请求方法 GET/POST
     * @param interfaceName 接口路径
     * @param callback 请求回调
     */
    void AddResource(CoapRequestMethod method, const std::string& interfaceName,
                     CoapRequestCallback callback);

    /**
     * @brief 移除资源监听（标记为已移除，回调不再触发）
     */
    void RemoveResource(CoapRequestMethod method, const std::string& interfaceName);

    /**
     * @brief 获取服务器状态
     * @return CoapServerStatus枚举值，失败返回-1
     */
    int32_t GetStatus() const;

private:
    LocalCoapServer(const LocalCoapServer&) = delete;
    LocalCoapServer& operator=(const LocalCoapServer&) = delete;
    LocalCoapServer(LocalCoapServer&&) = delete;
    LocalCoapServer& operator=(LocalCoapServer&&) = delete;

    // 业务请求处理：在libcoap线程中调用，dispatch到对应callback
    std::string DispatchRequest(const std::string& interfaceName, const std::string& options,
                                const std::string& value);

    std::string MakeResKey(CoapRequestMethod method, const std::string& interfaceName) const;

    std::string ipAddress_;
    int32_t port_;
    std::unique_ptr<CoapServer> coapServer_;
    mutable std::mutex stateMtx_;

    std::unordered_set<std::string> resourceIds_;
    std::unordered_set<std::string> removedResIds_;
    std::unordered_map<std::string, CoapRequestCallback> callbacks_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // LOCAL_COAP_SERVER_H