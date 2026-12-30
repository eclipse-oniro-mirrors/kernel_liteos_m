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

#ifndef IOTC_COAP_CONSTANT_H
#define IOTC_COAP_CONSTANT_H

#include <string>

namespace OHOS {
namespace IotcManagement {

/**
 * coap协议通用类
 */
namespace CoapCommon {
/**
 * 服务扫描接口的URI
 */
const std::string API_SERVICE_INFO_URI = "/.well-known/core?st=cloudSetup";
/**
 * oh服务扫描接口的URI
 */
const std::string API_OH_CLOUD_SETUP_INFO_URI = "/.well-known/core?st=ohCloudSetup";
/**
 * oh本地控服务扫描接口的URI
 */
const std::string API_OH_LOCAL_CONTROL_INFO_URI = "/.well-known/core?st=ohLocalControl";

/**
 * 组播地址
 */
const std::string MULTICAST_ADDRESS = "239.238.238.238";

/**
 * 广播地址
 */
const std::string BROADCAST_ADDRESS = "255.255.255.255";

/**
 * 设备 LAN_SEARCH 加入的组播组
 */
const std::string OH_CLOUDSETUP_MCAST_ADDR = "238.100.0.0";

/**
 * 设备 LOCAL_CTL 加入的组播组
 */
const std::string OH_LOCALCTRL_MCAST_ADDR = "238.101.0.0";

/**
 * 默认Coap端口
 */
const int32_t DEFAULT_COAP_PORT = 5683;

/**
 * 中枢Coap端口
 */
const int32_t HOME_CENTER_COAP_PORT = 5685;

/**
 * coap 设备本地控制默认端口
 */
const int32_t LOCAL_CONTROL_PORT = 5686;

const std::string COAP_DATA_CHANGE_RESOURCE = "e2eDataChange";

const std::string COAP_OK_RESPONSE = "{\"errcode\":0}";

const std::string COAP_FAILED_RESPONSE = "{\"errcode\":-1}";

/**
 * coap协议
 */
const std::string COAP_SCHEME = "coap://";

/**
 * 冒号
 */
const std::string COLON = ":";

/**
 * 默认超时时间 5s
 */
const int32_t DEFAULT_COAP_TIMEOUT = 5;

const int32_t CREATE_COAP_SESSION_TIMEOUT = 10;

/**
 * CoAP服务启动/停止状态轮询周期，单位毫秒
 */
constexpr int32_t COAP_SERVER_POLL_PERIOD_MS = 50;

/**
 * 路由桥设备
 */
const std::string IS_BRIDGE = "isBridge";

/**
 * 中枢前装状态
 */
const int32_t HOME_CENTER_INSTALLATION = 1;

const int32_t DEVICE_ID_IS_FROM_CLOUD = 1;

const std::string SPEKE_URL = "/SPEKE";

const std::string SPEKE_V2_URL = "/SPEKE/v2";

const std::string API_CONTROL_DEVICE = "/e2eCtrl";

const std::string API_CLOUD_SETUP = "cloudSetup";

const std::string API_CLOUD_SETUP_V2 = "/CloudSetup/v2";

constexpr int32_t REGISTER_STATUS_READY = 101;

constexpr int32_t REGISTER_STATUS_CONNECT_DEVICE_SUCCESS = 102;

constexpr int32_t REGISTER_STATUS_NETWORK_SET_SUCCESS = 103;

const std::string CLOUD_SETUP_PASSWORD = "password";

const std::string SESSION_INTERFACE_URL = "/.sys/sessMngr";

/**
 * 端口类型:中枢路由的服务端coap端口
 */
const int32_t COAP_SERVER_PORT_HOME_CENTER_ROUTER_TYPE = 2;

/**
 * 端口类型:中枢路由的服务端coap端口
 */
const int32_t COAP_SERVER_PORT_LOCAL_CONTROL_TYPE = 3;

}

enum CoapOptionEnum {
    SESSION_ID = 2048,
    REQUEST_ID = 2050,
    DEVICE_ID = 2051,
    SEQUENCE_NUMBER = 2053,
    PUUID = 2056
};
} // namespace IotcManagement
} // namespace OHOS

#endif // IOTC_COAP_CONSTANT_H
