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

#ifndef SPEKE_TRANSFER_FACTORY_H
#define SPEKE_TRANSFER_FACTORY_H

#include <memory>
#include "speke_transfer_layer.h"
#include "speke_request.h"
#include "speke_entity.h"

namespace OHOS {
namespace IotcManagement {

class AdvBleRequest;

class SpekeTransferFactory {
public:
    /**
     * 获取对应类型的传出层
     *
     * @param spekeRequest 请求参数
     * @param request 增强蓝牙请求数据
     * @return 传输层对象
     */
    static std::shared_ptr<SpekeTransferLayer> GetSpekeTransferLayer(std::shared_ptr<SpekeRequest> spekeRequest,
        std::shared_ptr<AdvBleRequest> request);

private:
    SpekeTransferFactory() = default;
    ~SpekeTransferFactory() = default;

    SpekeTransferFactory(const SpekeTransferFactory&) = delete;
    SpekeTransferFactory& operator=(const SpekeTransferFactory&) = delete;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // SPEKE_TRANSFER_FACTORY_H
