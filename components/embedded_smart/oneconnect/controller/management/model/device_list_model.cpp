#include "device_list_model.h"

namespace OneConnectApp {

namespace {

std::string JsonString(const std::string& text)
{
    return "\"" + DeviceListModel::EscapeJsonText(text) + "\"";
}

/* 类型名映射：已知 prodId 给类型名，未知显示「设备(prodId)」。
 * 00414 是官方样例值、虚拟摄像头在用的产品标识；真实摄像头
 * 用它自己的 prodId，接入时在此映射表补一行。 */
std::string TypeLabel(const std::string& prodId)
{
    if (prodId == "00414") {
        return "摄像头";
    }
    return "设备(" + prodId + ")";
}

/* 名称兜底：官方发现应答不带名称（deviceModel 恒空），用脱敏序列号；
 * 名称与序列号都空显示「未命名设备」。 */
std::string DisplayName(const std::string& deviceModel, const std::string& deviceSn)
{
    if (!deviceModel.empty()) {
        return deviceModel;
    }
    if (!deviceSn.empty()) {
        return deviceSn;
    }
    return "未命名设备";
}

} // namespace

/* JSON 字符串转义（RFC 8259 强制集合）：引号、反斜杠、控制字符。
 * 其余（含 UTF-8 原文）合法 JSON 允许原样保留，不做多余变换。
 * 除 ToJson 外，NAPI 桥组错误事件也用它（公共接口，行为经 PC 测试锁定）。 */
std::string DeviceListModel::EscapeJsonText(const std::string& text)
{
    static const char* kHex = "0123456789abcdef";
    std::string out;
    out.reserve(text.size() + 8);
    for (char ch : text) {
        const unsigned char c = static_cast<unsigned char>(ch);
        switch (c) {
            case '"':
                out += "\\\"";
                break;
            case '\\':
                out += "\\\\";
                break;
            case '\b':
                out += "\\b";
                break;
            case '\f':
                out += "\\f";
                break;
            case '\n':
                out += "\\n";
                break;
            case '\r':
                out += "\\r";
                break;
            case '\t':
                out += "\\t";
                break;
            default:
                if (c < 0x20) {
                    out += "\\u00";
                    out += kHex[(c >> 4) & 0x0F];
                    out += kHex[c & 0x0F];
                } else {
                    out += ch;
                }
                break;
        }
    }
    return out;
}

bool DeviceListModel::Feed(const OHOS::IotcManagement::DeviceInfo& device)
{
    for (const auto& existing : devices_) {
        if (existing.udid == device.udid) {
            return false;
        }
    }
    devices_.push_back(device);
    return true;
}

std::string DeviceListModel::ToJson(const OHOS::IotcManagement::DeviceInfo& device)
{
    return ToJsonFields(device.udid, device.prodId, device.deviceModel, device.deviceSn, device.baseUrl);
}

std::string DeviceListModel::ToJsonFields(const std::string& udid, const std::string& prodId,
    const std::string& deviceModel, const std::string& deviceSn, const std::string& baseUrl,
    const std::string& extraFields)
{
    std::string json = "{\"udid\":" + JsonString(udid) + ","
        "\"prodId\":" + JsonString(prodId) + ","
        "\"typeLabel\":" + JsonString(TypeLabel(prodId)) + ","
        "\"displayName\":" + JsonString(DisplayName(deviceModel, deviceSn)) + ","
        "\"deviceSn\":" + JsonString(deviceSn) + ","
        "\"baseUrl\":" + JsonString(baseUrl);
    if (!extraFields.empty()) {
        json += "," + extraFields;
    }
    return json + "}";
}

std::string DeviceListModel::SnapshotJson() const
{
    std::string out = "{\"devices\":[";
    for (std::size_t i = 0; i < devices_.size(); ++i) {
        if (i > 0) {
            out += ",";
        }
        out += ToJson(devices_[i]);
    }
    out += "]}";
    return out;
}

std::size_t DeviceListModel::Size() const
{
    return devices_.size();
}

void DeviceListModel::Clear()
{
    devices_.clear();
}

} // namespace OneConnectApp
