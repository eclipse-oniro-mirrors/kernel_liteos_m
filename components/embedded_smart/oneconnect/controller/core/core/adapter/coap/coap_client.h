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
#pragma once
#ifndef IOTC_COAP_CLIENT_H
#define IOTC_COAP_CLIENT_H

#include <string>
#include <memory>
#include <vector>
#include <mutex>
#include <cstdint>
#include <functional>
#include <unordered_map>
#include <list>
#include "coap3/coap.h"
#include "coap3/coap_net.h"
#include "coap3/coap_time.h"

// 隔离libcoap日志宏，避免OH HiLog冲突
#if defined(LOG_DEBUG) || defined(LOG_INFO) || defined(LOG_WARN) || defined(LOG_ERR) || defined(LOG_CRIT)
#undef LOG_DEBUG
#undef LOG_INFO
#undef LOG_WARN
#undef LOG_ERR
#undef LOG_CRIT
#endif
#include "iotc_log.h"

// libcoap v3 前置声明
struct coap_context_t;
struct coap_session_t;
struct coap_pdu_t;
struct coap_address_t;
struct coap_optlist_t;
struct coap_string_t;
struct coap_binary_t;
struct coap_bin_const_t;

namespace OHOS {
namespace IotcManagement {

/**
 * @brief CoAP块传输策略
 */
enum class CoapBlockMode {
    BLOCK_USE_LIBCOAP = 1,
    BLOCK_SINGLE_BODY = 2,
    BLOCK_TRY_Q_BLOCK = 4,
    BLOCK_USE_M_Q_BLOCK = 8,
    BLOCK_NO_PREEMPTIVE_RTAG = 16,
};

/**
 * @brief RFC7252 CoAP请求方法
 */
enum class CoapRequestMethod {
    GET = 1,
    POST = 2,
    PUT = 3,
    DELETE = 4
};

/**
 * @brief CoAP Content-Format媒体类型
 */
enum class ContentFormat {
    PLAIN = 0,        // text/plain
    LINK = 40,        // application/link-format
    XML = 41,         // application/xml
    BINARY = 42,      // application/octet-stream
    EXI = 47,         // application/exi
    JSON = 50,        // application/json
    CBOR = 60         // application/cbor
};

/**
 * @brief CoAP报文类型
 */
enum class CoapRequestType {
    MESSAGE_CON = 0,  // 需ACK确认
    MESSAGE_NON = 1   // 无需确认
};

/**
 * @brief 单条Token追踪结构体，区分普通请求/Observe订阅
 */
struct TrackToken {
    coap_binary_t* token;
    bool observe;
};

/**
 * @brief CoAP响应结果结构体，支持多条分片/组播消息
 */
struct CoapResponse {
    int32_t code;
    std::string remoteIp;
    std::list<std::string> messageList;
    uint16_t mid;
    std::string tokenHex;
    std::list<uint16_t> optionList;
};

/**
 * @brief 基于libcoap封装IOTC CoAP客户端，对标标准NAPI工业实现
 * @attention 单实例可串行发起请求，全局Token映射支持多实例并发异步回调
 */
class CoapClient {
public:
    CoapClient();
    ~CoapClient() noexcept;

    /**
     * @brief 同步阻塞CoAP请求，等待应答或超时
     * @param coapUri coap://地址
     * @param method 请求方法 GET/POST/PUT/DELETE
     * @param type CON/NON报文
     * @param response 出参完整应答结构体
     * @return 0成功，<0失败/超时
     */
    int32_t Request(const std::string& coapUri, CoapRequestMethod method,
                     CoapRequestType type, CoapResponse& response);

    /**
     * @brief 异步非阻塞请求，多条响应统一回调推送
     * @param coapUri coap://地址
     * @param method 请求方法
     * @param type CON/NON报文
     * @param callback 收到任意响应触发回调
     * @return 0提交成功，<0失败
     */
    int32_t RequestWithCallback(const std::string& coapUri, CoapRequestMethod method,
                                 CoapRequestType type,
                                 std::function<void(CoapResponse&)> callback);

    // 配置接口
    void SetFormat(ContentFormat format);
    void SetPort(uint16_t port);
    void SetWaitSecond(uint32_t waitSecond);
    void SetObserve(uint32_t obsSecond); // 开启Observe订阅，单位秒
    void SetRepeatCount(uint8_t repeatCount);
    void SetPayload(const std::string& text);
    void SetPayloadBinary(const std::vector<uint8_t>& bin);
    void SetToken(const std::vector<uint8_t>& tokenRaw);
    void AddOption(uint16_t optNum, const std::string& strVal);
    void AddOption(uint16_t optNum, uint32_t numVal);
    void AddBinaryOption(uint16_t optNum, const std::vector<uint8_t>& binVal);
    void SetMid(uint16_t mid);
    void RegisterOption(uint16_t optNum);
    void SetBlockMode(CoapBlockMode mode);
    void SetMtu(uint16_t mtu);
    void SetRecvBufSize(uint32_t bufSize);

    /**
     * @brief 清空本次请求所有配置参数
     */
    void ClearOptions();

    /**
     * @brief 主动释放会话
     */
    void ReleaseSession();

private:
    // 禁用拷贝移动，资源指针不可转移
    CoapClient(const CoapClient&) = delete;
    CoapClient& operator=(const CoapClient&) = delete;
    CoapClient(CoapClient&&) = delete;
    CoapClient& operator=(CoapClient&&) = delete;

    // 内部工具函数
    static std::string UintToHexString(const uint8_t* data, size_t len);
    static int ResolveAddress(const coap_str_const_t* host, struct sockaddr* dst);
public:
    static void CoapLogHook(coap_log_t level, const char* msg);
    static coap_response_t StaticResponseHandler(coap_session_t* session, const coap_pdu_t* sent,
                                     const coap_pdu_t* received, const coap_mid_t mid);

    // Token跟踪工具
    void TrackNewToken(size_t tokenLen, const uint8_t* token);
    bool TrackCheckToken(const coap_bin_const_t* token) const;
    void TrackFlushToken(const coap_bin_const_t* token);
    void ClearAllTrackToken();
    bool FindTrackTokenIndex(const coap_bin_const_t* token, size_t& index) const;
    void RemoveTrackToken(size_t index);

    // libcoap底层封装
    int32_t InitializeContext();
    int32_t CreateSession(const std::string& uri, coap_context_t* ctx, coap_session_t** outSession);
    int32_t FillUriOptions(coap_optlist_t** optList, const std::string& uri);
    void FillBlockOption(coap_optlist_t** optList);
    coap_pdu_t* BuildRequestPdu(coap_context_t* ctx, coap_session_t* session,
                                CoapRequestMethod method, CoapRequestType type,
                                uint8_t*& payloadData, size_t& dataLen);
    uint8_t* CreatePayloadData(size_t& dataLen);
    int32_t SendRequestPdu(coap_context_t* ctx, coap_session_t* session,
                           CoapRequestMethod method, CoapRequestType type);
    void ProcessResponseLoop(coap_context_t* ctx, coap_session_t* session,
                             CoapRequestMethod method, CoapRequestType type);
    void FillRequestResult(CoapResponse& response);
    void ReleaseRequestResource(coap_context_t* ctx, coap_session_t* session);
    void FreeXmitData(void* ptr);
    static CoapClient* FindClientByToken(const std::string& tokenHex);
    static CoapResponse BuildCoapResponse(coap_session_t* session, const coap_pdu_t* received,
                                          coap_mid_t mid, const std::string& tokenHex);
    void UpdateBlockAndTokenState(const coap_pdu_t* received, const coap_bin_const_t* token);
    void UpdateObserveState(const coap_pdu_t* received, int32_t code);
    void DispatchResponse(const CoapResponse& response);

    // 单次请求临时参数
    std::string targetUri_;
    ContentFormat format_;
    uint16_t port_;
    uint32_t waitSec_;
    uint32_t obsSec_;
    uint8_t repeatCnt_;
    std::string textPayload_;
    std::vector<uint8_t> binPayload_;
    std::vector<uint8_t> baseToken_;
    std::vector<uint8_t> customOptBuffer_; // 自定义选项存储
    uint16_t fixedMid_;
    CoapBlockMode blockMode_;
    uint16_t mtu_;
    uint32_t recvBufSize_;
    bool enableObserve_;
    std::list<uint16_t> registerOptList_;

    // Token跟踪数组
    TrackToken* trackedTokens_;
    size_t trackedTokensCount_;
    std::string currentTokenHex_;

    // 运行时状态
    std::mutex callbackMtx_;
    std::function<void(CoapResponse&)> asyncCallback_;
    CoapResponse syncRespCache_;
    bool waitResponse_;
    bool obsStarted_;
    uint32_t obsMs_;
    uint32_t obsMsReset_;
    bool doingBlockRecv_;
    bool isMulticast_;
    bool readyFlag_;
    bool quitFlag_;
    uint32_t repeatDelayMs_;

    // 全局静态映射：HexToken -> CoapClient实例，多请求匹配回调
    static std::unordered_map<std::string, CoapClient*> g_tokenClientMap;
    static std::mutex g_globalMapMtx;
public:
    static bool g_coapGlobalInited;
    static std::mutex g_coapInitMtx;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // IOTC_COAP_CLIENT_H
