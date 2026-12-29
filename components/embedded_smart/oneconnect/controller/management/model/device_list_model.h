/*
 * 设备列表模型：控制中枢应用吃「协议核心扫描结果」、喂「界面设备列表」的纯逻辑模型。
 *
 * 职责（有公共接口测试锁定，测试见 tests/pc/）：
 *   - 按 udid 去重：官方 NON 组播应答有盲发重传，同一设备在一轮扫描里可能
 *     被多次上报（见 controller/core/docs/api.md「能力一」）；
 *   - 保持首现顺序；
 *   - 把 DeviceInfo 序列化成界面用的 JSON 字段（ArkTS 侧 JSON.parse）。
 *
 * 显示约定：
 *   - 类型列：已知 prodId 映射类型名（00414 → 摄像头），未知显示「设备(prodId)」；
 *   - 名称列：官方发现应答不带名称（deviceModel 恒为空），用脱敏序列号兜底；名称与序列号都为空时显示「未命名设备」。
 *
 * 本类不做线程同步：由持有方（NAPI 桥）在协议回调线程上加锁调用。
 */

#ifndef ONECONNECT_APP_DEVICE_LIST_MODEL_H
#define ONECONNECT_APP_DEVICE_LIST_MODEL_H

#include <cstddef>
#include <string>
#include <vector>

#include "iotc_management_device.h"

namespace OneConnectApp {

class DeviceListModel {
public:
    /* 一台发现的设备进来。同一 udid 的重复上报返回 false，调用方不必通知界面。
     * 首现的设备返回 true，序列化结果交给界面。 */
    bool Feed(const OHOS::IotcManagement::DeviceInfo& device);

    /* 单台设备的界面 JSON（六个字段：udid、prodId、typeLabel、displayName、
     * deviceSn、baseUrl），与是否已进列表无关，纯函数。 */
    static std::string ToJson(const OHOS::IotcManagement::DeviceInfo& device);

    /* 同样六个字段的界面 JSON，但各值由调用方给出（：已接入设备不在本轮
     * 发现结果里时，设备管理编排用记录里的值组显示信息）。extraFields 是要追加在
     * 对象末尾的成员（形如 "\"state\":\"online\""），为空时不追加。 */
    static std::string ToJsonFields(const std::string& udid, const std::string& prodId,
        const std::string& deviceModel, const std::string& deviceSn, const std::string& baseUrl,
        const std::string& extraFields = std::string());

    /* JSON 字符串文本转义（RFC 8259 强制集合）。Tookit 供 NAPI 桥组错误
     * 事件用，行为经 FieldsAreJsonEscaped 用例经 ToJson 锁定。 */
    static std::string EscapeJsonText(const std::string& text);

    /* 全量快照 JSON：{"devices":[...]}，数组顺序为首现顺序。 */
    std::string SnapshotJson() const;

    /* 列表中的去重设备数。 */
    std::size_t Size() const;

    /* 清空列表（新一轮扫描前调用）。 */
    void Clear();

private:
    std::vector<OHOS::IotcManagement::DeviceInfo> devices_;
};

} // namespace OneConnectApp

#endif // ONECONNECT_APP_DEVICE_LIST_MODEL_H
