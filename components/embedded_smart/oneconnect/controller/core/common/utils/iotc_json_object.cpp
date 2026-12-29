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

#include "iotc_json_object.h"
#include <cstring>

namespace OHOS {
namespace IotcManagement {

/**
 * @brief 默认构造，初始化空指针
 */
IotcJsonObject::IotcJsonObject() : json_(nullptr), owner_(false)
{
}

/**
 * @brief 带 cJSON 指针构造
 * @param json 外部传入 cJSON 指针
 * @param isOwner 是否拥有所有权，默认 false
 */
IotcJsonObject::IotcJsonObject(cJSON* json, bool isOwner) : json_(json), owner_(isOwner)
{
}

/**
 * @brief 析构，根据 owner_ 决定是否释放 cJSON
 */
IotcJsonObject::~IotcJsonObject()
{
    if (owner_ && json_ != nullptr) {
        cJSON_Delete(json_);
    }
    json_ = nullptr;
}

/**
 * @brief 主动释放 cJSON 内存
 */
void IotcJsonObject::DeleteJson()
{
    if (json_ != nullptr) {
        cJSON_Delete(json_);
        json_ = nullptr;
        owner_ = false;
    }
}

/**
 * @brief JSON 转紧凑无格式字符串
 */
std::string IotcJsonObject::Print2String() const
{
    if (json_ == nullptr) {
        return "";
    }
    char* str = cJSON_PrintUnformatted(json_);
    if (str == nullptr) {
        return "";
    }
    std::string result(str);
    cJSON_free(str);
    return result;
}

/**
 * @brief 根据 key 获取 Object 子节点
 */
IotcJsonObject* IotcJsonObject::GetObj(const std::string& name) const
{
    if (json_ == nullptr || name.empty()) {
        return nullptr;
    }
    if (!cJSON_HasObjectItem(json_, name.c_str())) {
         return nullptr;
    }
    cJSON* item = cJSON_GetObjectItem(json_, name.c_str());
    return new IotcJsonObject(item);
}

/**
 * @brief 根据下标获取数组子节点
 */
IotcJsonObject* IotcJsonObject::GetArrayItem(uint32_t index) const
{
    if (json_ == nullptr || !IsArray(this)) {
        return nullptr;
    }
    cJSON* item = cJSON_GetArrayItem(json_, static_cast<int>(index));
    if (item == nullptr) {
        return nullptr;
    }
    return new IotcJsonObject(item);
}

/**
 * @brief 向数组添加子节点，转移所有权
 */
int32_t IotcJsonObject::AddItem2Array(IotcJsonObject& item)
{
    if (json_ == nullptr || item.json_ == nullptr || !IsArray(this)) {
        return static_cast<int32_t>(JsonErrCode::ERR_PARAM_INVALID);
    }
    if (!cJSON_AddItemToArray(json_, item.json_)) {
        return static_cast<int32_t>(JsonErrCode::ERR_ADD);
    }
    item.json_ = nullptr;
    return static_cast<int32_t>(JsonErrCode::OK);
}

/**
 * @brief 向对象添加子节点，转移所有权
 */
int32_t IotcJsonObject::AddItem2Obj(const std::string& name, IotcJsonObject& item)
{
    if (json_ == nullptr || name.empty() || item.json_ == nullptr) {
        return static_cast<int32_t>(JsonErrCode::ERR_PARAM_INVALID);
    }
    if (!cJSON_AddItemToObject(json_, name.c_str(), item.json_)) {
        return static_cast<int32_t>(JsonErrCode::ERR_ADD);
    }
    item.json_ = nullptr;
    return static_cast<int32_t>(JsonErrCode::OK);
}

/**
 * @brief 添加 int64_t 数字字段，内部转 double 存入 cJSON
 */
int32_t IotcJsonObject::AddNumber2Obj(const std::string& name, int64_t number)
{
    return AddFloat2Obj(name, static_cast<double>(number));
}

/**
 * @brief 添加浮点数字段
 */
int32_t IotcJsonObject::AddFloat2Obj(const std::string& name, double number)
{
    if (json_ == nullptr || name.empty()) {
        return static_cast<int32_t>(JsonErrCode::ERR_PARAM_INVALID);
    }
    if (cJSON_AddNumberToObject(json_, name.c_str(), number) == nullptr) {
        return static_cast<int32_t>(JsonErrCode::ERR_ADD);
    }
    return static_cast<int32_t>(JsonErrCode::OK);
}

/**
 * @brief 添加布尔字段
 */
int32_t IotcJsonObject::AddBool2Obj(const std::string& name, bool val)
{
    if (json_ == nullptr || name.empty()) {
        return static_cast<int32_t>(JsonErrCode::ERR_PARAM_INVALID);
    }
    if (cJSON_AddBoolToObject(json_, name.c_str(), val) == nullptr) {
        return static_cast<int32_t>(JsonErrCode::ERR_ADD);
    }
    return static_cast<int32_t>(JsonErrCode::OK);
}

/**
 * @brief 添加字符串字段，允许空字符串
 */
int32_t IotcJsonObject::AddString2Obj(const std::string& name, const std::string& string)
{
    if (json_ == nullptr || name.empty()) {
        return static_cast<int32_t>(JsonErrCode::ERR_PARAM_INVALID);
    }
    if (cJSON_AddStringToObject(json_, name.c_str(), string.c_str()) == nullptr) {
        return static_cast<int32_t>(JsonErrCode::ERR_ADD);
    }
    return static_cast<int32_t>(JsonErrCode::OK);
}

/**
 * @brief 读取指定 key 字符串子节点
 */
std::string IotcJsonObject::GetString(const std::string& name) const
{
    IotcJsonObject* item = GetObj(name);
    if (item == nullptr || !IsString(item)) {
        delete item;
        return "";
    }
    const char* str = cJSON_GetStringValue(item->json_);
    delete item;
    return str ? std::string(str) : "";
}

/**
 * @brief 读取当前节点自身字符串
 */
std::string IotcJsonObject::GetString() const
{
    if (!IsString(this)) {
        return "";
    }
    const char* str = cJSON_GetStringValue(json_);
    return str ? std::string(str) : "";
}

/**
 * @brief 读取当前节点自身 int32_t 数值，溢出则返回默认值
 */
int32_t IotcJsonObject::GetNumber(int32_t defaultValue) const
{
    if (!IsNumber(this)) {
        return defaultValue;
    }
    double val = cJSON_GetNumberValue(json_);
    if (val < INT32_MIN || val > INT32_MAX) {
        return defaultValue;
    }
    return static_cast<int32_t>(val);
}

/**
 * @brief 读取指定 key int32_t 数值
 */
int32_t IotcJsonObject::GetNumber(const std::string& name, int32_t defaultValue) const
{
    IotcJsonObject* item = GetObj(name);
    if (item == nullptr || !IsNumber(item)) {
        delete item;
        return defaultValue;
    }
    double val = cJSON_GetNumberValue(item->json_);
    delete item;
    if (val < INT32_MIN || val > INT32_MAX) {
        return defaultValue;
    }
    return static_cast<int32_t>(val);
}

/**
 * @brief 读取当前节点自身 int64_t 数值
 */
int64_t IotcJsonObject::GetInt64Number(int64_t defaultValue) const
{
    if (!IsNumber(this)) {
        return defaultValue;
    }
    double val = cJSON_GetNumberValue(json_);
    if (val < static_cast<double>(INT64_MIN) || val > static_cast<double>(INT64_MAX)) {
        return defaultValue;
    }
    return static_cast<int64_t>(val);
}

/**
 * @brief 读取指定 key int64_t 数值
 */
int64_t IotcJsonObject::GetInt64Number(const std::string& name, int64_t defaultValue) const
{
    IotcJsonObject* item = GetObj(name);
    if (item == nullptr || !IsNumber(item)) {
        delete item;
        return defaultValue;
    }
    double val = cJSON_GetNumberValue(item->json_);
    delete item;
    if (val < static_cast<double>(INT64_MIN) || val > static_cast<double>(INT64_MAX)) {
        return defaultValue;
    }
    return static_cast<int64_t>(val);
}

/**
 * @brief 读取指定 key 布尔值
 */
bool IotcJsonObject::GetBool(const std::string& name, bool defaultValue) const
{
    IotcJsonObject* item = GetObj(name);
    if (item == nullptr || !IsBool(item)) {
        delete item;
        return defaultValue;
    }
    bool result = cJSON_IsTrue(item->json_);
    delete item;
    return result;
}

/**
 * @brief 读取当前节点自身布尔值
 */
bool IotcJsonObject::GetBool(bool defaultValue) const
{
    if (!IsBool(this)) {
        return defaultValue;
    }
    return cJSON_IsTrue(json_);
}

/**
 * @brief 判断是否为字符串类型
 */
bool IotcJsonObject::IsString(const IotcJsonObject* json)
{
    if (json == nullptr || json->json_ == nullptr) {
        return false;
    }
    return cJSON_IsString(json->json_);
}

/**
 * @brief 判断是否为数字类型
 */
bool IotcJsonObject::IsNumber(const IotcJsonObject* json)
{
    if (json == nullptr || json->json_ == nullptr) {
        return false;
    }
    return cJSON_IsNumber(json->json_);
}

/**
 * @brief 判断是否为浮点类型，复用数字判断
 */
bool IotcJsonObject::IsFloat(const IotcJsonObject* json)
{
    return IsNumber(json);
}

/**
 * @brief 判断是否为布尔类型
 */
bool IotcJsonObject::IsBool(const IotcJsonObject* json)
{
    if (json == nullptr || json->json_ == nullptr) {
        return false;
    }
    return cJSON_IsBool(json->json_);
}

/**
 * @brief 判断是否为对象类型
 */
bool IotcJsonObject::IsObject(const IotcJsonObject* json)
{
    if (json == nullptr || json->json_ == nullptr) {
        return false;
    }
    return cJSON_IsObject(json->json_);
}

/**
 * @brief 判断是否为数组类型
 */
bool IotcJsonObject::IsArray(const IotcJsonObject* json)
{
    if (json == nullptr || json->json_ == nullptr) {
        return false;
    }
    return cJSON_IsArray(json->json_);
}

/**
 * @brief 判断 Object 是否包含指定 key
 */
bool IotcJsonObject::HasObject(const std::string& name) const
{
    if (json_ == nullptr || name.empty()) {
        return false;
    }
    return cJSON_HasObjectItem(json_, name.c_str());
}

/**
 * @brief 获取数组元素个数
 */
int32_t IotcJsonObject::GetArraySize(uint32_t* size) const
{
    if (json_ == nullptr || size == nullptr) {
        return static_cast<int32_t>(JsonErrCode::ERR_PARAM_INVALID);
    }
    if (!IsArray(this)) {
        return static_cast<int32_t>(JsonErrCode::ERR_TYPE);
    }
    int arrSize = cJSON_GetArraySize(json_);
    if (arrSize < 0) {
        return static_cast<int32_t>(JsonErrCode::ERR_SIZE_OVERFLOW);
    }
    *size = static_cast<uint32_t>(arrSize);
    return static_cast<int32_t>(JsonErrCode::OK);
}

/**
 * @brief 根据 key 删除 Object 子节点
 */
void IotcJsonObject::DeleteItem(const std::string& name)
{
    if (json_ == nullptr || name.empty()) {
        return;
    }
    cJSON_DeleteItemFromObject(json_, name.c_str());
}

/**
 * @brief 根据下标删除数组元素，增加越界保护
 */
void IotcJsonObject::ArrayDeleteItem(uint32_t index)
{
    if (json_ == nullptr || !IsArray(this)) {
        return;
    }
    uint32_t arrSize = 0;
    if (GetArraySize(&arrSize) != static_cast<int32_t>(JsonErrCode::OK) || index >= arrSize) {
        return;
    }
    cJSON_DeleteItemFromArray(json_, static_cast<int>(index));
}

/**
 * @brief 创建空 Object 对象
 */
IotcJsonObject* IotcJsonObject::CreateObject()
{
    return new IotcJsonObject(cJSON_CreateObject(), true);
}

/**
 * @brief 拷贝 JSON 对象（深/浅拷贝）
 */
IotcJsonObject* IotcJsonObject::Duplicate(const IotcJsonObject& json, bool recurse)
{
    if (json.json_ == nullptr) {
        return new IotcJsonObject(nullptr, true);
    }
    cJSON* dup = cJSON_Duplicate(json.json_, recurse);
    return new IotcJsonObject(dup, true);
}

/**
 * @brief 创建空 Array 数组对象
 */
IotcJsonObject* IotcJsonObject::CreateArray()
{
    return new IotcJsonObject(cJSON_CreateArray(), true);
}

/**
 * @brief 创建字符串节点
 */
IotcJsonObject* IotcJsonObject::CreateString(const std::string& val)
{
    return new IotcJsonObject(cJSON_CreateString(val.c_str()), true);
}

/**
 * @brief 创建 int64_t 数字节点
 */
IotcJsonObject* IotcJsonObject::CreateNumber(int64_t val)
{
    return new IotcJsonObject(cJSON_CreateNumber(static_cast<double>(val)), true);
}

/**
 * @brief 创建浮点节点
 */
IotcJsonObject* IotcJsonObject::CreateFloat(double val)
{
    return new IotcJsonObject(cJSON_CreateNumber(val), true);
}

/**
 * @brief 创建布尔节点
 */
IotcJsonObject* IotcJsonObject::CreateBool(bool val)
{
    return new IotcJsonObject(cJSON_CreateBool(val), true);
}

/**
 * @brief 解析完整字符串为 JSON 对象
 */
IotcJsonObject* IotcJsonObject::Parse(const std::string& str)
{
    if (str.empty()) {
        return nullptr;
    }
    cJSON* json = cJSON_Parse(str.c_str());
    if (json == nullptr) {
        return nullptr;
    }
    return new IotcJsonObject(json, true);
}

/**
 * @brief 指定长度解析 JSON 字符串
 */
IotcJsonObject* IotcJsonObject::ParseWithLen(const char* str, uint32_t len)
{
    if (str == nullptr || len == 0) {
        return nullptr;
    }
    cJSON* json = cJSON_ParseWithLength(str, len);
    if (json == nullptr) {
        return nullptr;
    }
    return new IotcJsonObject(json, true);
}

} // namespace IotcManagement
} // namespace OHOS
