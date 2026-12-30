/*
 * 设备上报的解析：协议核心 OnEvent 送来的 data 是解密后的 JSON 文本
 * （{"services":[{"sid":"…","data":{…}}, …],"seq":N}）。应用从里面取三样东西：
 *   - 「有人经过」事件：契约见 docs/contracts/person-passed-event.md；
 *   - 唤醒上报：契约见 docs/contracts/wake-event.md；
 *   - 指令回执：设备执行指令后回读的状态也走同一种上报，按服务的 sid 识别
 *     （契约见 docs/contracts/unpair-command.md）。
 */

#ifndef ONECONNECT_APP_DEVICE_REPORT_H
#define ONECONNECT_APP_DEVICE_REPORT_H

#include <cstdint>
#include <string>
#include <vector>

namespace OneConnectApp {

struct PersonPassedEvent {
    std::string eventId;
    int64_t timestampMs = 0; /* 设备侧时钟的 epoch 毫秒；报文里没有这个字段时为 0 */
};

/* 唤醒上报里的一个事件。score 和 loudness 报文里没有时为 0。 */
struct WakeReportEvent {
    std::string wakeId; /* 同一次唤醒的重发不变（去重按它） */
    double score = 0;
    double loudness = 0;
    int64_t timestampMs = 0; /* 设备侧时钟的 epoch 毫秒 */
};

/* 上报里各服务的 sid，按报文里的顺序。报文解析不了或没有 services 数组时返回空。 */
std::vector<std::string> ReportServiceIds(const std::string& report);

/* 上报里是否有某个服务的状态。 */
bool ReportHasService(const std::string& report, const std::string& serviceId);

/* 设备有没有麦克风和扬声器（docs/contracts/wake-event.md 第 1 节，服务 cust.voice 的两个只读特征）。 */
struct VoiceFeatures {
    bool mic = false;
    bool speaker = false;
};

/* 取上报里的麦克风和扬声器特征：cust.voice 的数据同时带着布尔值 mic 和 speaker、并且不是
 * 事件上报时才算。上报里没有时返回 false，out 不变。 */
bool FindVoiceFeatures(const std::string& report, VoiceFeatures& out);

/* 取上报里的「有人经过」事件；上报里没有时返回 false。 */
bool FindPersonPassed(const std::string& report, PersonPassedEvent& out);

/* 取上报里的唤醒上报；上报里没有时返回 false。 */
bool FindWakeReport(const std::string& report, WakeReportEvent& out);

} // namespace OneConnectApp

#endif // ONECONNECT_APP_DEVICE_REPORT_H
