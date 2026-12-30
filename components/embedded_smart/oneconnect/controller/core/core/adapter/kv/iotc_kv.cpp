/*
 * Copyright (c) 2024-2026 Huawei Device Co., Ltd.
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

#include "iotc_kv.h"

#include <algorithm>
#include <cstdint>
#include <limits>

#include "iotc_constants.h"
#include "iotc_kv_backend.h"
#include "iotc_kv_root.h"
#include "iotc_log.h"

namespace OHOS {
namespace IotcManagement {
namespace {

constexpr const char *INDEX_KEY = ".kv_index";

bool HasBackendContract(const IotcKvBackendOps &ops)
{
    return ops.init != nullptr && ops.deinit != nullptr && ops.set != nullptr && ops.get != nullptr &&
        ops.getLen != nullptr && ops.del != nullptr;
}

} // namespace

IotcKvStore::IotcKvStore()
    : isInit_(false), backendOps_(nullptr), backendContext_(nullptr)
{
}

IotcKvStore::~IotcKvStore()
{
    (void)DeInit();
}

bool IotcKvStore::IsValidName(const std::string &name, uint32_t maxLen) const
{
    if (name.empty() || name.size() > maxLen || name == "." || name == ".." || name == INDEX_KEY) {
        return false;
    }
    return std::none_of(name.begin(), name.end(), [](unsigned char ch) {
        return ch == '/' || ch == '\\' || ch < 0x20 || ch == 0x7f;
    });
}

bool IotcKvStore::CheckIsInitLocked() const
{
    if (!isInit_ || backendOps_ == nullptr || backendContext_ == nullptr) {
        IOTC_LOGE("kv not init");
        return false;
    }
    return true;
}

int32_t IotcKvStore::MapBackendResult(int32_t result, int32_t operationError)
{
    if (result == IOTC_KV_BACKEND_OK) {
        return CommonConstants::COMMON_SUCCESS;
    }
    if (result == IOTC_KV_BACKEND_INVALID_ARGUMENT) {
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }
    return operationError;
}

int32_t IotcKvStore::Init(const std::string &tag)
{
    std::lock_guard<std::mutex> lock(kvMtx_);
    if (!IsValidName(tag, MAX_TAG_LEN)) {
        IOTC_LOGE("invalid kv tag");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }
    if (isInit_) {
        return tag == tag_ ? CommonConstants::COMMON_SUCCESS : CommonConstants::IOTC_ADAPTER_KV_ERR_INIT;
    }

    const IotcKvBackendOps &ops = GetIotcKvBackendOps();
    if (!HasBackendContract(ops)) {
        IOTC_LOGE("invalid kv backend contract");
        return CommonConstants::IOTC_ADAPTER_KV_ERR_INIT;
    }
    tag_ = tag;
    backendOps_ = &ops;
    return InitBackendLocked();
}

/*
 * 建立/重建后端上下文并按当前根重载索引。
 *
 * 移植适配（延续「根目录运行期可配」）：长生命周期的 KV 存储
 * （如设备信息库）在首次使用时绑定当时的根目录；此后 SetKvRootDir 换根
 * （测试里每个用例换一个临时根；控制中枢应用运行期不会换），原实现的绑定不再
 * 更新，旧根被清理后读写必然失败——配对 e2e 里表现为第五个用例的会话
 * 落盘失败。EnsureBackendReadyLocked 在每个操作前比对当前根，变了就
 * 重建后端上下文、按新根重载键索引。
 */
int32_t IotcKvStore::InitBackendLocked()
{
    void *context = nullptr;
    int32_t result = backendOps_->init(tag_.c_str(), &context);
    if (result != IOTC_KV_BACKEND_OK || context == nullptr) {
        IOTC_LOGE("kv backend init failed, result:%{public}d", result);
        if (context != nullptr) {
            backendOps_->deinit(context);
        }
        backendOps_ = nullptr;
        tag_.clear();
        keys_.clear();
        return MapBackendResult(result, CommonConstants::IOTC_ADAPTER_KV_ERR_INIT);
    }

    backendContext_ = context;
    keys_.clear();
    int32_t ret = LoadIndexFileLocked();
    if (ret != CommonConstants::COMMON_SUCCESS) {
        backendOps_->deinit(backendContext_);
        backendContext_ = nullptr;
        backendOps_ = nullptr;
        tag_.clear();
        keys_.clear();
        return ret;
    }
    boundRoot_ = IotcKvGetRootDir();
    isInit_ = true;
    return CommonConstants::COMMON_SUCCESS;
}

int32_t IotcKvStore::EnsureBackendReadyLocked()
{
    if (!CheckIsInitLocked()) {
        return CommonConstants::IOTC_ADAPTER_KV_ERR_INIT;
    }
    if (IotcKvGetRootDir() == boundRoot_) {
        return CommonConstants::COMMON_SUCCESS;
    }
    IOTC_LOGI("kv root changed; rebind backend, tag:%{public}s", tag_.c_str());
    backendOps_->deinit(backendContext_);
    backendContext_ = nullptr;
    isInit_ = false;
    keys_.clear();
    boundRoot_.clear();
    return InitBackendLocked();
}

int32_t IotcKvStore::LoadIndexFileLocked()
{
    uint32_t indexLen = 0;
    int32_t result = backendOps_->getLen(backendContext_, INDEX_KEY, &indexLen);
    if (result == IOTC_KV_BACKEND_NOT_FOUND) {
        return CommonConstants::COMMON_SUCCESS;
    }
    if (result != IOTC_KV_BACKEND_OK || indexLen > MAX_INDEX_LEN) {
        IOTC_LOGE("get kv index length failed, result:%{public}d len:%{public}u", result, indexLen);
        return CommonConstants::IOTC_ADAPTER_KV_ERR_STAT_FILE;
    }
    if (indexLen == 0) {
        return CommonConstants::COMMON_SUCCESS;
    }

    std::string content(indexLen, '\0');
    uint32_t actualLen = indexLen;
    result = backendOps_->get(backendContext_, INDEX_KEY, reinterpret_cast<uint8_t *>(&content[0]), &actualLen);
    if (result != IOTC_KV_BACKEND_OK || actualLen != indexLen) {
        IOTC_LOGE("read kv index failed, result:%{public}d", result);
        return CommonConstants::IOTC_ADAPTER_KV_ERR_GET_ITEM;
    }

    bool indexChanged = false;
    size_t pos = 0;
    while (pos < content.size()) {
        size_t newlinePos = content.find('\n', pos);
        size_t end = newlinePos == std::string::npos ? content.size() : newlinePos;
        std::string key = content.substr(pos, end - pos);
        if (key.empty() || !IsValidName(key, MAX_KEY_LEN)) {
            IOTC_LOGE("invalid key in kv index");
            return CommonConstants::IOTC_ADAPTER_KV_ERR_INIT;
        }
        if (std::find(keys_.begin(), keys_.end(), key) != keys_.end()) {
            indexChanged = true;
        } else {
            uint32_t valueLen = 0;
            result = backendOps_->getLen(backendContext_, key.c_str(), &valueLen);
            if (result == IOTC_KV_BACKEND_OK) {
                keys_.push_back(key);
            } else if (result == IOTC_KV_BACKEND_NOT_FOUND) {
                indexChanged = true;
            } else {
                return CommonConstants::IOTC_ADAPTER_KV_ERR_STAT_FILE;
            }
        }
        if (newlinePos == std::string::npos) {
            indexChanged = true;
            break;
        }
        pos = newlinePos + 1;
        if (pos == content.size()) {
            break;
        }
    }
    return indexChanged ? SaveIndexFileLocked() : CommonConstants::COMMON_SUCCESS;
}

int32_t IotcKvStore::SaveIndexFileLocked()
{
    if (keys_.empty()) {
        int32_t result = backendOps_->del(backendContext_, INDEX_KEY);
        return (result == IOTC_KV_BACKEND_OK || result == IOTC_KV_BACKEND_NOT_FOUND) ?
            CommonConstants::COMMON_SUCCESS : CommonConstants::IOTC_ADAPTER_KV_ERR_DEL_FILE;
    }

    std::string content;
    for (const auto &key : keys_) {
        if (content.size() + key.size() + 1 > MAX_INDEX_LEN) {
            return CommonConstants::IOTC_ADAPTER_KV_ERR_SET_ITEM;
        }
        content += key;
        content += '\n';
    }
    int32_t result = backendOps_->set(backendContext_, INDEX_KEY,
        reinterpret_cast<const uint8_t *>(content.data()), static_cast<uint32_t>(content.size()));
    return MapBackendResult(result, CommonConstants::IOTC_ADAPTER_KV_ERR_SET_ITEM);
}

int32_t IotcKvStore::SetValue(const std::string &key, const std::string &value)
{
    std::lock_guard<std::mutex> lock(kvMtx_);
    if (!IsValidName(key, MAX_KEY_LEN) || value.empty() || value.size() > std::numeric_limits<uint32_t>::max()) {
        IOTC_LOGE("invalid kv set parameter");
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }
    int32_t ready = EnsureBackendReadyLocked();
    if (ready != CommonConstants::COMMON_SUCCESS) {
        return ready;
    }

    int32_t result = backendOps_->set(backendContext_, key.c_str(),
        reinterpret_cast<const uint8_t *>(value.data()), static_cast<uint32_t>(value.size()));
    if (result != IOTC_KV_BACKEND_OK) {
        return MapBackendResult(result, CommonConstants::IOTC_ADAPTER_KV_ERR_SET_ITEM);
    }
    if (std::find(keys_.begin(), keys_.end(), key) != keys_.end()) {
        return CommonConstants::COMMON_SUCCESS;
    }

    keys_.push_back(key);
    int32_t ret = SaveIndexFileLocked();
    if (ret != CommonConstants::COMMON_SUCCESS) {
        keys_.pop_back();
        (void)backendOps_->del(backendContext_, key.c_str());
    }
    return ret;
}

int32_t IotcKvStore::ReadValueLocked(const std::string &key, std::string &value) const
{
    uint32_t valueLen = 0;
    int32_t result = backendOps_->getLen(backendContext_, key.c_str(), &valueLen);
    if (result != IOTC_KV_BACKEND_OK) {
        return MapBackendResult(result, CommonConstants::IOTC_ADAPTER_KV_ERR_GET_ITEM);
    }
    if (valueLen == 0) {
        value.clear();
        return CommonConstants::COMMON_SUCCESS;
    }
    std::string content(valueLen, '\0');
    uint32_t actualLen = valueLen;
    result = backendOps_->get(backendContext_, key.c_str(), reinterpret_cast<uint8_t *>(&content[0]), &actualLen);
    if (result != IOTC_KV_BACKEND_OK || actualLen != valueLen) {
        return MapBackendResult(result, CommonConstants::IOTC_ADAPTER_KV_ERR_GET_ITEM);
    }
    value.swap(content);
    return CommonConstants::COMMON_SUCCESS;
}

int32_t IotcKvStore::GetValue(const std::string &key, std::string &value)
{
    std::lock_guard<std::mutex> lock(kvMtx_);
    if (!IsValidName(key, MAX_KEY_LEN)) {
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }
    int32_t ready = EnsureBackendReadyLocked();
    if (ready != CommonConstants::COMMON_SUCCESS) {
        return ready;
    }
    return ReadValueLocked(key, value);
}

int32_t IotcKvStore::GetLen(const std::string &key, uint32_t *len)
{
    std::lock_guard<std::mutex> lock(kvMtx_);
    if (len == nullptr || !IsValidName(key, MAX_KEY_LEN)) {
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }
    *len = 0;
    int32_t ready = EnsureBackendReadyLocked();
    if (ready != CommonConstants::COMMON_SUCCESS) {
        return ready;
    }
    int32_t result = backendOps_->getLen(backendContext_, key.c_str(), len);
    return MapBackendResult(result, CommonConstants::IOTC_ADAPTER_KV_ERR_STAT_FILE);
}

int32_t IotcKvStore::DelValue(const std::string &key)
{
    std::lock_guard<std::mutex> lock(kvMtx_);
    if (!IsValidName(key, MAX_KEY_LEN)) {
        return CommonConstants::COMMON_PARAMETER_INVALID;
    }
    int32_t ready = EnsureBackendReadyLocked();
    if (ready != CommonConstants::COMMON_SUCCESS) {
        return ready;
    }
    int32_t result = backendOps_->del(backendContext_, key.c_str());
    if (result != IOTC_KV_BACKEND_OK) {
        return MapBackendResult(result, CommonConstants::IOTC_ADAPTER_KV_ERR_DEL_FILE);
    }
    auto iter = std::find(keys_.begin(), keys_.end(), key);
    if (iter == keys_.end()) {
        return CommonConstants::COMMON_SUCCESS;
    }
    keys_.erase(iter);
    return SaveIndexFileLocked();
}

int32_t IotcKvStore::Clean()
{
    std::lock_guard<std::mutex> lock(kvMtx_);
    int32_t ready = EnsureBackendReadyLocked();
    if (ready != CommonConstants::COMMON_SUCCESS) {
        return ready;
    }

    int32_t firstError = CommonConstants::COMMON_SUCCESS;
    std::vector<std::string> remaining;
    for (const auto &key : keys_) {
        int32_t result = backendOps_->del(backendContext_, key.c_str());
        if (result != IOTC_KV_BACKEND_OK && result != IOTC_KV_BACKEND_NOT_FOUND) {
            remaining.push_back(key);
            if (firstError == CommonConstants::COMMON_SUCCESS) {
                firstError = CommonConstants::IOTC_ADAPTER_KV_ERR_DEL_FILE;
            }
        }
    }
    keys_.swap(remaining);
    int32_t indexResult = SaveIndexFileLocked();
    return firstError != CommonConstants::COMMON_SUCCESS ? firstError : indexResult;
}

int32_t IotcKvStore::GetAllKeys(std::vector<std::string> &keys)
{
    std::lock_guard<std::mutex> lock(kvMtx_);
    int32_t ready = EnsureBackendReadyLocked();
    if (ready != CommonConstants::COMMON_SUCCESS) {
        return ready;
    }
    keys = keys_;
    return CommonConstants::COMMON_SUCCESS;
}

int32_t IotcKvStore::DeInit()
{
    std::lock_guard<std::mutex> lock(kvMtx_);
    if (backendOps_ != nullptr && backendContext_ != nullptr) {
        backendOps_->deinit(backendContext_);
    }
    backendContext_ = nullptr;
    backendOps_ = nullptr;
    tag_.clear();
    keys_.clear();
    isInit_ = false;
    return CommonConstants::COMMON_SUCCESS;
}

bool IotcKvStore::IsInit()
{
    std::lock_guard<std::mutex> lock(kvMtx_);
    return isInit_;
}

} // namespace IotcManagement
} // namespace OHOS
