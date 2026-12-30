/*
 * 已接入设备记录：控制中枢这一侧保管的信息，是「已接入列表」的数据源。
 *
 * 每条记录 = 设备标识 + 配对凭据 + 显示信息。配对凭据由调用方保管是协议核心的约定
 * （controller/core/docs/api.md 能力二）：控制中枢重启后凭它重建会话，无需重新配对。
 * 记录整体存成一个 JSON 文件（应用沙箱内），每次变化整体写回。
 */

#ifndef ONECONNECT_APP_PAIRED_DEVICE_STORE_H
#define ONECONNECT_APP_PAIRED_DEVICE_STORE_H

#include <string>
#include <vector>

namespace OneConnectApp {

struct PairedDevice {
    std::string udid;       /* 设备标识（发现结果给出，配对前后不变） */
    std::string devId;      /* 配对凭据 */
    std::string authCodeId;
    std::string authCode;
    std::string uidHash;
    std::string prodId;     /* 显示信息：类型 */
    std::string deviceSn;   /* 显示信息：序列号（发现应答里是脱敏后的） */
    std::string baseUrl;    /* 最近一次发现到的地址（协议核心连接前要从扫描结果里找到设备） */
};

class PairedDeviceStore {
public:
    PairedDeviceStore() = default; /* 没有文件路径：读出空列表，写入失败 */
    explicit PairedDeviceStore(std::string filePath);

    /* 读出全部记录。文件不存在按「还没有接入过设备」处理，返回 true 且 out 为空；
     * 文件存在但读不出、或内容不是记录文件，返回 false 且 out 为空（调用方按空列表
     * 继续，被破坏的记录不会再被写回）。 */
    bool Load(std::vector<PairedDevice>& out) const;

    /* 整体写回：先写同目录下的临时文件，写完再改名覆盖，避免写到一半留下坏文件。 */
    bool Save(const std::vector<PairedDevice>& devices) const;

private:
    std::string filePath_;
};

} // namespace OneConnectApp

#endif // ONECONNECT_APP_PAIRED_DEVICE_STORE_H
