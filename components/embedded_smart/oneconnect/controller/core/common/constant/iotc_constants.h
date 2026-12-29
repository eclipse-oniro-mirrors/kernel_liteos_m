/*
 * Copyright (c) 2024-2024 Huawei Device Co., Ltd.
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

#ifndef IOTC_CONSTANTS_H
#define IOTC_CONSTANTS_H

#include <cstdint>
#include <string>

namespace OHOS {
namespace IotcManagement {

namespace CommonConstants {

constexpr const char* UDID = "udid";
constexpr const char* WIFI_SSID = "wifiSsid";
constexpr const char* WIFI_PWD = "wifiPwd";
constexpr const char* PIN_CODE = "pinCode";
constexpr const char* CONNECT_TYPE = "connectType";
constexpr const char* AUTH_INFO = "authInfo";
constexpr const char* CONNECT_PARAM = "connectParam";
constexpr const char* SERVICE_NAME = "serviceName";
constexpr const char* BODY = "body";
constexpr const char* DATA = "data";
constexpr const char* STATUS = "status";
constexpr const char* NEW_STATUS = "newStatus";
constexpr const char* MTU = "mtu";
constexpr const char* SEQ = "seq";
constexpr const char* VENDOR = "vendor";
constexpr const char* ERR_CODE = "errcode";
constexpr const char* DURATION = "duration";
constexpr const char* SCAN_TYPE = "scanType";
constexpr const char* IS_NEED_BOUND = "isNeedBound";
constexpr const char* IS_NEED_UNBIND = "isNeedUnbind";
constexpr const char* PROD_ID = "prodId";
constexpr const char* SUB_PROD_ID = "subProdId";
constexpr const char* DEVICE_MODEL = "deviceModel";
constexpr const char* MODEL = "model";
constexpr const char* PROTOCOL_VERSION = "protocolVersion";
constexpr const char* PROTOCOL = "protocol";
constexpr const char* PROTOCOL_LEGACY = "protocal";
constexpr const char* RSSI = "rssi";
constexpr const char* DEVICE_SN = "deviceSn";
constexpr const char* SN = "sn";
constexpr const char* MAC = "mac";
constexpr const char* AUTH_CODE_ID = "authCodeId";
constexpr const char* AUTH_CODE = "authCode";
constexpr const char* UID_HASH = "uidHash";
constexpr const char* DEV_ID = "devId";
constexpr const char* AUTH_TYPE = "authType";
constexpr const char* AUTH_PARAM = "authParam";
constexpr const char* BASE_URL = "baseUrl";
constexpr const char* DEV_INFO = "devInfo";
constexpr const char* SESS_ID = "sessId";
constexpr const char* BRIDGE_VERSION = "bridgeVersion";
constexpr const char* FIELD_CHALLENGE = "challenge";
constexpr const char* FIELD_ED_PUBLIC = "epk";
constexpr const char* FIELD_CONFIG_DATA = "kcfData";
constexpr const char* FIELD_SALT = "salt";
constexpr const char* KEY_SESSION_ID = "sessionId";
constexpr const char* KEY_PUUID = "puuid";
constexpr const char* KEY_AUTH_ID = "authId";
constexpr const char* KEY_CMD = "cmd";
constexpr const char* KEY_SECURITY_DATA = "securityData";
constexpr const char* KEY_PAYLOAD = "payload";
constexpr const char* KEY_MESSAGE = "message";
constexpr const char* KEY_VERSION = "version";
constexpr const char* KEY_ERROR_CODE = "errorCode";
constexpr const char* KEY_MIN_VERSION = "minVersion";
constexpr const char* KEY_CURRENT_VERSION = "currentVersion";
constexpr const char* KEY_SUPPORT_VERSION = "supportVersions";
constexpr const char* KEY_OPERATION_CODE = "operationCode";
constexpr const char* KEY_SUPPORT256MOD = "support256mod";
constexpr const char* CMD_NEGO = "NEGO";
constexpr const char* VERSION = "1.0.0";
/** 统一互联 3.0 SPEKE 协议版本 (平坦化报文)。 */
constexpr const char* VERSION_V2 = "2.0";

/** 广播协议版本号：V1 (DL SPEKE) / V2 (EC SPEKE)。与 deviceInfo.protocolVersion 取值一致。 */
constexpr uint32_t PROTOCOL_VERSION_V1 = 1;
constexpr uint32_t PROTOCOL_VERSION_V2 = 2;
constexpr const char* INVALID_STRING = "";
constexpr const char* SERVICE_TYPE = "IOTC_SECURITY";
constexpr const char* EMPTY_STRING = "";
constexpr const char* BUNDLE_NAME = "com.ohos.iotmanagementsvc";
constexpr const char* SERVICE_EXT_ABILITY_NAME = "iotc_management"; // 长度16
constexpr const char* JSON_OBJECT = "{}";

/** 统一互联 3.0 SPEKE 报文字段 (V2 扁平格式)。 */
constexpr const char* KEY_MSG_ID = "msgId";
constexpr const char* KEY_CHALLENGE1 = "challenge1";
constexpr const char* KEY_CHALLENGE2 = "challenge2";
constexpr const char* KEY_PK1 = "pk1";
constexpr const char* KEY_PK2 = "pk2";
constexpr const char* KEY_KCFDATA1 = "kcfData1";
constexpr const char* KEY_KCFDATA2 = "kcfData2";
constexpr const char* KEY_ITERATIONS = "iterations";
constexpr const char* MSG_ID_SPEKE_MSG1 = "spekeMsg1";
constexpr const char* MSG_ID_SPEKE_MSG2 = "spekeMsg2";
constexpr const char* MSG_ID_SPEKE_MSG3 = "spekeMsg3";
constexpr const char* MSG_ID_SPEKE_MSG4 = "spekeMsg4";
constexpr const char* EVENT_NAME_ON_CONNECT_STATE_CHANGED = "onConnectStateChanged";
constexpr const char* EVENT_NAME_ON_DEVICE_DATA_CHANGED = "onDeviceDataChanged";

constexpr uint32_t DEFAULT_IPC_SIZE = 4096;
constexpr uint32_t MAX_IPC_OBJ_COUNT = 1;
constexpr uint32_t DEFAULT_SCAN_DURATION = 8000;
constexpr uint32_t BLE_DEVICE_CONTROL_TIMEOUT = 10 * 1000;
constexpr uint32_t BLE_CHECK_INTERVAL = 5000;
constexpr uint32_t BLE_REQUEST_TIMEOUT = 15 * 1000;

constexpr int32_t COMMON_UPDATE_STATUS = 1;
constexpr int32_t COMMON_FINISH = 2;
constexpr int32_t COMMON_SUCCESS = 0;
constexpr int32_t COMMON_FAILED = 1001;
constexpr int32_t COMMON_TIMEOUT = 1002;
constexpr int32_t COMMON_PARAMETER_INVALID = 1003;
constexpr int32_t COMMON_RESPONSE_CONTENT_INVALID = 1004;
constexpr int32_t COMMON_ERR_MEMORY = 1005;
constexpr int32_t COMMON_NOT_SUPPORT = 1006;
constexpr int32_t COMMON_OPT_FAILED = 1007;
constexpr int32_t COMMON_IPC_FAILED = 1008;

/**
* 默认int值：0，用于表示或判断，角标初始值，长度，大小是否为空等
*/
constexpr int32_t DEFAULT_INT_ZERO = 0;
/**
 * 默认int值：1，用于表示或判断，数量为1，增量为1等
 */
constexpr int32_t DEFAULT_INT_ONE = 1;
/**
 * 默认int值：2，用于表示或判断，数量为2，增量为2等
 */
constexpr int32_t DEFAULT_INT_TWO = 2;
/**
 * 默认int值：3，用于表示或判断，数量为3，增量为3等
 */
constexpr int32_t DEFAULT_INT_THREE = 3;
/**
 * 默认int值：4，用于表示或判断，数量为4，增量为4等
 */
constexpr int32_t DEFAULT_INT_FOUR = 4;

constexpr uint32_t COMMAND_START_DEVICE_SCAN = 10100;
constexpr uint32_t COMMAND_STOP_DEVICE_SCAN = 10101;
constexpr uint32_t COMMAND_START_DEVICE_BIND = 10102;
constexpr uint32_t COMMAND_SUBSCRIBE_EVENT = 10430;
constexpr uint32_t COMMAND_UNSUBSCRIBE_EVENT = 10431;
constexpr uint32_t COMMAND_CONNECT_DEVICE = 10432;
constexpr uint32_t COMMAND_DISCONNECT_DEVICE = 10433;
constexpr uint32_t COMMAND_SEND_COMMAND = 10434;
constexpr uint32_t COMMAND_SUBSCRIBE_CONNECT_STATE_EVENT = 10435;
constexpr uint32_t COMMAND_UNSUBSCRIBE_CONNECT_STATE_EVENT = 10436;

constexpr int32_t IOTC_MANAGEMENT_SERVICE_SA_ID = 4500;

constexpr int32_t IOTC_ADAPTER_CRYPTO_ERR_BASE64_ENC = 1009;
constexpr int32_t IOTC_ADAPTER_CRYPTO_ERR_AES_GCM_ENC = 1010;
constexpr int32_t IOTC_ADAPTER_CRYPTO_ERR_AES_GCM_DEC = 1011;
constexpr int32_t IOTC_ADAPTER_CRYPTO_ERR_AES_CBC_SETUP = 1012;
constexpr int32_t IOTC_ADAPTER_CRYPTO_ERR_AES_CBC_ENC = 1013;
constexpr int32_t IOTC_ADAPTER_CRYPTO_ERR_AES_CBC_DEC = 1014;
constexpr int32_t IOTC_ADAPTER_CRYPTO_ERR_RANDOM = 1015;
constexpr int32_t IOTC_ADAPTER_CRYPTO_ERR_MD_CALC = 1016;
constexpr int32_t IOTC_ADAPTER_CRYPTO_ERR_MD_UPDATE = 1017;
constexpr int32_t IOTC_ADAPTER_CRYPTO_ERR_HMAC_CALC = 1018;
constexpr int32_t IOTC_ADAPTER_CRYPTO_ERR_HKDF = 1019;
constexpr int32_t IOTC_ADAPTER_CRYPTO_ERR_PKCS5_PBKDF2_HMAC = 1020;
constexpr int32_t IOTC_ADAPTER_CRYPTO_ERR_MPI_OPERATION = 1021;
constexpr int32_t IOTC_ADAPTER_CRYPTO_ERR_MPI_IMPORT = 1022;
constexpr int32_t IOTC_ADAPTER_CRYPTO_ERR_MPI_EXPORT = 1023;
constexpr int32_t IOTC_ADAPTER_KV_ERR_INIT = 1024;
constexpr int32_t IOTC_ADAPTER_KV_ERR_SET_ITEM = 1025;
constexpr int32_t IOTC_ADAPTER_KV_ERR_GET_ITEM = 1026;
constexpr int32_t IOTC_ADAPTER_KV_ERR_CREATE_FILE = 1027;
constexpr int32_t IOTC_ADAPTER_KV_ERR_DEL_FILE = 1028;
constexpr int32_t IOTC_ADAPTER_KV_ERR_STAT_FILE = 1029;

constexpr int32_t IOTC_CONNECT_ERR_DEVICE_NOT_CONNECTED = 1030;
constexpr int32_t IOTC_CONNECT_ERR_AUTH_INVALID = 1031;
constexpr int32_t IOTC_CONNECT_ERR_AUTH_CODE_ID_NOT_MATCH = 1032;
constexpr int32_t IOTC_CONNECT_ERR_PIN_CODE_INVALID = 1033;
constexpr int32_t IOTC_CONNECT_ERR_CONNECT_REPEATEDLY = 1034;
constexpr int32_t IOTC_CONNECT_ERR_COAP_NET_CONN_FAILED = 1035;
constexpr int32_t IOTC_CONNECT_ERR_PEER_END_DATA_EXCEPTION = 1036;
constexpr int32_t IOTC_CONNECT_ERR_CONNECT = 1037;
constexpr int32_t IOTC_CONNECT_ERR_COAP_SERVER_START = 1038;
/* 移植新增：扫描发起时本机没有任何可用本地 IP。上游此场景静默
 * 跳过 CoAP 扫描链、不报失败，调用方只能看到「扫完 0 台」；本仓库把它当
 * 扫描失败上报（src/iotc_device_manager.cpp 的 DeviceManager::StartScanDevice
 * 入口，见 porting-notes.md 第 11 节），调用方可以给出准确的「未联网」提示。 */
constexpr int32_t IOTC_SCAN_ERR_NO_LOCAL_IP = 1039;


constexpr uint32_t SUBSCRIBE_TYPE_DATA_REPORT = 0;
constexpr uint32_t SUBSCRIBE_TYPE_STATE_REPORT = 1;

constexpr const char* RETURN_KEY_INFO = "hichain_return_key";
constexpr const char* BASE_INFO = "hichain_speke_base_info";
constexpr const char* SESSION_INFO = "hichain_speke_sessionkey_info";

constexpr const char* BASE_INFO_V2 = "ohos_connect_speke_base_info_curve25519_XMD:SHA-512_ELL2_RO_";
constexpr const char* SESSION_INFO_V2 = "ohos_connect_speke_sessionkey_info";
constexpr const char* RETURN_KEY_INFO_V2 = "ohos_speke_session_key";

} // namespace Constant

namespace AddDeviceConstants {
constexpr uint32_t MIN_SCAN_COUNT = 0;
constexpr uint32_t MAX_SCAN_COUNT = 20;
constexpr uint32_t MIN_SCAN_INTERVAL = 0;
constexpr uint32_t MAX_SCAN_INTERVAL = 10 * 1000;
constexpr uint32_t MIN_SCAN_TIME = 6 * 1000;
constexpr uint32_t MAX_SCAN_TIME = 30 * 1000;
} // namespace AddDeviceConstants

namespace SPEKE_TYPE {
/**
* SPEKE类型：安全组件
*/
constexpr uint32_t SPEKE_TYPE_SECURITY = 0;
/**
* SPEKE类型：HiChain
*/
constexpr uint32_t SPEKE_TYPE_HICHAIN = 1;
}

namespace SERVICE_NAME {
/**
* 自定义安全数据
*/
const std::string ADV_SERVICE_SEC_CUSTOM_DATA = "customSecData";
/**
* 获取设备信息
*/
const std::string ADV_SERVICE_DEVICE_INFO = "deviceInfo";
/**
* 获取会话根秘钥
*/
const std::string ADV_SERVICE_GET_PRIVATE_KEY = "authSetup";
/**
* 创建会话
*/
const std::string ADV_SERVICE_CREATE_SESSION = "createSession";
/**
* 下发配网消息
*/
const std::string ADV_SERVICE_NET_CONFIG = "netCfg";
/**
* 配网
*/
const std::string ADV_SERVICE_TYPE_CLOUD_SETUP = "cloudSetup";
}

/**
 * BLE连接常量
 */
namespace BLE_CONSTANTS {
constexpr uint32_t SESSION_RANDOM_BYTE_LEN = 8;
constexpr uint32_t UUID_RANDOM_BYTE_LEN = 16;
constexpr uint32_t ADV_SEQ_RANDOM_BYTE_LEN = 2;
constexpr int32_t ADV_SEQ_MIN = 1;
constexpr int32_t ADV_SEQ_MAX = 0xFFFF;
constexpr const char* DEVICE_VERSION = "ver";
constexpr const char* SESSION_SN1 = "sn1";
constexpr const char* SESSION_SN2 = "sn2";
constexpr const char* SESSION_UUID = "uuid";
constexpr const char* SESSION_ID = "sessId";
constexpr const char* NET_CONFIG_SPEKE_KEY = "netConfigSpekeKey";
constexpr const char* CONTROL_SPEKE_KEY = "controlSpekeKey";
constexpr uint32_t BLE_HMAC_LEN = 32;
constexpr const char* BLE_EVENT_NAME_ON_MTU_CHANGED = "onMtuChanged";
constexpr const char* BLE_EVENT_NAME_ON_SERVICES_DISCOVERED = "onServicesDiscovered";
constexpr const char* BLE_EVENT_NAME_ON_CHARACTERISTIC_WRITE = "onCharacteristicWrite";
constexpr const char* BLE_EVENT_NAME_ON_CHARACTERISTIC_READ = "onCharacteristicRead";
/**
 * 蓝牙状态变化事件
 */
constexpr int32_t BLE_EVENT_ON_CONNECT_CHANGE = 648011;
/**
 * 蓝牙MTU变化事件
 */
constexpr int32_t BLE_EVENT_ON_MUTE_CHANGE = 648012;
constexpr int32_t BLE_EVENT_ON_MTU_CHANGE = BLE_EVENT_ON_MUTE_CHANGE;
/**
 * 蓝牙服务发现成功
 */
constexpr int32_t BLE_EVENT_ON_SERVICE_DISCOVERY = 648013;
/**
 * 蓝牙写状态变化事件
 */
constexpr int32_t BLE_EVENT_ON_CHARACTERISTIC_WRITE = 648014;
/**
 * 蓝牙读状态变化事件
 */
constexpr int32_t BLE_EVENT_ON_CHARACTERISTIC_READ = 648015;
/**
 * 蓝牙状态变化事件
 */
constexpr int32_t BLE_EVENT_ON_CHARACTERISTIC_DATA_CHANGE = 648016;
}

namespace IOT_COAP_CONSTANTS {
/**
 * WIFI设备状态改变
 */
constexpr int32_t AP_EVENT_ON_CHARACTERISTIC_DATA_CHANGE = 1006450;
/**
 * WIFI设备连接状态改变
 */
constexpr int32_t AP_EVENT_ON_CONNECT_CHANGE = 1006451;
}

} // namespace IotcManagement
} // namespace OHOS

#endif // IOTC_CONSTANTS_H
