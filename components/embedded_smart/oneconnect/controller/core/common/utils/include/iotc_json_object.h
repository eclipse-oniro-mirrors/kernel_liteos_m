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

#ifndef IOTC_JSON_HELPER_H
#define IOTC_JSON_HELPER_H

#include <stdint.h>
#include <string>
#include <cstdint>
#include "cJSON.h"

namespace OHOS {
namespace IotcManagement {

/**
 * @brief JSON 操作错误码枚举
 */
enum class JsonErrCode : int32_t {
    OK = 0,                 ///< 执行成功
    ERR_PARAM_INVALID = -1, ///< 入参非法
    ERR_PRINT = -2,         ///< JSON 序列化输出失败
    ERR_ADD = -3,           ///< 向 JSON 添加节点失败
    ERR_TYPE = -4,          ///< JSON 类型不匹配
    ERR_SIZE_OVERFLOW = -5, ///< 数组长度溢出/越界
    ERR_PARSE_FAILED = -6   ///< JSON 字符串解析失败
};

/**
 * @class IotcJsonObject
 * @brief 基于 cJSON 封装的 JSON 操作工具类
 * @details 用于 IoT 业务 JSON 构造、解析、读写、序列化，统一管理 cJSON 内存生命周期
 *
 * 【重要使用约束】
 * 1. 本类禁止拷贝构造与赋值，防止裸指针共享引发野指针、双重释放崩溃
 * 2. 通过 Create / Parse 生成的**根 JSON 对象**，使用完毕必须手动调用 DeleteJson() 释放内存
 * 3. 通过 GetObj / GetArrayItem 获取的**子节点对象**，禁止调用 DeleteJson()，生命周期依附根节点
 * 4. 使用 AddItem2Obj / AddItem2Array 添加子对象后，子对象所有权自动转移，无需重复释放
 */
class IotcJsonObject {
public:
    /**
     * @brief 默认构造，创建空 JSON 对象
     */
    IotcJsonObject();

    /**
     * @brief 构造函数，绑定已有 cJSON 裸指针
     * @param json 待绑定的 cJSON 指针
     * @param isOwner 是否拥有所有权，默认 false（不拥有）
     */
    explicit IotcJsonObject(cJSON* json, bool isOwner = false);

    /**
     * @brief 析构函数，仅置空指针，不主动释放 cJSON 内存
     */
    ~IotcJsonObject();

    /**
     * @brief 禁用拷贝构造，防止指针共享
     */
    IotcJsonObject(const IotcJsonObject&) = delete;

    /**
     * @brief 禁用赋值运算符，防止指针共享
     */
    IotcJsonObject& operator=(const IotcJsonObject&) = delete;

    /**
     * @brief 释放当前对象持有的 cJSON 内存
     * @note 根对象必须主动调用；子对象严禁调用
     */
    void DeleteJson();

    /**
     * @brief 将 JSON 转为无格式紧凑字符串
     * @return 序列化后的字符串，失败返回空串
     */
    std::string Print2String() const;

    /**
     * @brief 根据 key 获取 Object 类型子节点
     * @param name 子节点 key 名称
     * @return 子节点 JSON 对象指针，不存在/非法则返回 nullptr
     */
    IotcJsonObject* GetObj(const std::string& name) const;

    /**
     * @brief 根据下标获取 Array 数组中的子节点
     * @param index 数组下标
     * @return 数组对应位置节点指针，非法/越界返回 nullptr
     */
    IotcJsonObject* GetArrayItem(uint32_t index) const;

    /**
     * @brief 向当前数组节点添加子节点
     * @param item 待添加的子 JSON 对象
     * @return 错误码，参考 JsonErrCode
     * @note 添加成功后 item 所有权转移，内部指针置空
     */
    int32_t AddItem2Array(IotcJsonObject& item);

    /**
     * @brief 向当前 Object 节点添加子节点
     * @param name 子节点 key 名称
     * @param item 待添加的子 JSON 对象
     * @return 错误码，参考 JsonErrCode
     * @note 添加成功后 item 所有权转移，内部指针置空
     */
    int32_t AddItem2Obj(const std::string& name, IotcJsonObject& item);

    /**
     * @brief 向 Object 节点添加 int64_t 数字字段
     * @param name 字段 key
     * @param number 整型数值
     * @return 错误码，参考 JsonErrCode
     */
    int32_t AddNumber2Obj(const std::string& name, int64_t number);

    /**
     * @brief 向 Object 节点添加浮点数字段
     * @param name 字段 key
     * @param number 浮点数值
     * @return 错误码，参考 JsonErrCode
     */
    int32_t AddFloat2Obj(const std::string& name, double number);

    /**
     * @brief 向 Object 节点添加 bool 布尔字段
     * @param name 字段 key
     * @param val 布尔值
     * @return 错误码，参考 JsonErrCode
     */
    int32_t AddBool2Obj(const std::string& name, bool val);

    /**
     * @brief 向 Object 节点添加字符串字段
     * @param name 字段 key
     * @param string 字符串内容
     * @return 错误码，参考 JsonErrCode
     */
    int32_t AddString2Obj(const std::string& name, const std::string& string);

    /**
     * @brief 读取指定 key 的字符串子节点
     * @param name 字段 key
     * @return 字符串内容，不存在/类型错误返回空串
     */
    std::string GetString(const std::string& name) const;

    /**
     * @brief 读取当前节点自身的字符串内容
     * @return 字符串内容，类型错误返回空串
     */
    std::string GetString() const;

    /**
     * @brief 读取指定 key 的 int32_t 整型子节点
     * @param name 字段 key
     * @param defaultValue 读取失败/类型错误时返回的默认值
     * @return 解析得到的整型值
     */
    int32_t GetNumber(const std::string& name, int32_t defaultValue) const;

    /**
     * @brief 读取当前节点自身的 int32_t 整型值
     * @param defaultValue 读取失败/类型错误时返回的默认值
     * @return 解析得到的整型值
     */
    int32_t GetNumber(int32_t defaultValue) const;

    /**
     * @brief 读取指定 key 的 int64_t 长整型子节点
     * @param name 字段 key
     * @param defaultValue 读取失败/类型错误时返回的默认值
     * @return 解析得到的长整型值
     */
    int64_t GetInt64Number(const std::string& name, int64_t defaultValue) const;

    /**
     * @brief 读取当前节点自身的 int64_t 长整型值
     * @param defaultValue 读取失败/类型错误时返回的默认值
     * @return 解析得到的长整型值
     */
    int64_t GetInt64Number(int64_t defaultValue) const;

    /**
     * @brief 读取指定 key 的布尔子节点
     * @param name 字段 key
     * @param defaultValue 读取失败/类型错误时返回的默认值
     * @return 解析得到的布尔值
     */
    bool GetBool(const std::string& name, bool defaultValue) const;

    /**
     * @brief 读取当前节点自身的布尔值
     * @param defaultValue 读取失败/类型错误时返回的默认值
     * @return 解析得到的布尔值
     */
    bool GetBool(bool defaultValue) const;

    /**
     * @brief 判断当前 Object 是否包含指定 key 的子节点
     * @param name 字段 key
     * @return true-存在，false-不存在
     */
    bool HasObject(const std::string& name) const;

    /**
     * @brief 获取当前 Array 数组的元素个数
     * @param size 输出参数，数组长度
     * @return 错误码，参考 JsonErrCode
     */
    int32_t GetArraySize(uint32_t* size) const;

    /**
     * @brief 根据 key 删除 Object 中的指定子节点
     * @param name 待删除节点 key
     */
    void DeleteItem(const std::string& name);

    /**
     * @brief 根据下标删除 Array 数组中的指定元素
     * @param index 数组下标
     */
    void ArrayDeleteItem(uint32_t index);

    /**
     * @brief 判断节点类型是否为字符串
     * @param json 待判断 JSON 对象
     * @return true-是字符串，false-否
     */
    static bool IsString(const IotcJsonObject* json);

    /**
     * @brief 判断节点类型是否为数字(整型/浮点)
     * @param json 待判断 JSON 对象
     * @return true-是数字，false-否
     */
    static bool IsNumber(const IotcJsonObject* json);

    /**
     * @brief 判断节点类型是否为浮点数
     * @param json 待判断 JSON 对象
     * @return true-是浮点数，false-否
     */
    static bool IsFloat(const IotcJsonObject* json);

    /**
     * @brief 判断节点类型是否为布尔
     * @param json 待判断 JSON 对象
     * @return true-是布尔，false-否
     */
    static bool IsBool(const IotcJsonObject* json);

    /**
     * @brief 判断节点类型是否为对象
     * @param json 待判断 JSON 对象
     * @return true-是对象，false-否
     */
    static bool IsObject(const IotcJsonObject* json);

    /**
     * @brief 判断节点类型是否为数组
     * @param json 待判断 JSON 对象
     * @return true-是数组，false-否
     */
    static bool IsArray(const IotcJsonObject* json);

    /**
     * @brief 静态方法：创建一个空 JSON Object 对象
     * @return 新 JSON 对象指针
     */
    static IotcJsonObject* CreateObject();

    /**
     * @brief 深度/浅度拷贝已有 JSON 对象
     * @param json 源 JSON 对象
     * @param recurse true-深拷贝(含所有子节点)，false-浅拷贝
     * @return 拷贝后的新 JSON 对象指针
     */
    static IotcJsonObject* Duplicate(const IotcJsonObject& json, bool recurse);

    /**
     * @brief 静态方法：创建一个空 JSON Array 数组对象
     * @return 新 JSON 数组对象指针
     */
    static IotcJsonObject* CreateArray();

    /**
     * @brief 静态方法：创建字符串类型 JSON 节点
     * @param val 字符串内容
     * @return 字符串节点对象指针
     */
    static IotcJsonObject* CreateString(const std::string& val);

    /**
     * @brief 静态方法：创建 int64_t 数字类型 JSON 节点
     * @param val 整型数值
     * @return 数字节点对象指针
     */
    static IotcJsonObject* CreateNumber(int64_t val);

    /**
     * @brief 静态方法：创建浮点类型 JSON 节点
     * @param val 浮点数值
     * @return 浮点节点对象指针
     */
    static IotcJsonObject* CreateFloat(double val);

    /**
     * @brief 静态方法：创建布尔类型 JSON 节点
     * @param val 布尔值
     * @return 布尔节点对象指针
     */
    static IotcJsonObject* CreateBool(bool val);

    /**
     * @brief 将标准字符串解析为 JSON 对象
     * @param str 待解析 JSON 字符串
     * @return 解析后的 JSON 对象指针，失败返回 nullptr
     */
    static IotcJsonObject* Parse(const std::string& str);

    /**
     * @brief 指定长度解析 JSON 字符串
     * @param str 字符串起始地址
     * @param len 有效数据长度
     * @return 解析后的 JSON 对象指针，失败返回 nullptr
     */
    static IotcJsonObject* ParseWithLen(const char* str, uint32_t len);

    /**
     * @brief 获取内部 cJSON 裸指针
     * @return 内部 cJSON 指针
     */
    cJSON* GetJsonObject()
    {
        return json_;
    }

    /**
     * @brief 直接解析 JSON 字符串并由本对象接管所有权
     * @param str 待解析的 JSON 字符串，空串或解析失败都不会改变已有内容
     * @note 解析成功时本对象负责在 DeleteJson()/析构时释放 cJSON；解析失败保持 json_ 不变
     */
    void ParseIntoOwned(const std::string& str)
    {
        if (str.empty()) {
            return;
        }
        cJSON* json = cJSON_Parse(str.c_str());
        if (json == nullptr) {
            return;
        }
        json_ = json;
        owner_ = true;
    }

private:
    cJSON* json_;  ///< 内部持有的 cJSON 裸指针
    bool owner_;   ///< 是否拥有所有权，拥有则析构时释放 cJSON
};

} // namespace IotcManagement
} // namespace OHOS

#endif // IOTC_JSON_HELPER_H
