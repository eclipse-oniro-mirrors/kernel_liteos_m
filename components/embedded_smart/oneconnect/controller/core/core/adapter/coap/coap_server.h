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
#ifndef IOTC_COAP_SERVER_H
#define IOTC_COAP_SERVER_H

#include <cstdint>
#include <string>
#include <vector>
#include <mutex>
#include <atomic>
#include <thread>
#include <unordered_map>
#include <functional>

#include "coap3/coap.h"
#include "coap3/coap_net.h"
#include "coap3/coap_resource.h"

// 隔离libcoap日志宏，避免OH HiLog冲突
#if defined(LOG_DEBUG) || defined(LOG_INFO) || defined(LOG_WARN) || defined(LOG_ERR) || defined(LOG_CRIT)
#undef LOG_DEBUG
#undef LOG_INFO
#undef LOG_WARN
#undef LOG_ERR
#undef LOG_CRIT
#endif
#include "iotc_log.h"

struct coap_context_t;
struct coap_resource_t;

namespace OHOS {
namespace IotcManagement {

/**
 * @brief CoAP服务器运行状态，对标参考实现STOP/RUNNING/WAITSTOP
 */
enum class CoapServerStatus {
    STATUS_STOPPED = 0,
    STATUS_RUNNING = 1,
    STATUS_WAIT_STOP = 2,
    STATUS_ERROR = -1
};

/**
 * @brief 业务请求处理回调签名
 * @param payload 请求Payload，UTF-8文本
 * @param srcIp 远端IP字符串
 * @return 需要回送的Payload，UTF-8文本
 */
using CoapResourceHandler = std::function<std::string(const std::string& payload, const std::string& srcIp)>;

/**
 * @brief 基于libcoap封装的CoAP服务器，对标NAPI工业实现
 * @attention 多实例隔离通过classId实现，全局classId映射支持并发访问
 */
class CoapServer {
public:
    CoapServer();
    ~CoapServer() noexcept;

    /**
     * @brief 设置监听IP与端口，启动前调用生效
     * @param ip 监听IP，默认"127.0.0.1"
     * @param port 监听端口，默认5683
     * @return 0成功，<0失败
     */
    int32_t SetAddr(const std::string& ip, const std::string& port);

    /**
     * @brief 启动服务器，进入IO循环；内部开启独立线程
     * @return 0成功，<0失败
     */
    int32_t Start();

    /**
     * @brief 停止服务器，退出IO循环并释放资源
     * @return 0成功，<0失败
     */
    int32_t Stop();

    /**
     * @brief 注册一个URI资源路径
     * @param resourceId URI路径，例如"iot/dev/led"
     * @return 0成功，<0失败
     */
    int32_t AddResource(const std::string& resourceId);

    /**
     * @brief 获取当前服务器运行状态
     * @return CoapServerStatus枚举值
     */
    int32_t GetStatus() const;

    /**
     * @brief 获取当前实例唯一ID
     * @return classId
     */
    int32_t GetClassId() const;

    /**
     * @brief 设置URI请求处理回调
     * @param resourceId URI路径
     * @param handler 业务回调
     */
    void SetResourceHandler(const std::string& resourceId, CoapResourceHandler handler);

private:
    CoapServer(const CoapServer&) = delete;
    CoapServer& operator=(const CoapServer&) = delete;
    CoapServer(CoapServer&&) = delete;
    CoapServer& operator=(CoapServer&&) = delete;

    // libcoap回调钩子
    static void StaticRequestHandler(coap_resource_t* resource, coap_session_t* session,
                                     const coap_pdu_t* request, const coap_string_t* query,
                                     coap_pdu_t* response);
    static void StaticLogHook(coap_log_t level, const char* msg);

    // 通过classId定位本实例
    static CoapServer* FindServerByClassId(int32_t classId);

    // IO线程入口与服务器主循环
    void ServerNative();
    void IoLoop();
    void Finish();

    // 一次性libcoap初始化
    static void GlobalStartup();
    static void GlobalCleanup();

    int32_t classId_;
    std::string listenIp_;
    std::string listenPort_;
    std::atomic<int32_t> status_;
    mutable std::mutex stateMtx_;

    coap_context_t* context_;
    std::thread ioThread_;

    // 待启动时挂到context的资源池
    std::vector<coap_resource_t*> resources_;

    // URI -> 业务回调映射（仅当前实例可见）
    std::unordered_map<std::string, CoapResourceHandler> handlers_;

    // classId -> CoapServer* 全局映射（用于静态回调分发）
    static std::unordered_map<int32_t, CoapServer*> g_serverMap;
    static std::mutex g_serverMapMtx;
    static int32_t g_nextClassId;
    static bool g_globalInited;
    static std::mutex g_initMtx;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // IOTC_COAP_SERVER_H