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
#include <atomic>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <netdb.h>
#include <algorithm>
#include <securec.h>
#include "coap_client.h"
/* 移植适配（见 docs/porting-notes.md）：上游在 IOTC_WIFI_SUPPORT 下经
 * wifi_utils.h（wifi_lite C API）取本机 IP；改为可移植的网卡提供方。 */
#include "iot_net_utils.h"

namespace OHOS {
namespace IotcManagement {
namespace {
    constexpr uint32_t DEFAULT_WAIT_SEC = 60;
    constexpr uint32_t DEFAULT_OBS_SEC = 60;
    constexpr uint8_t DEFAULT_REPEAT = 3;
    constexpr uint16_t DEFAULT_PORT = 5683;
    constexpr uint16_t DEFAULT_MTU = 1152;
    constexpr uint32_t DEFAULT_RECV_BUF = 4096;
    constexpr uint32_t DEFAULT_REPEAT_DELAY_MS = 1000;
    constexpr uint32_t IO_STEP_MS = 1000;
    constexpr size_t URI_OPTION_BUFFER_SIZE = 1024;

    std::atomic<uint32_t> g_nextRequestToken {0};

    int32_t CoapUriIntoOptlist(const coap_uri_t& parsedUri, coap_optlist_t** optList)
    {
        // LIBCOAP_VERSION 定义在 third_party/libcoap/include/coap3/coap.h，4003005ULL 对应 4.3.5。
        // coap_uri_into_optlist 需要 libcoap 4.3.5 及以上版本，低版本使用 coap_uri_into_options。
#if defined(LIBCOAP_VERSION) && (LIBCOAP_VERSION >= 4003005ULL)
        return coap_uri_into_optlist(&parsedUri, nullptr, optList, 1) ? 0 : -1;
#else
        uint8_t optionBuffer[URI_OPTION_BUFFER_SIZE] = {};
        return coap_uri_into_options(&parsedUri, nullptr, optList, 1,
            optionBuffer, sizeof(optionBuffer));
#endif
    }
}

// 全局静态资源
std::unordered_map<std::string, CoapClient*> CoapClient::g_tokenClientMap;
std::mutex CoapClient::g_globalMapMtx;
bool CoapClient::g_coapGlobalInited = false;
std::mutex CoapClient::g_coapInitMtx;

static void FreeXmitDataCallback(coap_session_t* session, void* appPtr)
{
    (void)session;
    if (appPtr) coap_free(appPtr);
}

// 全局libcoap一次性初始化
static void CoapGlobalStartup()
{
    std::lock_guard<std::mutex> lock(CoapClient::g_coapInitMtx);
    if (!CoapClient::g_coapGlobalInited) {
        coap_startup();
        coap_set_log_handler(CoapClient::CoapLogHook);
        coap_set_log_level(COAP_LOG_INFO);
        CoapClient::g_coapGlobalInited = true;
        IOTC_LOGI("libcoap global startup success");
    }
}

// 全局释放，业务层程序退出调用一次
void CoapGlobalCleanup()
{
    std::lock_guard<std::mutex> lock(CoapClient::g_coapInitMtx);
    if (CoapClient::g_coapGlobalInited) {
        coap_cleanup();
        CoapClient::g_coapGlobalInited = false;
        IOTC_LOGI("libcoap global cleanup");
    }
}

CoapClient::CoapClient()
    : format_(ContentFormat::PLAIN),
      port_(DEFAULT_PORT),
      waitSec_(DEFAULT_WAIT_SEC),
      obsSec_(DEFAULT_OBS_SEC),
      repeatCnt_(DEFAULT_REPEAT),
      fixedMid_(0),
      blockMode_(CoapBlockMode::BLOCK_USE_LIBCOAP),
      mtu_(DEFAULT_MTU),
      recvBufSize_(DEFAULT_RECV_BUF),
      enableObserve_(false),
      trackedTokens_(nullptr),
      trackedTokensCount_(0),
      waitResponse_(false),
      obsStarted_(false),
      obsMs_(0),
      obsMsReset_(0),
      doingBlockRecv_(false),
      isMulticast_(false),
      readyFlag_(false),
      quitFlag_(false),
      repeatDelayMs_(DEFAULT_REPEAT_DELAY_MS)
{
    CoapGlobalStartup();
}

CoapClient::~CoapClient() noexcept
{
    ClearAllTrackToken();
    ClearOptions();
    ReleaseSession();
    std::lock_guard<std::mutex> lock(g_globalMapMtx);
    auto iter = g_tokenClientMap.find(currentTokenHex_);
    if (iter != g_tokenClientMap.end() && iter->second == this) {
        g_tokenClientMap.erase(iter);
    }
}

void CoapClient::CoapLogHook(coap_log_t level, const char* msg)
{
    switch (level) {
        case COAP_LOG_CRIT:
        case COAP_LOG_ERR:
            IOTC_LOGE("libcoap: %s", msg);
            break;
        case COAP_LOG_WARN:
            IOTC_LOGW("libcoap: %s", msg);
            break;
        case COAP_LOG_INFO:
        case COAP_LOG_NOTICE:
            IOTC_LOGI("libcoap: %s", msg);
            break;
        default:
            break;
    }
}

std::string CoapClient::UintToHexString(const uint8_t* data, size_t len)
{
    if (!data || len == 0) return "";
    std::string res;
    res.reserve(len * 2);
    char buf[3] = {0};
    for (size_t i = 0; i < len; i++) {
        snprintf_s(buf, sizeof(buf), sizeof(buf) - 1, "%02x", data[i]);
        res += buf;
    }
    return res;
}

int CoapClient::ResolveAddress(const coap_str_const_t* host, struct sockaddr* dst)
{
    char hostBuf[256] = {0};
    if (host->length > 0) {
        memcpy_s(hostBuf, sizeof(hostBuf), host->s, host->length);
    } else {
        strcpy_s(hostBuf, sizeof(hostBuf), "localhost");
    }

    struct addrinfo hints = {0};
    struct addrinfo* res = nullptr;
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_DGRAM;

    int ret = getaddrinfo(hostBuf, nullptr, &hints, &res);
    if (ret != 0) return -1;

    int addrLen = -1;
    for (struct addrinfo* p = res; p != nullptr; p = p->ai_next) {
        if (p->ai_family == AF_INET || p->ai_family == AF_INET6) {
            addrLen = static_cast<int>(p->ai_addrlen);
            memcpy_s(dst, sizeof(struct sockaddr_storage), p->ai_addr, addrLen);
            break;
        }
    }
    freeaddrinfo(res);
    return addrLen;
}

void CoapClient::TrackNewToken(size_t tokenLen, const uint8_t* token)
{
    if (tokenLen == 0 || token == nullptr) {
        return;
    }
    TrackToken* newArr = static_cast<TrackToken*>(malloc((trackedTokensCount_ + 1) * sizeof(TrackToken)));
    if (newArr == nullptr) {
        IOTC_LOGE("TrackNewToken malloc failed, trackedTokensCount=%{public}zu", trackedTokensCount_);
        return;
    }
    if (trackedTokensCount_ > 0 && trackedTokens_ != nullptr) {
        memcpy_s(newArr, (trackedTokensCount_ + 1) * sizeof(TrackToken),
                 trackedTokens_, trackedTokensCount_ * sizeof(TrackToken));
    }
    free(trackedTokens_);
    trackedTokens_ = newArr;

    trackedTokens_[trackedTokensCount_].token = coap_new_binary(tokenLen);
    if (trackedTokens_[trackedTokensCount_].token == nullptr) {
        IOTC_LOGE("TrackNewToken create token failed, tokenLen=%{public}zu", tokenLen);
        return;
    }
    memcpy_s(trackedTokens_[trackedTokensCount_].token->s, tokenLen, token, tokenLen);
    trackedTokens_[trackedTokensCount_].observe = enableObserve_;
    trackedTokensCount_++;
}

bool CoapClient::TrackCheckToken(const coap_bin_const_t* token) const
{
    for (size_t i = 0; i < trackedTokensCount_; i++) {
        if (coap_binary_equal(token, trackedTokens_[i].token)) {
            return true;
        }
    }
    return false;
}

void CoapClient::TrackFlushToken(const coap_bin_const_t* token)
{
    size_t index = 0;
    if (!FindTrackTokenIndex(token, index)) {
        return;
    }
    if (trackedTokens_[index].observe && obsStarted_) {
        return;
    }
    RemoveTrackToken(index);
}

bool CoapClient::FindTrackTokenIndex(const coap_bin_const_t* token, size_t& index) const
{
    if (token == nullptr) {
        return false;
    }
    for (size_t i = 0; i < trackedTokensCount_; i++) {
        if (coap_binary_equal(token, trackedTokens_[i].token)) {
            index = i;
            return true;
        }
    }
    return false;
}

void CoapClient::RemoveTrackToken(size_t index)
{
    if (index >= trackedTokensCount_) {
        return;
    }
    coap_delete_binary(trackedTokens_[index].token);
    size_t moveCnt = trackedTokensCount_ - index - 1;
    if (moveCnt > 0) {
        memmove_s(&trackedTokens_[index], moveCnt * sizeof(TrackToken),
                  &trackedTokens_[index + 1], moveCnt * sizeof(TrackToken));
    }
    trackedTokensCount_--;
}

void CoapClient::ClearAllTrackToken()
{
    for (size_t i = 0; i < trackedTokensCount_; i++) {
        coap_delete_binary(trackedTokens_[i].token);
    }
    free(trackedTokens_);
    trackedTokens_ = nullptr;
    trackedTokensCount_ = 0;
}

void CoapClient::FreeXmitData(void* ptr)
{
    if (ptr) coap_free(ptr);
}

coap_pdu_t* CoapClient::BuildRequestPdu(coap_context_t* ctx, coap_session_t* session,
                                        CoapRequestMethod method, CoapRequestType type,
                                        uint8_t*& payloadData, size_t& dataLen)
{
    coap_pdu_type_t pduType = (type == CoapRequestType::MESSAGE_CON) ? COAP_MESSAGE_CON : COAP_MESSAGE_NON;
    coap_pdu_code_t pduCode;
    switch (method) {
        case CoapRequestMethod::GET: pduCode = static_cast<coap_pdu_code_t>(COAP_REQUEST_GET); break;
        case CoapRequestMethod::POST: pduCode = static_cast<coap_pdu_code_t>(COAP_REQUEST_POST); break;
        case CoapRequestMethod::PUT: pduCode = static_cast<coap_pdu_code_t>(COAP_REQUEST_PUT); break;
        case CoapRequestMethod::DELETE: pduCode = static_cast<coap_pdu_code_t>(COAP_REQUEST_DELETE); break;
        default: return nullptr;
    }
    coap_pdu_t* pdu = coap_new_pdu(pduType, pduCode, session);
    if (!pdu) return nullptr;

    // 生成并跟踪Token
    uint8_t tokenBuf[8];
    size_t tokenLen = 0;
    if (!baseToken_.empty()) {
        tokenLen = std::min(baseToken_.size(), sizeof(tokenBuf));
        memcpy_s(tokenBuf, sizeof(tokenBuf), baseToken_.data(), tokenLen);
    } else {
        const uint32_t token = g_nextRequestToken.fetch_add(1, std::memory_order_relaxed) + 1;
        tokenLen = sizeof(token);
        tokenBuf[0] = static_cast<uint8_t>((token >> 24) & 0xFF);
        tokenBuf[1] = static_cast<uint8_t>((token >> 16) & 0xFF);
        tokenBuf[2] = static_cast<uint8_t>((token >> 8) & 0xFF);
        tokenBuf[3] = static_cast<uint8_t>(token & 0xFF);
    }
    TrackNewToken(tokenLen, tokenBuf);
    currentTokenHex_ = UintToHexString(tokenBuf, tokenLen);
    coap_add_token(pdu, tokenLen, tokenBuf);

    // 绑定全局Token映射
    {
        std::lock_guard<std::mutex> lock(g_globalMapMtx);
        g_tokenClientMap[currentTokenHex_] = this;
    }

    // 填充URI Path/Query选项
    coap_optlist_t* optList = nullptr;
    if (FillUriOptions(&optList, targetUri_) < 0) {
        IOTC_LOGE("failed to create CoAP URI options");
        coap_delete_optlist(optList);
        coap_delete_pdu(pdu);
        return nullptr;
    }

    // Content-Format
    if (static_cast<uint32_t>(format_) > 0) {
        uint8_t enc[4];
        size_t elen = coap_encode_var_safe(enc, sizeof(enc), static_cast<uint32_t>(format_));
        coap_insert_optlist(&optList, coap_new_optlist(COAP_OPTION_CONTENT_FORMAT, elen, enc));
    }

    // Observe订阅选项
    if (enableObserve_) {
        uint8_t obsBuf[4];
        size_t obsLen = coap_encode_var_safe(obsBuf, sizeof(obsBuf), COAP_OBSERVE_ESTABLISH);
        coap_insert_optlist(&optList, coap_new_optlist(COAP_OPTION_OBSERVE, obsLen, obsBuf));
        obsMs_ = obsSec_ * 1000;
        obsMsReset_ = 1;
    }

    // 自定义二进制选项
    for (size_t i = 0; i < customOptBuffer_.size();) {
        if (i + 2 > customOptBuffer_.size()) break;
        uint16_t optNum = (customOptBuffer_[i] << 8) | customOptBuffer_[i + 1];
        i += 2;
        if (i + 2 > customOptBuffer_.size()) break;
        uint16_t optLen = (customOptBuffer_[i] << 8) | customOptBuffer_[i + 1];
        i += 2;
        if (i + optLen > customOptBuffer_.size()) break;
        std::vector<uint8_t> val(customOptBuffer_.begin() + i, customOptBuffer_.begin() + i + optLen);
        i += optLen;
        coap_insert_optlist(&optList, coap_new_optlist(optNum, val.size(), val.data()));
    }

    // 块传输选项
    FillBlockOption(&optList);

    if (optList) coap_add_optlist_pdu(pdu, &optList);

    // 填充Payload，libcoap自动释放
    if (dataLen > 0 && payloadData) {
        coap_add_data_large_request(session, pdu, dataLen, payloadData, FreeXmitDataCallback, payloadData);
        payloadData = nullptr;
    }

    // 固定MID
    if (fixedMid_ > 0) coap_pdu_set_mid(pdu, fixedMid_);
    coap_delete_optlist(optList);
    return pdu;
}

int32_t CoapClient::FillUriOptions(coap_optlist_t** optList, const std::string& uri)
{
    coap_uri_t parsedUri;
    std::vector<uint8_t> buf(uri.begin(), uri.end());
    buf.push_back('\0');
    if (coap_split_uri(buf.data(), uri.size(), &parsedUri) != 0) return -1;
    return CoapUriIntoOptlist(parsedUri, optList);
}

void CoapClient::FillBlockOption(coap_optlist_t** optList)
{
    uint8_t enc[4];
    uint16_t optNum;
    size_t payloadTotal = binPayload_.empty() ? textPayload_.size() : binPayload_.size();
    if (payloadTotal == 0) return;

    if (targetUri_.find("GET") != std::string::npos || targetUri_.find("FETCH") != std::string::npos) {
        optNum = COAP_OPTION_BLOCK2;
    } else {
        optNum = COAP_OPTION_BLOCK1;
    }
    // 简化块大小szx=6 (1024字节)
    uint32_t blockVal = (0 << 4) | (1 << 3) | 6;
    size_t elen = coap_encode_var_safe(enc, sizeof(enc), blockVal);
    coap_insert_optlist(optList, coap_new_optlist(optNum, elen, enc));
}

CoapClient* CoapClient::FindClientByToken(const std::string& tokenHex)
{
    std::lock_guard<std::mutex> lock(g_globalMapMtx);
    auto iter = g_tokenClientMap.find(tokenHex);
    if (iter == g_tokenClientMap.end()) {
        return nullptr;
    }
    return iter->second;
}

CoapResponse CoapClient::BuildCoapResponse(coap_session_t* session, const coap_pdu_t* received,
                                           coap_mid_t mid, const std::string& tokenHex)
{
    CoapResponse resp;
    const coap_address_t* remoteAddr = coap_session_get_addr_remote(session);
    if (remoteAddr != nullptr && remoteAddr->addr.sa.sa_family == AF_INET) {
        resp.remoteIp = inet_ntoa(remoteAddr->addr.sin.sin_addr);
    } else {
        resp.remoteIp = "";
    }
    resp.tokenHex = tokenHex;
    resp.mid = mid;
    resp.code = coap_pdu_get_code(received);

    // 提取所有Option
    coap_opt_iterator_t optIter;
    coap_option_iterator_init(received, &optIter, COAP_OPT_ALL);
    while (coap_option_next(&optIter)) {
        resp.optionList.push_back(optIter.number);
    }

    // 读取Payload
    size_t dataLen = 0;
    const uint8_t* data = nullptr;
    if (coap_get_data(received, &dataLen, &data) && dataLen > 0) {
        resp.messageList.emplace_back(reinterpret_cast<const char*>(data), dataLen);
    }
    /* 移植适配（见 docs/porting-notes.md）：LocalCoapClient::Get 靠
     * messageList 的第二个元素向应答 JSON 注入 baseUrl（设备地址，配对必需），
     * 但上游的 BuildCoapResponse 从不放入第二个元素，该机制在上游即失效，
     * 发现结果的 baseUrl 恒为空。这里把应答方 IP 作为第二个元素放入，点亮
     * 上游既有的注入机制；messageList 其余消费方只取首元素（负载），不受影响。 */
    resp.messageList.emplace_back(resp.remoteIp);
    return resp;
}

void CoapClient::UpdateBlockAndTokenState(const coap_pdu_t* received, const coap_bin_const_t* token)
{
    coap_opt_iterator_t blockIter;
    coap_opt_t* blockOpt = coap_check_option(received, COAP_OPTION_BLOCK2, &blockIter);
    if (blockOpt && COAP_OPT_BLOCK_MORE(blockOpt)) {
        doingBlockRecv_ = true;
        return;
    }
    doingBlockRecv_ = false;
    TrackFlushToken(token);
}

void CoapClient::UpdateObserveState(const coap_pdu_t* received, int32_t code)
{
    if (COAP_RESPONSE_CLASS(code) != 2 || !enableObserve_) {
        return;
    }
    coap_opt_iterator_t obsIter;
    if (coap_check_option(received, COAP_OPTION_OBSERVE, &obsIter) && !obsStarted_) {
        obsStarted_ = true;
    }
}

void CoapClient::DispatchResponse(const CoapResponse& response)
{
    {
        std::lock_guard<std::mutex> lock(callbackMtx_);
        if (asyncCallback_) {
            CoapResponse callbackResponse = response;
            asyncCallback_(callbackResponse);
        }
        syncRespCache_ = response;
        waitResponse_ = true;
    }
}

coap_response_t CoapClient::StaticResponseHandler(coap_session_t* session, const coap_pdu_t* sent,
                                                  const coap_pdu_t* received, coap_mid_t mid)
{
    (void)sent;
    coap_bin_const_t token = coap_pdu_get_token(received);
    std::string tokenHex = UintToHexString(token.s, token.length);
    CoapClient* client = FindClientByToken(tokenHex);
    if (client == nullptr) {
        return COAP_RESPONSE_FAIL;
    }

    CoapResponse resp = BuildCoapResponse(session, received, mid, tokenHex);
    client->UpdateBlockAndTokenState(received, &token);
    client->UpdateObserveState(received, resp.code);
    client->DispatchResponse(resp);

    coap_opt_iterator_t optIter;
    bool isObserveResp = coap_check_option(received, COAP_OPTION_OBSERVE, &optIter) != nullptr;
    client->readyFlag_ = !(client->enableObserve_ && isObserveResp);
    return COAP_RESPONSE_OK;
}

int32_t CoapClient::CreateSession(const std::string& uri, coap_context_t* ctx, coap_session_t** outSession)
{
    coap_uri_t parsedUri;
    std::vector<uint8_t> buf(uri.begin(), uri.end());
    buf.push_back('\0');
    if (coap_split_uri(buf.data(), uri.size(), &parsedUri) != 0) return -1;

    coap_address_t dstAddr;
    coap_address_init(&dstAddr);
    int addrLen = ResolveAddress(&parsedUri.host, &dstAddr.addr.sa);
    if (addrLen < 0) return -1;
    dstAddr.size = static_cast<socklen_t>(addrLen);
    uint16_t realPort = parsedUri.port ? parsedUri.port : port_;
    dstAddr.addr.sin.sin_port = htons(realPort);

    coap_proto_t proto = COAP_PROTO_UDP;
    const bool isMulticast = coap_is_mcast(&dstAddr);
    coap_address_t localAddr;
    const coap_address_t* localAddrPtr = nullptr;
    if (isMulticast) {
        /* 移植适配：原为 WifiUtils::GetInstance().GetConnectionWifiIp()，且仅在
         * IOTC_WIFI_SUPPORT 下生效；现对 Wi-Fi 与以太网统一取本机 IP。 */
        const std::string localIp = IotNetUtils::GetLocalIp();
        coap_address_init(&localAddr);
        localAddr.addr.sin.sin_family = AF_INET;
        localAddr.addr.sin.sin_port = 0; // Let the system allocate the ephemeral port.
        localAddr.size = sizeof(localAddr.addr.sin);
        if (localIp.empty() || inet_pton(AF_INET, localIp.c_str(),
            &localAddr.addr.sin.sin_addr) != 1) {
            return -1;
        }
        localAddrPtr = &localAddr;
    }
    coap_session_t* session = coap_new_client_session(ctx, localAddrPtr, &dstAddr, proto);
    if (!session) return -1;
    coap_session_set_app_data(session, this);
    coap_session_set_mtu(session, mtu_);
    coap_fixed_point_t ackTimeout = {static_cast<uint16_t>(waitSec_), 0};
    coap_session_set_ack_timeout(session, ackTimeout);
    *outSession = session;
    isMulticast_ = isMulticast;
    return 0;
}

uint8_t* CoapClient::CreatePayloadData(size_t& dataLen)
{
    dataLen = 0;
    const uint8_t* payload = nullptr;
    size_t payloadLen = 0;
    if (!textPayload_.empty()) {
        payload = reinterpret_cast<const uint8_t*>(textPayload_.data());
        payloadLen = textPayload_.size();
    } else if (!binPayload_.empty()) {
        payload = binPayload_.data();
        payloadLen = binPayload_.size();
    }
    if (payload == nullptr || payloadLen == 0) {
        return nullptr;
    }

    dataLen = payloadLen;
    uint8_t* sendData = static_cast<uint8_t*>(coap_malloc(dataLen));
    if (sendData == nullptr) {
        IOTC_LOGE("CreatePayloadData malloc failed, dataLen=%{public}zu", dataLen);
        return nullptr;
    }
    if (memcpy_s(sendData, dataLen, payload, payloadLen) != EOK) {
        IOTC_LOGE("CreatePayloadData memcpy failed, dataLen=%{public}zu", dataLen);
        FreeXmitData(sendData);
        return nullptr;
    }
    return sendData;
}

int32_t CoapClient::SendRequestPdu(coap_context_t* ctx, coap_session_t* session,
                                   CoapRequestMethod method, CoapRequestType type)
{
    size_t dataLen = 0;
    uint8_t* sendData = CreatePayloadData(dataLen);
    if (dataLen > 0 && sendData == nullptr) {
        return -1;
    }

    coap_pdu_t* pdu = BuildRequestPdu(ctx, session, method, type, sendData, dataLen);
    if (pdu == nullptr) {
        IOTC_LOGE("BuildRequestPdu failed");
        FreeXmitData(sendData);
        return -1;
    }

    coap_mid_t mid = coap_send(session, pdu);
    // coap_send() owns and releases the PDU, including large-request payload data.
    pdu = nullptr;
    if (mid == COAP_INVALID_MID) {
        IOTC_LOGE("coap_send failed");
        return -1;
    }
    return 0;
}

void CoapClient::ProcessResponseLoop(coap_context_t* ctx, coap_session_t* session,
                                     CoapRequestMethod method, CoapRequestType type)
{
    uint32_t remainWaitMs = waitSec_ * 1000;
    uint8_t retry = 0;
    /* 移植适配（见 docs/porting-notes.md）：组播请求可能收到多台
     * 设备的应答（RFC 7252 第 8 节），而 libcoap 每次 io 处理只读一个数据报。
     * 上游在首个应答后立即退出循环，后续应答随会话销毁被丢弃——同网络里的
     * 第二台设备（响应顺序固定时）永远发现不了。组播请求改为在等待窗口内
     * 持续收集所有应答；单播请求保持上游行为（首个应答即结束）。 */
    const bool collectAllResponses = isMulticast_;
    while (!quitFlag_ && (collectAllResponses ? remainWaitMs > 0 : retry < repeatCnt_)) {
        uint32_t timeout = obsMs_ ? std::min(remainWaitMs, obsMs_) : remainWaitMs;
        timeout = std::min(timeout, repeatDelayMs_);
        int ioRet = coap_io_process(ctx, std::min(timeout, IO_STEP_MS));
        if (ioRet < 0) {
            break;
        }
        if (waitResponse_) {
            if (!collectAllResponses) {
                break;
            }
            /* 组播：waitResponse_ 保持为真（它同时是「已有应答、不需要超时
             * 兜底回调」的标志，见 RequestWithCallback），继续读下一台设备。 */
        }
        if (static_cast<uint32_t>(ioRet) >= remainWaitMs) {
            break;
        }
        remainWaitMs -= static_cast<uint32_t>(ioRet);
        retry++;
        if (type == CoapRequestType::MESSAGE_NON) {
            continue;
        }
        if (SendRequestPdu(ctx, session, method, type) != 0) {
            break;
        }
    }
}

void CoapClient::FillRequestResult(CoapResponse& response)
{
    if (waitResponse_) {
        response = syncRespCache_;
        return;
    }
    response.code = -1;
    response.messageList.emplace_back("Timeout");
}

void CoapClient::ReleaseRequestResource(coap_context_t* ctx, coap_session_t* session)
{
    ClearAllTrackToken();
    if (session != nullptr) {
        coap_session_release(session);
    }
    if (ctx != nullptr) {
        coap_free_context(ctx);
    }
    {
        std::lock_guard<std::mutex> lock(g_globalMapMtx);
        auto iter = g_tokenClientMap.find(currentTokenHex_);
        if (iter != g_tokenClientMap.end() && iter->second == this) {
            g_tokenClientMap.erase(iter);
        }
    }
}

int32_t CoapClient::Request(const std::string& coapUri, CoapRequestMethod method,
                            CoapRequestType type, CoapResponse& response)
{
    targetUri_ = coapUri;
    quitFlag_ = false;
    readyFlag_ = false;
    waitResponse_ = false;
    obsMsReset_ = 1;

    // 独立上下文，单次请求销毁
    coap_context_t* ctx = coap_new_context(nullptr);
    if (!ctx) {
        IOTC_LOGE("coap_new_context failed");
        return -1;
    }
    coap_context_set_block_mode(ctx, static_cast<uint32_t>(blockMode_));
    coap_register_response_handler(ctx, StaticResponseHandler);
    coap_session_t* session = nullptr;
    int32_t ret = CreateSession(coapUri, ctx, &session);
    if (ret != 0) {
        ReleaseRequestResource(ctx, session);
        return ret;
    }

    if (SendRequestPdu(ctx, session, method, type) != 0) {
        ReleaseRequestResource(ctx, session);
        return -1;
    }

    ProcessResponseLoop(ctx, session, method, type);
    FillRequestResult(response);
    ReleaseRequestResource(ctx, session);
    return 0;
}

int32_t CoapClient::RequestWithCallback(const std::string& coapUri, CoapRequestMethod method,
                                         CoapRequestType type, std::function<void(CoapResponse&)> callback)
{
    {
        std::lock_guard<std::mutex> lock(callbackMtx_);
        asyncCallback_ = callback;
    }
    CoapResponse tmp;
    int32_t ret = Request(coapUri, method, type, tmp);
    if (ret == 0 && !waitResponse_ && callback) {
        callback(tmp);
    }
    return ret;
}

// 配置接口实现
void CoapClient::SetFormat(ContentFormat format) { format_ = format; }
void CoapClient::SetPort(uint16_t port) { port_ = port; }
void CoapClient::SetWaitSecond(uint32_t waitSecond) { waitSec_ = waitSecond; }
void CoapClient::SetObserve(uint32_t obsSecond) { obsSec_ = obsSecond; enableObserve_ = true; }
void CoapClient::SetRepeatCount(uint8_t repeatCount) { repeatCnt_ = repeatCount; }
void CoapClient::SetPayload(const std::string& text) { textPayload_ = text; binPayload_.clear(); }
void CoapClient::SetPayloadBinary(const std::vector<uint8_t>& bin) { binPayload_ = bin; textPayload_.clear(); }
void CoapClient::SetToken(const std::vector<uint8_t>& tokenRaw) { baseToken_ = tokenRaw; }
void CoapClient::SetMid(uint16_t mid) { fixedMid_ = mid; }
void CoapClient::SetBlockMode(CoapBlockMode mode) { blockMode_ = mode; }
void CoapClient::SetMtu(uint16_t mtu) { mtu_ = mtu; }
void CoapClient::SetRecvBufSize(uint32_t bufSize) { recvBufSize_ = bufSize; }

void CoapClient::AddOption(uint16_t optNum, const std::string& strVal)
{
    uint16_t len = static_cast<uint16_t>(strVal.size());
    customOptBuffer_.push_back((optNum >> 8) & 0xFF);
    customOptBuffer_.push_back(optNum & 0xFF);
    customOptBuffer_.push_back((len >> 8) & 0xFF);
    customOptBuffer_.push_back(len & 0xFF);
    customOptBuffer_.insert(customOptBuffer_.end(), strVal.begin(), strVal.end());
}

void CoapClient::AddOption(uint16_t optNum, uint32_t numVal)
{
    uint8_t enc[4];
    size_t elen = coap_encode_var_safe(enc, sizeof(enc), numVal);
    customOptBuffer_.push_back((optNum >> 8) & 0xFF);
    customOptBuffer_.push_back(optNum & 0xFF);
    customOptBuffer_.push_back((elen >> 8) & 0xFF);
    customOptBuffer_.push_back(elen & 0xFF);
    customOptBuffer_.insert(customOptBuffer_.end(), enc, enc + elen);
}

void CoapClient::AddBinaryOption(uint16_t optNum, const std::vector<uint8_t>& binVal)
{
    uint16_t len = static_cast<uint16_t>(binVal.size());
    customOptBuffer_.push_back((optNum >> 8) & 0xFF);
    customOptBuffer_.push_back(optNum & 0xFF);
    customOptBuffer_.push_back((len >> 8) & 0xFF);
    customOptBuffer_.push_back(len & 0xFF);
    customOptBuffer_.insert(customOptBuffer_.end(), binVal.begin(), binVal.end());
}

void CoapClient::RegisterOption(uint16_t optNum)
{
    registerOptList_.push_back(optNum);
}

void CoapClient::ClearOptions()
{
    targetUri_.clear();
    textPayload_.clear();
    binPayload_.clear();
    customOptBuffer_.clear();
    baseToken_.clear();
    registerOptList_.clear();
    format_ = ContentFormat::PLAIN;
    fixedMid_ = 0;
    enableObserve_ = false;
    obsStarted_ = false;
    currentTokenHex_.clear();
}

void CoapClient::ReleaseSession()
{
    ClearAllTrackToken();
}

} // namespace IotcManagement
} // namespace OHOS
