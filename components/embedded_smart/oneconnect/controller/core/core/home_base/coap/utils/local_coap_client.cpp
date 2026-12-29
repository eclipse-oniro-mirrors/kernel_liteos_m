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
#include <string>
#include <vector>
#include <utility>
#include <algorithm>
#include <cstdlib>
#include <mutex>
#include "crypto_random.h"
#include "iotc_constants.h"
#include "iotc_kv.h"
#include "iotc_log.h"
#include "local_coap_client.h"
#include "iotc_json_object.h"
#include "iotc_constants.h"

namespace OHOS {
namespace IotcManagement {
namespace {
bool IsSuccessfulCoapCode(int32_t code)
{
    constexpr int32_t COAP_CODE_CLASS_SHIFT = 5;
    constexpr int32_t COAP_SUCCESS_CLASS = 2;
    return (code >> COAP_CODE_CLASS_SHIFT) == COAP_SUCCESS_CLASS;
}
}

namespace {
    constexpr const char *PUUID_KV_TAG = "iot_management_identity";
    constexpr const char *PUUID_KV_KEY = "local_control_odid";
    constexpr size_t PUUID_HEX_LEN = 32;

    bool IsValidPuuid(const std::string& puuid)
    {
        return puuid.size() == PUUID_HEX_LEN;
    }

    std::string LoadOrCreatePuuid()
    {
        IotcKvStore store;
        int32_t ret = store.Init(PUUID_KV_TAG);
        bool kvReady = ret == CommonConstants::COMMON_SUCCESS;
        if (kvReady) {
            std::string puuid;
            ret = store.GetValue(PUUID_KV_KEY, puuid);
            if (ret == CommonConstants::COMMON_SUCCESS && IsValidPuuid(puuid)) {
                IOTC_LOGI("load local-control ODID from KV");
                return puuid;
            }
            if (ret == CommonConstants::COMMON_SUCCESS) {
                IOTC_LOGW("ignore invalid persisted local-control ODID");
            }
        } else {
            IOTC_LOGW("init local-control ODID KV failed %{public}d", ret);
        }

        std::string puuid = CryptoRandom::GenerateRandomHexString(PUUID_HEX_LEN / 2);
        if (!IsValidPuuid(puuid)) {
            IOTC_LOGE("generate local-control ODID failed");
            return "";
        }

        if (kvReady && store.SetValue(PUUID_KV_KEY, puuid) != CommonConstants::COMMON_SUCCESS) {
            IOTC_LOGW("persist local-control ODID failed; retain it for this process");
        } else {
            IOTC_LOGI("create local-control ODID");
        }
        return puuid;
    }

    bool IsCoapSuccessCode(int32_t code)
    {
        // CoAP 2.xx response codes occupy the range 64 (2.00) to 95 (2.31).
        return code >= 64 && code < 96;
    }

    bool IsBroadcastOrMulticast(const std::string& address)
    {
        if (address.empty()) {
            return false;
        }
        if (address.find(CoapCommon::BROADCAST_ADDRESS) != std::string::npos ||
            address.find(CoapCommon::MULTICAST_ADDRESS) != std::string::npos ||
            address.find(CoapCommon::OH_CLOUDSETUP_MCAST_ADDR) != std::string::npos ||
            address.find(CoapCommon::OH_LOCALCTRL_MCAST_ADDR) != std::string::npos ||
            address.find("238.") == 0 ||
            address.find("239.") == 0) {
            return true;
        }
        return false;
    }
}

std::string GetLocalCoapPuuid()
{
    static std::once_flag initFlag;
    static std::string puuid;
    std::call_once(initFlag, []() { puuid = LoadOrCreatePuuid(); });
    return puuid;
}

MyCoapClient::MyCoapClient(std::shared_ptr<CoapInfoBuilder> builder)
    : server_(builder->GetServer()),
      port_(builder->GetPort()),
      uri_(builder->GetUri()),
      reqType_(CoapRequestType::MESSAGE_CON)
{
    const bool broadcastOrMulticast = IsBroadcastOrMulticast(server_);
    if (broadcastOrMulticast) {
        reqType_ = CoapRequestType::MESSAGE_NON;
        SetRepeatCount(1);
    }

    /* 移植适配（见 docs/porting-notes.md）：组播发现的等待窗上限
     * 与扫描间隔（默认 2 秒，见 iotc_device_manager.cpp 的扫描实体）对齐。
     * 官方 builder 的 5 秒会让每轮扫描阻塞 ~10 秒（5683+5686 两个组播窗），
     * 5 轮扫描近一分钟才收尾；2 秒窗足以覆盖同网段设备的应答（组播应答几
     * 乎同时到达），慢设备由轮与轮之间的重试兜底。 */
    uint32_t waitSecond = static_cast<uint32_t>(builder->GetDefaultTimeout());
    if (broadcastOrMulticast) {
        constexpr uint32_t MULTICAST_WAIT_SECOND_CAP = 2;
        waitSecond = std::min(waitSecond, MULTICAST_WAIT_SECOND_CAP);
    }
    SetWaitSecond(waitSecond);
    SetBlockMode(static_cast<CoapBlockMode>(builder->GetBlockMode()));

    std::vector<int32_t> knownOptions = builder->GetKnownOptions();
    for (auto opt : knownOptions) {
        RegisterOption(static_cast<uint16_t>(opt));
    }

    std::vector<std::pair<int32_t, std::string>> options = builder->GetOptions();
    for (const auto& opt : options) {
        if (opt.first == static_cast<int32_t>(CoapOptionEnum::SEQUENCE_NUMBER)) {
            char* end = nullptr;
            uint32_t seq = static_cast<uint32_t>(std::strtoul(opt.second.c_str(), &end, 10));
            if (end != opt.second.c_str() && *end == '\0') {
                AddOption(static_cast<uint16_t>(opt.first), seq);
                continue;
            }
        }
        AddOption(static_cast<uint16_t>(opt.first), opt.second);
    }

    std::vector<uint8_t> mid = builder->GetMid();
    if (!mid.empty()) {
        uint16_t midValue = 0;
        for (size_t i = 0; i < mid.size() && i < sizeof(uint16_t); ++i) {
            midValue = (midValue << 8) | mid[i];
        }
        SetMid(midValue);
    }

    std::vector<uint8_t> token = builder->GetToken();
    if (!token.empty()) {
        SetToken(token);
    }
}

std::string MyCoapClient::BuildUrl()
{
    std::string url = CoapCommon::COAP_SCHEME;
    url += server_;
    url += CoapCommon::COLON;
    url += std::to_string(port_);
    url += uri_;
    return url;
}

void MyCoapClient::Get(std::function<void(const CoapResponse&)> callback)
{
    if (uri_.empty()) {
        CoapResponse rsp;
        rsp.code = -1;
        rsp.messageList.clear();
        if (callback) {
            callback(rsp);
        }
        return;
    }

    std::string url = BuildUrl();
    auto responseCallback = [callback](CoapResponse& rsp) {
        IOTC_LOGD("MyCoapClient::Get response code=%{public}d", rsp.code);
        if (callback) {
            callback(rsp);
        }
    };

    int32_t ret = RequestWithCallback(url, CoapRequestMethod::GET, reqType_, responseCallback);
    if (ret != 0) {
        IOTC_LOGE("MyCoapClient::Get request failed, ret=%{public}d", ret);
        CoapResponse rsp;
        rsp.code = ret;
        rsp.messageList.clear();
        if (callback) {
            callback(rsp);
        }
    }
}

void MyCoapClient::Post(const std::string& payload, ContentFormat format,
    std::function<void(const CoapResponse&)> callback)
{
    if (uri_.empty()) {
        CoapResponse rsp;
        rsp.code = -1;
        rsp.messageList.clear();
        if (callback) {
            callback(rsp);
        }
        return;
    }

    std::string url = BuildUrl();

    SetFormat(format);
    SetPayload(payload);

    auto responseCallback = [callback](CoapResponse& rsp) {
        IOTC_LOGI("MyCoapClient::Post response code=%{public}d", rsp.code);
        if (callback) {
            callback(rsp);
        }
    };

    int32_t ret = RequestWithCallback(url, CoapRequestMethod::POST, reqType_, responseCallback);
    if (ret != 0) {
        IOTC_LOGE("MyCoapClient::Post request failed, ret=%{public}d", ret);
        CoapResponse rsp;
        rsp.code = ret;
        rsp.messageList.clear();
        if (callback) {
            callback(rsp);
        }
    }
}

LocalCoapClient::LocalCoapClient() = default;

LocalCoapClient::~LocalCoapClient() = default;

void LocalCoapClient::Discover(std::shared_ptr<CoapInfoBuilder> builder,
    std::function<void(std::shared_ptr<BaseEntityModel>)> callback)
{
    Get(builder, callback);
}

void LocalCoapClient::Get(std::shared_ptr<CoapInfoBuilder> builder,
    std::function<void(std::shared_ptr<BaseEntityModel>)> callback)
{
    IOTC_LOGI("LocalCoapClient::Get");

    auto myCoapClient = std::unique_ptr<MyCoapClient>(new MyCoapClient(builder));
    if (myCoapClient == nullptr) {
        IOTC_LOGE("LocalCoapClient::Get failed to create MyCoapClient");
        if (callback) {
            auto entity = std::make_shared<BaseEntityModel>();
            entity->errorCode = -1;
            callback(entity);
        }
        return;
    }

    auto parseResponseCallback = [this, builder, callback](const CoapResponse& rsp) {
        if (!callback) {
            return;
        }
        if (rsp.messageList.empty()) {
            auto entity = std::make_shared<BaseEntityModel>();
            entity->errorCode = -1;
            callback(entity);
            return;
        }
        IotcJsonObject* jsonObj = IotcJsonObject::Parse(rsp.messageList.front());
        if (jsonObj == nullptr || jsonObj->GetJsonObject() == nullptr) {
            IOTC_LOGE("LocalCoapClient::Get create jsonObj null");
            if (jsonObj != nullptr) { delete jsonObj; }
            auto errEntity = std::make_shared<BaseEntityModel>();
            errEntity->errorCode = -1;
            callback(errEntity);
            return;
        }       
        
        if (rsp.messageList.size() >= 2) {
            jsonObj->AddString2Obj("baseUrl", *std::next(rsp.messageList.begin(), 1));
        }
        auto entity = builder->MakeResponse(jsonObj->Print2String());
        jsonObj->DeleteJson();
        delete jsonObj;
        if (!entity) {
            entity = std::make_shared<BaseEntityModel>();
        }
        // errorCode is an IOTC business result, not a raw CoAP response code.
        entity->errorCode = IsCoapSuccessCode(rsp.code) ? CommonConstants::COMMON_SUCCESS : rsp.code;
        if (callback) {
            callback(entity);
        }
    };

    myCoapClient->Get(parseResponseCallback);
}

void LocalCoapClient::Post(std::shared_ptr<CoapInfoBuilder> builder,
    std::function<void(std::shared_ptr<BaseEntityModel>)> callback)
{
    IOTC_LOGI("LocalCoapClient::Post");

    auto myCoapClient = std::unique_ptr<MyCoapClient>(new MyCoapClient(builder));
    if (myCoapClient == nullptr) {
        IOTC_LOGE("LocalCoapClient::Post failed to create MyCoapClient");
        if (callback) {
            auto entity = std::make_shared<BaseEntityModel>();
            entity->errorCode = -1;
            callback(entity);
        }
        return;
    }

    std::string request = builder->MakeRequest();
    ContentFormat format = builder->GetFormat();

    auto parseResponseCallback = [this, builder, callback](const CoapResponse& rsp) {
        std::string payload;
        if (!rsp.messageList.empty()) {
            payload = rsp.messageList.front();
        }
        auto entity = builder->MakeResponse(payload);
        if (!entity) {
            entity = std::make_shared<BaseEntityModel>();
        }
        if (IsSuccessfulCoapCode(rsp.code)) {
            entity->errorCode = CommonConstants::COMMON_SUCCESS;
        } else {
            entity->errorCode = rsp.code == CommonConstants::COMMON_SUCCESS ?
                CommonConstants::COMMON_FAILED : rsp.code;
        }
        if (callback) {
            callback(entity);
        }
    };

    myCoapClient->Post(request, format, parseResponseCallback);
}

} // namespace IotcManagement
} // namespace OHOS
