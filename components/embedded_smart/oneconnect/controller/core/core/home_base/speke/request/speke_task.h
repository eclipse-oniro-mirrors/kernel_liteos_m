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

#ifndef SPEKE_TASK_H
#define SPEKE_TASK_H

#include <string>
#include <vector>
#include <memory>
#include "task_base.h"
#include "speke_task_status.h"
#include "operation_parameter.h"
#include "task_feedback.h"
#include "speke_utils.h"
#include "payload_response.h"

namespace OHOS {
namespace IotcManagement {

class SpekeTask : public TaskBase {
public:
    SpekeTask(std::shared_ptr<OperationParameter> operationParameter, std::shared_ptr<TaskFeedback> taskFeedback, bool isClient);

    int32_t DoStart() override;

    void SetPin(const std::string& pin);

    void SetKeyLen(int32_t keyLength);

    bool IsSpekeTask() const override;

protected:
    int32_t ProcessReceived(uint16_t messageCode, const PayloadResponse* payload) override;

private:
    int32_t SendSpekeStartRequest();
    int32_t SendSpekeResponse(const PayloadResponse* payload);
    int32_t SendClientConfirm(const PayloadResponse* payload);
    int32_t SendServerConfirm(const PayloadResponse* payload);
    int32_t VerifyServerConfirm(const PayloadResponse* payload);
    int32_t VerifyProof(const std::vector<uint8_t>& proof);
    std::vector<uint8_t> GenerateProof(const std::vector<uint8_t>& beginChallenge,
        const std::vector<uint8_t>& endChallenge);

    int32_t GenerateSpekeParams();
    int32_t GenerateSessionKey();
    int32_t GenerateOutputKey();

    /* DL SPEKE 私有方法 */
    int32_t GenerateSpekeParamsDl();
    int32_t GenerateSessionKeyDl();
    int32_t GenerateOutputKeyDl();

    /* EC SPEKE 私有方法 */
    int32_t GenerateSpekeParamsEc();
    int32_t GenerateSessionKeyEc();
    int32_t GenerateOutputKeyEc();

    std::string pin_;
    std::vector<uint8_t> salt_;
    std::vector<uint8_t> selfPublicParam_;
    std::vector<uint8_t> selfPrivateParam_;
    std::vector<uint8_t> selfChallenge_;
    std::vector<uint8_t> peerPublicParam_;
    std::vector<uint8_t> peerChallenge_;
    std::vector<uint8_t> hmacKey_;
    int32_t returnKeyLen_;
    bool isClient_;
    SpekeUtils spekeUtil_;
};

} // namespace IotcManagement
} // namespace OHOS

#endif // SPEKE_TASK_H