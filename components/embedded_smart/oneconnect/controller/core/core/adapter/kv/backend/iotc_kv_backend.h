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

#ifndef IOTC_KV_BACKEND_H
#define IOTC_KV_BACKEND_H

#include <cstdint>

namespace OHOS {
namespace IotcManagement {

enum IotcKvBackendResult : int32_t {
    IOTC_KV_BACKEND_OK = 0,
    IOTC_KV_BACKEND_NOT_FOUND,
    IOTC_KV_BACKEND_INVALID_ARGUMENT,
    IOTC_KV_BACKEND_BUFFER_TOO_SMALL,
    IOTC_KV_BACKEND_IO_ERROR,
};

struct IotcKvBackendOps {
    int32_t (*init)(const char *tag, void **context);
    void (*deinit)(void *context);
    int32_t (*set)(void *context, const char *key, const uint8_t *value, uint32_t valueLen);
    int32_t (*get)(void *context, const char *key, uint8_t *value, uint32_t *valueLen);
    int32_t (*getLen)(void *context, const char *key, uint32_t *valueLen);
    int32_t (*del)(void *context, const char *key);
};

// Exactly one backend implementation provides this symbol in a KV-enabled build.
const IotcKvBackendOps &GetIotcKvBackendOps();

} // namespace IotcManagement
} // namespace OHOS

#endif // IOTC_KV_BACKEND_H
