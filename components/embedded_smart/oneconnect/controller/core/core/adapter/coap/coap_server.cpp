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
#include <cstring>
#include <sys/select.h>
#include <sys/socket.h>
#include <errno.h>
#include <securec.h>

#include "coap_server.h"
#include "coap3/coap_address.h"
#include "coap3/coap_block.h"
#include "coap3/coap_debug.h"
#include "coap3/coap_pdu.h"

namespace OHOS {
namespace IotcManagement {
namespace {
    constexpr uint32_t DEFAULT_PORT = 5683;
    constexpr uint32_t IO_WAIT_MS = 1000;
    constexpr uint32_t DEFAULT_BUFF_SIZE = 1024;
    constexpr const char* DEFAULT_LISTEN_IP = "127.0.0.1";
}

std::unordered_map<int32_t, CoapServer*> CoapServer::g_serverMap;
std::mutex CoapServer::g_serverMapMtx;
int32_t CoapServer::g_nextClassId = 1;
bool CoapServer::g_globalInited = false;
std::mutex CoapServer::g_initMtx;

void CoapServer::GlobalStartup()
{
    std::lock_guard<std::mutex> lock(g_initMtx);
    if (!g_globalInited) {
        coap_startup();
        coap_set_log_handler(StaticLogHook);
        /* 诊断开关：ONECONNECT_COAP_LOG_DEBUG=1 时输出 libcoap 全量日志
         * （默认 WARN）。排查"包到达但未派发"一类问题的第一入口。 */
        if (getenv("ONECONNECT_COAP_LOG_DEBUG") != nullptr) {
            coap_set_log_level(COAP_LOG_DEBUG);
        } else {
            coap_set_log_level(COAP_LOG_WARN);
        }
        g_globalInited = true;
        IOTC_LOGI("CoapServer libcoap global startup success");
    }
}

void CoapServer::GlobalCleanup()
{
    std::lock_guard<std::mutex> lock(g_initMtx);
    if (g_globalInited) {
        coap_cleanup();
        g_globalInited = false;
        IOTC_LOGI("CoapServer libcoap global cleanup");
    }
}

CoapServer::CoapServer()
    : classId_(0),
      listenIp_(DEFAULT_LISTEN_IP),
      listenPort_(std::to_string(DEFAULT_PORT)),
      status_(static_cast<int32_t>(CoapServerStatus::STATUS_STOPPED)),
      context_(nullptr)
{
    GlobalStartup();
    std::lock_guard<std::mutex> lock(g_serverMapMtx);
    classId_ = g_nextClassId++;
    g_serverMap[classId_] = this;
    IOTC_LOGI("CoapServer constructor classId:%{public}d", classId_);
}

CoapServer::~CoapServer() noexcept
{
    Stop();
    {
        std::lock_guard<std::mutex> lock(g_serverMapMtx);
        g_serverMap.erase(classId_);
    }
}

CoapServer* CoapServer::FindServerByClassId(int32_t classId)
{
    std::lock_guard<std::mutex> lock(g_serverMapMtx);
    auto iter = g_serverMap.find(classId);
    if (iter != g_serverMap.end()) {
        return iter->second;
    }
    return nullptr;
}

void CoapServer::StaticLogHook(coap_log_t level, const char* msg)
{
    if (msg == nullptr) {
        return;
    }
    switch (level) {
        case COAP_LOG_CRIT:
        case COAP_LOG_ERR:
            IOTC_LOGE("libcoap: %{public}s", msg);
            break;
        case COAP_LOG_WARN:
            IOTC_LOGW("libcoap: %{public}s", msg);
            break;
        case COAP_LOG_INFO:
        case COAP_LOG_NOTICE:
            IOTC_LOGI("libcoap: %{public}s", msg);
            break;
        default:
            /* 诊断开关打开时（ONECONNECT_COAP_LOG_DEBUG）不丢 libcoap 的
             * DEBUG 级日志；默认关——日志级别门槛在 GlobalStartup 里设 WARN。 */
            IOTC_LOGD("libcoap: %{public}s", msg);
            break;
    }
}

void CoapServer::StaticRequestHandler(coap_resource_t* resource, coap_session_t* session,
                                      const coap_pdu_t* request, const coap_string_t* query,
                                      coap_pdu_t* response)
{
    if (resource == nullptr || response == nullptr) {
        return;
    }
    CoapServer* server = static_cast<CoapServer*>(coap_resource_get_userdata(resource));
    if (server == nullptr) {
        coap_pdu_set_code(response, COAP_RESPONSE_CODE_INTERNAL_ERROR);
        return;
    }
    coap_str_const_t* uriPath = coap_resource_get_uri_path(resource);
    if (uriPath == nullptr) {
        coap_pdu_set_code(response, COAP_RESPONSE_CODE_NOT_FOUND);
        return;
    }
    std::string uri(reinterpret_cast<const char*>(uriPath->s), uriPath->length);

    // 提取请求Payload
    std::string payload;
    size_t dataLen = 0;
    const uint8_t* data = nullptr;
    if (coap_get_data(request, &dataLen, &data) && dataLen > 0 && data != nullptr) {
        payload.assign(reinterpret_cast<const char*>(data), dataLen);
    }

    // 提取源IP
    std::string srcIp;
    if (session != nullptr) {
        const coap_address_t* remote = coap_session_get_addr_remote(session);
        if (remote != nullptr) {
            char addrBuf[DEFAULT_BUFF_SIZE] = {0};
            coap_print_ip_addr(remote, addrBuf, sizeof(addrBuf));
            srcIp = addrBuf;
        }
    }

    // 取出业务回调
    CoapResourceHandler handler;
    {
        std::lock_guard<std::mutex> lock(server->stateMtx_);
        auto it = server->handlers_.find(uri);
        if (it != server->handlers_.end()) {
            handler = it->second;
        }
    }

    std::string reply;
    if (handler) {
        // OpenHarmony默认禁用异常，业务层需自行保证handler不抛
        reply = handler(payload, srcIp);
    }
    coap_pdu_set_code(response, COAP_RESPONSE_CODE_CONTENT);
    if (!reply.empty()) {
        coap_add_data_large_response(resource, session, request, response, query,
                                     COAP_MEDIATYPE_TEXT_PLAIN, 0x2ffff, 0,
                                     reply.size(), reinterpret_cast<const uint8_t*>(reply.data()),
                                     nullptr, nullptr);
    }
}

int32_t CoapServer::SetAddr(const std::string& ip, const std::string& port)
{
    std::lock_guard<std::mutex> lock(stateMtx_);
    if (status_.load() == static_cast<int32_t>(CoapServerStatus::STATUS_RUNNING)) {
        IOTC_LOGE("CoapServer SetAddr failed: server already running classId:%{public}d", classId_);
        return -1;
    }
    listenIp_ = ip.empty() ? std::string(DEFAULT_LISTEN_IP) : ip;
    if (port.empty()) {
        listenPort_ = std::to_string(DEFAULT_PORT);
    } else {
        for (char c : port) {
            if (c < '0' || c > '9') {
                IOTC_LOGE("CoapServer SetAddr invalid port: %{public}s", port.c_str());
                return -1;
            }
        }
        uint32_t portNum = std::stoul(port);
        if (portNum == 0 || portNum > 65535) {
            IOTC_LOGE("CoapServer SetAddr out of range port: %{public}u", portNum);
            return -1;
        }
        listenPort_ = port;
    }
    IOTC_LOGI("CoapServer SetAddr ip:%{public}s port:%{public}s classId:%{public}d",
              listenIp_.c_str(), listenPort_.c_str(), classId_);
    return 0;
}

int32_t CoapServer::AddResource(const std::string& resourceId)
{
    if (resourceId.empty()) {
        IOTC_LOGE("CoapServer AddResource empty path classId:%{public}d", classId_);
        return -1;
    }
    std::lock_guard<std::mutex> lock(stateMtx_);
    if (status_.load() == static_cast<int32_t>(CoapServerStatus::STATUS_RUNNING)) {
        IOTC_LOGE("CoapServer AddResource failed: server running classId:%{public}d", classId_);
        return -1;
    }
    for (coap_resource_t* r : resources_) {
        coap_str_const_t* p = coap_resource_get_uri_path(r);
        if (p != nullptr && p->length == resourceId.size() &&
            memcmp(p->s, resourceId.data(), p->length) == 0) {
            IOTC_LOGW("CoapServer AddResource duplicate: %{public}s classId:%{public}d",
                      resourceId.c_str(), classId_);
            return 0;
        }
    }
    coap_str_const_t* uriPath = coap_new_str_const(reinterpret_cast<const uint8_t*>(resourceId.data()),
                                                   resourceId.size());
    if (uriPath == nullptr) {
        IOTC_LOGE("CoapServer AddResource str_const alloc failed classId:%{public}d", classId_);
        return -1;
    }
    coap_resource_t* resource = coap_resource_init(uriPath,
        COAP_RESOURCE_FLAGS_RELEASE_URI | COAP_RESOURCE_FLAGS_HAS_MCAST_SUPPORT);
    if (resource == nullptr) {
        IOTC_LOGE("CoapServer AddResource resource init failed: %{public}s", resourceId.c_str());
        coap_delete_str_const(uriPath);
        return -1;
    }
    coap_register_request_handler(resource, COAP_REQUEST_GET, StaticRequestHandler);
    coap_register_request_handler(resource, COAP_REQUEST_POST, StaticRequestHandler);
    coap_register_request_handler(resource, COAP_REQUEST_PUT, StaticRequestHandler);
    coap_register_request_handler(resource, COAP_REQUEST_DELETE, StaticRequestHandler);
    coap_resource_set_userdata(resource, this);
    resources_.push_back(resource);
    IOTC_LOGI("CoapServer AddResource %{public}s classId:%{public}d", resourceId.c_str(), classId_);
    return 0;
}

void CoapServer::SetResourceHandler(const std::string& resourceId, CoapResourceHandler handler)
{
    std::lock_guard<std::mutex> lock(stateMtx_);
    handlers_[resourceId] = std::move(handler);
}

void CoapServer::ServerNative()
{
    IOTC_LOGI("CoapServer ServerNative ip:%{public}s port:%{public}s classId:%{public}d",
              listenIp_.c_str(), listenPort_.c_str(), classId_);

    /* coap_make_str_const() 返回 libcoap 静态池指针(var 轮转数组),禁止 coap_delete_str_const 释放 */
    coap_str_const_t* myAddress = coap_make_str_const(listenIp_.c_str());
    if (myAddress == nullptr) {
        IOTC_LOGE("CoapServer coap_make_str_const failed classId:%{public}d", classId_);
        status_.store(static_cast<int32_t>(CoapServerStatus::STATUS_ERROR));
        Finish();
        return;
    }

    context_ = coap_new_context(nullptr);
    if (context_ == nullptr) {
        IOTC_LOGE("CoapServer cannot initialize context classId:%{public}d", classId_);
        status_.store(static_cast<int32_t>(CoapServerStatus::STATUS_ERROR));
        Finish();
        return;
    }

    uint32_t schemeBits = coap_get_available_scheme_hint_bits(0, 0, COAP_PROTO_NONE);
    uint16_t portNum = static_cast<uint16_t>(std::stoul(listenPort_));
    coap_addr_info_t* infoList = coap_resolve_address_info(myAddress, portNum, 0, 0, 0, 0,
                                                            schemeBits, COAP_RESOLVE_TYPE_LOCAL);
    bool haveEp = false;
    for (coap_addr_info_t* info = infoList; info != nullptr; info = info->next) {
        coap_endpoint_t* ep = coap_new_endpoint(context_, &info->addr, info->proto);
        if (ep == nullptr) {
            IOTC_LOGW("CoapServer cannot create endpoint for CoAP proto %{public}u", info->proto);
        } else {
            haveEp = true;
        }
    }
    coap_free_address_info(infoList);
    if (!haveEp) {
        IOTC_LOGE("CoapServer No context available for interface '%{public}s' classId:%{public}d",
                  listenIp_.c_str(), classId_);
        status_.store(static_cast<int32_t>(CoapServerStatus::STATUS_ERROR));
        Finish();
        return;
    }

    coap_join_mcast_group_intf(context_, listenIp_.c_str(), nullptr);

    {
        std::lock_guard<std::mutex> lock(stateMtx_);
        for (coap_resource_t* r : resources_) {
            coap_add_resource(context_, r);
        }
        status_.store(static_cast<int32_t>(CoapServerStatus::STATUS_RUNNING));
    }

    IoLoop();
    Finish();
}

void CoapServer::IoLoop()
{
    int coapFd = coap_context_get_coap_fd(context_);
    int nfds = 0;
    fd_set mReadFds;
    if (coapFd != -1) {
        FD_ZERO(&mReadFds);
        FD_SET(coapFd, &mReadFds);
        nfds = coapFd + 1;
    }

    unsigned waitMs = IO_WAIT_MS;
    while (status_.load() == static_cast<int32_t>(CoapServerStatus::STATUS_RUNNING)) {
        int result;
        if (coapFd != -1) {
            fd_set readFds = mReadFds;
            struct timeval tv;
            coap_tick_t begin;
            coap_tick_t end;
            coap_ticks(&begin);

            tv.tv_sec = waitMs / IO_WAIT_MS;
            tv.tv_usec = (waitMs % IO_WAIT_MS) * IO_WAIT_MS;
            result = select(nfds, &readFds, nullptr, nullptr, &tv);
            if (result == -1 && errno != EAGAIN) {
                IOTC_LOGW("CoapServer select error classId:%{public}d", classId_);
                break;
            }
            if (result > 0 && FD_ISSET(coapFd, &readFds)) {
                result = coap_io_process(context_, COAP_IO_NO_WAIT);
            }
            if (result >= 0) {
                coap_ticks(&end);
                result = static_cast<int>(end - begin);
            }
        } else {
            result = coap_io_process(context_, waitMs);
        }
        if (result < 0) {
            break;
        }
        if (result > 0 && static_cast<unsigned>(result) < waitMs) {
            waitMs -= static_cast<unsigned>(result);
        } else {
            waitMs = IO_WAIT_MS;
        }
    }
}

void CoapServer::Finish()
{
    IOTC_LOGI("CoapServer finishing classId:%{public}d", classId_);
    std::lock_guard<std::mutex> lock(stateMtx_);
    if (context_ != nullptr) {
        coap_free_context(context_);
        context_ = nullptr;
    }
    resources_.clear();
    handlers_.clear();
    status_.store(static_cast<int32_t>(CoapServerStatus::STATUS_STOPPED));
}

int32_t CoapServer::Start()
{
    std::lock_guard<std::mutex> lock(stateMtx_);
    if (status_.load() == static_cast<int32_t>(CoapServerStatus::STATUS_RUNNING)) {
        IOTC_LOGW("CoapServer already running classId:%{public}d", classId_);
        return 0;
    }
    if (status_.load() == static_cast<int32_t>(CoapServerStatus::STATUS_WAIT_STOP)) {
        IOTC_LOGW("CoapServer is stopping, please wait classId:%{public}d", classId_);
        return -1;
    }
    ioThread_ = std::thread(&CoapServer::ServerNative, this);
    if (!ioThread_.joinable()) {
        IOTC_LOGE("CoapServer thread create failed classId:%{public}d", classId_);
        status_.store(static_cast<int32_t>(CoapServerStatus::STATUS_ERROR));
        return -1;
    }
    IOTC_LOGI("CoapServer start success classId:%{public}d", classId_);
    return 0;
}

int32_t CoapServer::Stop()
{
    int32_t cur = status_.load();
    if (cur == static_cast<int32_t>(CoapServerStatus::STATUS_STOPPED)) {
        return 0;
    }
    status_.store(static_cast<int32_t>(CoapServerStatus::STATUS_WAIT_STOP));
    if (ioThread_.joinable()) {
        ioThread_.join();
    }
    // Finish() 已经释放资源并置为 STOP
    IOTC_LOGI("CoapServer stop success classId:%{public}d", classId_);
    return 0;
}

int32_t CoapServer::GetStatus() const
{
    return status_.load();
}

int32_t CoapServer::GetClassId() const
{
    return classId_;
}

} // namespace IotcManagement
} // namespace OHOS
