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

#ifndef SPEKE_TRANSFER_LAYER_H
#define SPEKE_TRANSFER_LAYER_H

#include <string>
#include "inner_callback.h"

namespace OHOS {
namespace IotcManagement {

class SpekeTransferLayer {
public:
    virtual ~SpekeTransferLayer() = default;

    /**
     * 发送数据
     *
     * @param sendData 待发送数据
     * @param callback 发送回调函数
     */
    virtual void Send(const std::string& sendData, std::shared_ptr<TransferResponseCallback> callback) = 0;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // SPEKE_TRANSFER_LAYER_H