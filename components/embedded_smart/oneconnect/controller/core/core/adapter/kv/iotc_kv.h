#ifndef IOTC_KV_H
#define IOTC_KV_H

#include <string>
#include <vector>
#include <mutex>

namespace OHOS {
namespace IotcManagement {

struct IotcKvBackendOps;

class IotcKvStore {
public:
    IotcKvStore();
    ~IotcKvStore();

    int32_t Init(const std::string& tag);
    int32_t DeInit();
    bool IsInit();

    int32_t SetValue(const std::string& key, const std::string& value);
    int32_t GetValue(const std::string& key, std::string& value);
    int32_t DelValue(const std::string& key);
    int32_t GetLen(const std::string& key, uint32_t* len);
    int32_t Clean();
    int32_t GetAllKeys(std::vector<std::string>& keys);

private:
    static constexpr uint32_t MAX_TAG_LEN = 128;
    static constexpr uint32_t MAX_KEY_LEN = 256;
    static constexpr uint32_t MAX_INDEX_LEN = 64 * 1024;

    bool CheckIsInitLocked() const;
    /* 操作前的就绪检查：已初始化且根目录未变（见 iotc_kv.cpp）。 */
    int32_t EnsureBackendReadyLocked();
    /* 建立/重建后端上下文并按当前根重载索引（Init 与根变更重绑共用）。 */
    int32_t InitBackendLocked();
    bool IsValidName(const std::string& name, uint32_t maxLen) const;
    int32_t LoadIndexFileLocked();
    int32_t SaveIndexFileLocked();
    int32_t ReadValueLocked(const std::string& key, std::string& value) const;
    static int32_t MapBackendResult(int32_t result, int32_t operationError);

    std::string tag_;
    bool isInit_;
    const IotcKvBackendOps* backendOps_;
    void* backendContext_;
    std::string boundRoot_;
    std::vector<std::string> keys_;
    mutable std::mutex kvMtx_;
};

} // IotcManagement
} // OHOS
#endif
