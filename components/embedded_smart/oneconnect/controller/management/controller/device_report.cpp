#include "device_report.h"

#include <algorithm>

#include "json_ptr.h"

namespace OneConnectApp {
namespace {

constexpr const char* kDetectionServiceId = "cust.detection";
constexpr const char* kPersonPassedEventType = "cust.personPassed";
constexpr const char* kVoiceServiceId = "cust.voice";
constexpr const char* kWakeEventType = "cust.wake";

/* 解析报文并取出 services 数组；两个出参共用一次解析结果。 */
bool ServicesArray(const std::string& report, JsonPtr& root, const cJSON*& services)
{
    root = JsonParse(report);
    if (root == nullptr) {
        return false;
    }
    services = cJSON_GetObjectItemCaseSensitive(root.get(), "services");
    return cJSON_IsArray(services) != 0;
}

} // namespace

std::vector<std::string> ReportServiceIds(const std::string& report)
{
    std::vector<std::string> ids;
    JsonPtr root = JsonNull();
    const cJSON* services = nullptr;
    if (!ServicesArray(report, root, services)) {
        return ids;
    }
    for (const cJSON* item = services->child; item != nullptr; item = item->next) {
        const std::string sid = JsonStringField(item, "sid");
        if (!sid.empty()) {
            ids.push_back(sid);
        }
    }
    return ids;
}

bool ReportHasService(const std::string& report, const std::string& serviceId)
{
    const std::vector<std::string> ids = ReportServiceIds(report);
    return std::find(ids.begin(), ids.end(), serviceId) != ids.end();
}

bool FindVoiceFeatures(const std::string& report, VoiceFeatures& out)
{
    JsonPtr root = JsonNull();
    const cJSON* services = nullptr;
    if (!ServicesArray(report, root, services)) {
        return false;
    }
    for (const cJSON* item = services->child; item != nullptr; item = item->next) {
        if (JsonStringField(item, "sid") != kVoiceServiceId) {
            continue;
        }
        const cJSON* data = cJSON_GetObjectItemCaseSensitive(item, "data");
        if (data == nullptr) {
            continue;
        }
        /* 同一个服务上的事件上报（唤醒）带 eventType，不是特征的回读 */
        const cJSON* eventType = cJSON_GetObjectItemCaseSensitive(data, "eventType");
        if (eventType != nullptr) {
            continue;
        }
        const cJSON* mic = cJSON_GetObjectItemCaseSensitive(data, "mic");
        const cJSON* speaker = cJSON_GetObjectItemCaseSensitive(data, "speaker");
        if (cJSON_IsBool(mic) == 0 || cJSON_IsBool(speaker) == 0) {
            continue;
        }
        out.mic = mic->type == cJSON_True;
        out.speaker = speaker->type == cJSON_True;
        return true;
    }
    return false;
}

bool FindPersonPassed(const std::string& report, PersonPassedEvent& out)
{
    JsonPtr root = JsonNull();
    const cJSON* services = nullptr;
    if (!ServicesArray(report, root, services)) {
        return false;
    }
    for (const cJSON* item = services->child; item != nullptr; item = item->next) {
        if (JsonStringField(item, "sid") != kDetectionServiceId) {
            continue;
        }
        const cJSON* data = cJSON_GetObjectItemCaseSensitive(item, "data");
        if (data == nullptr || JsonStringField(data, "eventType") != kPersonPassedEventType) {
            continue;
        }
        out.eventId = JsonStringField(data, "eventId");
        const cJSON* timestamp = cJSON_GetObjectItemCaseSensitive(data, "timestamp");
        out.timestampMs = (cJSON_IsNumber(timestamp) != 0) ? static_cast<int64_t>(timestamp->valuedouble) : 0;
        return true;
    }
    return false;
}

bool FindWakeReport(const std::string& report, WakeReportEvent& out)
{
    JsonPtr root = JsonNull();
    const cJSON* services = nullptr;
    if (!ServicesArray(report, root, services)) {
        return false;
    }
    for (const cJSON* item = services->child; item != nullptr; item = item->next) {
        if (JsonStringField(item, "sid") != kVoiceServiceId) {
            continue;
        }
        const cJSON* data = cJSON_GetObjectItemCaseSensitive(item, "data");
        if (data == nullptr || JsonStringField(data, "eventType") != kWakeEventType) {
            continue;
        }
        out.wakeId = JsonStringField(data, "wakeId");
        JsonNumberField(data, "score", out.score);
        JsonNumberField(data, "loudness", out.loudness);
        const cJSON* timestamp = cJSON_GetObjectItemCaseSensitive(data, "timestamp");
        out.timestampMs = (cJSON_IsNumber(timestamp) != 0) ? static_cast<int64_t>(timestamp->valuedouble) : 0;
        return true;
    }
    return false;
}

} // namespace OneConnectApp
