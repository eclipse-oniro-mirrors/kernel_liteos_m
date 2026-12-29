/*
 * Copyright (c) 2026 OneConnect Project Contributors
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

/*
 * 媒体通道的令牌测试。令牌由配对凭据里的 authCode 派生：控制中枢和设备各算一次，
 * 相等才放行（约定见 docs/contracts/snapshot-image.md 第 4 节）。
 * 两个核对值写在约定里，两边的实现各用它们核对自己的计算。
 */

#include "oneconnect_media_token.h"

#include <gtest/gtest.h>

namespace OHOS {
namespace IotcManagement {
namespace tests {

TEST(MediaTokenTest, DerivesTheReferenceTokenForAuthCode0123456789abcdef)
{
    EXPECT_EQ("20557fd5a953379611ddc86495955120d83ace735d055496a5c7c89f468568ec",
        DeriveMediaToken("0123456789abcdef"));
}

TEST(MediaTokenTest, DerivesTheReferenceTokenForAuthCodeTest)
{
    EXPECT_EQ("b5554edcc6bce6a8966e86a7abb266b487b664c5c1dfce79918424e270f5a640", DeriveMediaToken("test"));
}

/* 设备的记录里没有配对凭据时，应用靠空的结果认出这种情况，不去取图。 */
TEST(MediaTokenTest, ReturnsAnEmptyTokenWhenTheAuthCodeIsEmpty)
{
    EXPECT_EQ("", DeriveMediaToken(""));
}

} // namespace tests
} // namespace IotcManagement
} // namespace OHOS
