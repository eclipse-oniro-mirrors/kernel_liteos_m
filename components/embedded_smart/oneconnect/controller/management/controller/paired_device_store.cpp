#include "paired_device_store.h"

#include <cstdio>
#include <fstream>
#include <ostream>
#include <sstream>
#include <string>
#include <utility>

#include "json_ptr.h"

namespace OneConnectApp {
namespace {

constexpr int kFileVersion = 1;
constexpr const char* kTempSuffix = ".tmp";

std::string ReadText(const std::string& path, bool& exists)
{
    std::ifstream in(path);
    exists = in.is_open();
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

/* 记录里的字符串字段：名字与 PairedDevice 的成员成对列出，读写共用这一张表。 */
struct StringFieldEntry {
    const char* name;
    std::string PairedDevice::*member;
};

constexpr StringFieldEntry kStringFields[] = {
    { "udid", &PairedDevice::udid },
    { "devId", &PairedDevice::devId },
    { "authCodeId", &PairedDevice::authCodeId },
    { "authCode", &PairedDevice::authCode },
    { "uidHash", &PairedDevice::uidHash },
    { "prodId", &PairedDevice::prodId },
    { "deviceSn", &PairedDevice::deviceSn },
    { "baseUrl", &PairedDevice::baseUrl },
};

bool DeviceFromJson(const cJSON* object, PairedDevice& device)
{
    for (const StringFieldEntry& field : kStringFields) {
        device.*(field.member) = JsonStringField(object, field.name);
    }
    /* 设备标识是记录的主键：没有它的记录无法对应到任何设备，丢弃。 */
    return !device.udid.empty();
}

JsonPtr DeviceToJson(const PairedDevice& device)
{
    JsonPtr object = JsonCreateObject();
    if (object == nullptr) {
        return object;
    }
    for (const StringFieldEntry& field : kStringFields) {
        JsonPtr value(cJSON_CreateString((device.*(field.member)).c_str()), &cJSON_Delete);
        if (value == nullptr || !JsonObjectTake(object.get(), field.name, value)) {
            return JsonNull();
        }
    }
    return object;
}

} // namespace

PairedDeviceStore::PairedDeviceStore(std::string filePath) : filePath_(std::move(filePath)) {}

bool PairedDeviceStore::Load(std::vector<PairedDevice>& out) const
{
    out.clear();
    bool exists = false;
    const std::string text = ReadText(filePath_, exists);
    if (!exists) {
        return true;
    }
    JsonPtr root = JsonParse(text);
    if (root == nullptr || !cJSON_IsObject(root.get())) {
        return false;
    }
    const cJSON* version = cJSON_GetObjectItemCaseSensitive(root.get(), "version");
    const cJSON* devices = cJSON_GetObjectItemCaseSensitive(root.get(), "devices");
    if (!cJSON_IsNumber(version) || version->valueint != kFileVersion || !cJSON_IsArray(devices)) {
        return false;
    }
    for (const cJSON* item = devices->child; item != nullptr; item = item->next) {
        PairedDevice device;
        if (cJSON_IsObject(item) && DeviceFromJson(item, device)) {
            out.push_back(device);
        }
    }
    return true;
}

bool PairedDeviceStore::Save(const std::vector<PairedDevice>& devices) const
{
    JsonPtr array(cJSON_CreateArray(), &cJSON_Delete);
    if (array == nullptr) {
        return false;
    }
    for (const PairedDevice& device : devices) {
        JsonPtr item = DeviceToJson(device);
        if (item == nullptr || !JsonArrayTake(array.get(), item)) {
            return false;
        }
    }
    JsonPtr root = JsonCreateObject();
    JsonPtr version(cJSON_CreateNumber(kFileVersion), &cJSON_Delete);
    if (root == nullptr || version == nullptr ||
        !JsonObjectTake(root.get(), "version", version) || !JsonObjectTake(root.get(), "devices", array)) {
        return false;
    }
    char* printed = cJSON_PrintUnformatted(root.get());
    if (printed == nullptr) {
        return false;
    }
    const std::string content(printed);
    cJSON_free(printed);

    const std::string tempPath = filePath_ + kTempSuffix;
    {
        std::ofstream out(tempPath, std::ios::out | std::ios::trunc);
        out << content;
        out.flush();
        if (!out) {
            return false;
        }
    }
    return std::rename(tempPath.c_str(), filePath_.c_str()) == 0;
}

} // namespace OneConnectApp
