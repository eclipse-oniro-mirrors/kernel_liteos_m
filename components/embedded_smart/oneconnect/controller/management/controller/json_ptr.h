/*
 * cJSON 解析结果的持有者：析构时释放，避免各处手写 cJSON_Delete 与提前返回时泄漏。
 * 应用层的 JSON（已接入设备记录文件、设备上报）都用 cJSON 解析，源码随 NAPI 库一并编译。
 */

#ifndef ONECONNECT_APP_JSON_PTR_H
#define ONECONNECT_APP_JSON_PTR_H

#include <memory>
#include <string>

#include "cJSON.h"

namespace OneConnectApp {

using JsonPtr = std::unique_ptr<cJSON, decltype(&cJSON_Delete)>;

inline JsonPtr JsonParse(const std::string& text)
{
    return JsonPtr(cJSON_Parse(text.c_str()), &cJSON_Delete);
}

inline JsonPtr JsonCreateObject()
{
    return JsonPtr(cJSON_CreateObject(), &cJSON_Delete);
}

/* 空的持有者（删除器是函数指针，不能默认构造）。 */
inline JsonPtr JsonNull()
{
    return JsonPtr(nullptr, &cJSON_Delete);
}

/* cJSON_AddItemToObject 接管子项的内存；返回 false 表示添加失败（子项需调用方释放）。 */
/* 这份 cJSON（OpenHarmony 带的版本）里 cJSON_True / cJSON_False 是节点类型的位标志
 * （2 与 1），不是函数返回的布尔值；添加函数返回的「真」是 1，只能与非零比较。 */
inline bool JsonObjectTake(cJSON* object, const char* name, JsonPtr& item)
{
    return cJSON_AddItemToObject(object, name, item.release()) != 0;
}

inline bool JsonArrayTake(cJSON* array, JsonPtr& item)
{
    return cJSON_AddItemToArray(array, item.release()) != 0;
}

/* 对象里的字符串字段；字段不存在或不是字符串时返回空串。 */
inline std::string JsonStringField(const cJSON* object, const char* name)
{
    const cJSON* item = cJSON_GetObjectItemCaseSensitive(object, name);
    if (cJSON_IsString(item) != 0 && item->valuestring != nullptr) {
        return item->valuestring;
    }
    return "";
}

/* 对象里的数值字段：字段存在且是数值时写进 out，否则保持 out 不变。 */
inline void JsonNumberField(const cJSON* object, const char* name, double& out)
{
    const cJSON* item = cJSON_GetObjectItemCaseSensitive(object, name);
    if (cJSON_IsNumber(item) != 0) {
        out = item->valuedouble;
    }
}

} // namespace OneConnectApp

#endif // ONECONNECT_APP_JSON_PTR_H
