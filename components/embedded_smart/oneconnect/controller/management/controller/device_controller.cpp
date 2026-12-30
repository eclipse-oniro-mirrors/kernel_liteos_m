#include "device_controller.h"

#include <algorithm>
#include <map>
#include <utility>

#include "device_list_model.h"
#include "device_report.h"
#include "json_ptr.h"
#include "oneconnect_config.h"
#include "oneconnect_credential.h"
#include "oneconnect_media_token.h"

namespace OneConnectApp {
namespace {

using OHOS::IotcManagement::AuthInfo;
using OHOS::IotcManagement::ConnectSession;
using OHOS::IotcManagement::DeviceInfo;
using OHOS::IotcManagement::ScanProtocol;
using OHOS::IotcManagement::ScanRequest;

constexpr int32_t kOk = 0;
constexpr int32_t kPairProgress = 2; /* 配对回调里的进度结果（api.md「错误码」一节） */
constexpr const char* kCommandChannel = "customSecData";
/* 空的字符状态数组：设备侧把它当作「上报全部服务的状态」。设备只向会话活跃的控制端
 * 上报，而会话活跃由第一条成功解密的指令置位——订阅后发的第一条指令就是它。 */
constexpr const char* kProbeCommand = "[]";
/* 解除配对命令：契约见 docs/contracts/unpair-command.md。 */
constexpr const char* kUnpairCommand = R"([{"sid":"cust.unpair","data":{"unpair":1}}])";
constexpr const char* kUnpairServiceId = "cust.unpair";
constexpr const char* kDataChangedEvent = "onDeviceDataChanged";
/* 探活没有等到回读时最多重新连接这么多次，都没有等到回读才判离线。台架上一段丢失最长
 * 约 9 秒：第一次超时在探活发出后 5 秒，第二次连接不早于 reconnectDelay 之后，落在丢失段之外。 */
constexpr int kReconnectAttempts = 2;
/* 读某个服务的状态：字符状态数组里一个不带 data 的元素就是「读取这个服务」，设备
 * 回读后上报它的状态。读麦克风和扬声器的特征读的是语音服务（docs/contracts/wake-event.md 第 1 节）。
 * 不能用探活那条空数组：它只让设备回读物模型里有特征定义的服务（虚拟摄像头上只有 switch），
 * cust.voice 这类自定义服务要按服务读——2026-12-26 上板看到的现象。 */
constexpr const char* kReadVoiceServiceCommand = R"([{"sid":"cust.voice"}])";
/* 读设备的麦克风和扬声器特征时，等不到回读最多再发几次指令 */
constexpr int kVoiceFeatureAttempts = 2;

/* 配对凭据在「已接入设备记录」与协议核心的 AuthInfo 之间的两个方向（凭据由应用保管，
 * 见 api.md 能力二）。 */
AuthInfo CredentialOf(const PairedDevice& record)
{
    AuthInfo credential;
    credential.devId = record.devId;
    credential.authCodeId = record.authCodeId;
    credential.authCode = record.authCode;
    credential.uidHash = record.uidHash;
    return credential;
}

void StoreCredential(PairedDevice& record, const AuthInfo& credential)
{
    record.devId = credential.devId;
    record.authCodeId = credential.authCodeId;
    record.authCode = credential.authCode;
    record.uidHash = credential.uidHash;
}

/* 组一条事件 JSON。 */
class EventBuilder {
public:
    explicit EventBuilder(const char* type) : object_(JsonCreateObject())
    {
        String("type", type);
    }

    EventBuilder& String(const char* name, const std::string& value)
    {
        JsonPtr item(cJSON_CreateString(value.c_str()), &cJSON_Delete);
        (void)JsonObjectTake(object_.get(), name, item);
        return *this;
    }

    EventBuilder& Number(const char* name, int64_t value)
    {
        JsonPtr item(cJSON_CreateNumber(static_cast<double>(value)), &cJSON_Delete);
        (void)JsonObjectTake(object_.get(), name, item);
        return *this;
    }

    EventBuilder& Real(const char* name, double value)
    {
        JsonPtr item(cJSON_CreateNumber(value), &cJSON_Delete);
        (void)JsonObjectTake(object_.get(), name, item);
        return *this;
    }

    EventBuilder& Bool(const char* name, bool value)
    {
        JsonPtr item(cJSON_CreateBool(value ? 1 : 0), &cJSON_Delete);
        (void)JsonObjectTake(object_.get(), name, item);
        return *this;
    }

    std::string Build() const
    {
        char* text = cJSON_PrintUnformatted(object_.get());
        if (text == nullptr) {
            return "{}";
        }
        const std::string result(text);
        cJSON_free(text);
        return result;
    }

private:
    JsonPtr object_;
};

std::string ChangedEvent()
{
    return EventBuilder("changed").Build();
}

} // namespace

struct DeviceController::Entry {
    PairedDevice record;
    std::shared_ptr<ConnectSession> session;
    DeviceState state = DeviceState::kOffline;
    bool connecting = false;      /* 已向协议核心发起连接，等结果 */
    bool awaitingReceipt = false; /* 已发指令，等设备回读 */
    int reconnects = 0;           /* 探活没有等到回读后已经开始的重新连接次数；0 表示没有在重新连接 */
    std::chrono::steady_clock::time_point reconnectAt {}; /* 重新连接期间：最早再连一次的时刻 */
    bool removing = false;        /* 已请求移除：等设备的解除配对回执，或超时 */
    bool unpairConfirmed = false;
    std::chrono::steady_clock::time_point lastProbeAt {};
    std::chrono::steady_clock::time_point deadline {};
    /* 这台设备的麦克风和扬声器特征。单独分配：读取时会等设备应答，期间不能占着
     * entries_ 所在的锁，而 entries_ 增减时元素会搬位置。 */
    std::shared_ptr<VoiceFeatureReader> voiceFeatures = std::make_shared<VoiceFeatureReader>();
};

/* 配对凭据的签发方：控制中枢自签发，并把签发出的凭据留给配对成功后写进设备记录。 */
class DeviceController::RecordingIssuer : public OHOS::IotcManagement::ICredentialIssuer {
public:
    bool IssueCredential(const DeviceInfo& device, AuthInfo& credential) override
    {
        if (!local_.IssueCredential(device, credential)) {
            return false;
        }
        std::lock_guard<std::mutex> lock(mutex_);
        issuedByUdid_[device.udid] = credential;
        return true;
    }

    bool Issued(const std::string& udid, AuthInfo& credential)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto found = issuedByUdid_.find(udid);
        if (found == issuedByUdid_.end()) {
            return false;
        }
        credential = found->second;
        return true;
    }

private:
    OHOS::IotcManagement::LocalCredentialIssuer local_;
    std::mutex mutex_;
    std::map<std::string, AuthInfo> issuedByUdid_;
};

struct DeviceController::CallbackGate {
    std::mutex mutex;
    bool closed = false;
};

/* 协议核心回调的公共部分。协议核心停止扫描、释放时并不等它的线程退出
 * （CoapDeviceScanManager::StopScan 是空的），回调可能在 Stop() 之后才到，甚至在设备
 * 管理对象销毁之后才到。回调对象自己持有闸门（不依赖设备管理对象存活）：进入前先在
 * 闸门上与析构互斥，再向设备管理登记；Stop() 等已登记的回调结束，析构先关闸门再停止。 */
class DeviceController::GuardedCallback {
protected:
    GuardedCallback(std::shared_ptr<CallbackGate> gate, DeviceController* owner)
        : owner_(owner), gate_(std::move(gate))
    {
    }

    template <typename Body>
    void Run(Body body)
    {
        {
            /* 只在登记时持有闸门：回调里还可能同步地进入另一个回调（例如扫描收尾里发起
             * 连接，协议核心当场回调连接结果），持有闸门执行回调会让嵌套的登记自己等自己。 */
            std::lock_guard<std::mutex> gateLock(gate_->mutex);
            if (gate_->closed || !owner_->EnterCallback()) {
                return;
            }
        }
        struct Leave {
            DeviceController* owner;

            ~Leave()
            {
                owner->LeaveCallback();
            }
        } leave { owner_ };
        body();
    }

    DeviceController* owner_;

private:
    std::shared_ptr<CallbackGate> gate_;
};

class DeviceController::ControllerEventObserver : public OHOS::IotcManagement::EventObserver,
                                                  public DeviceController::GuardedCallback {
public:
    ControllerEventObserver(std::shared_ptr<CallbackGate> gate, DeviceController* owner)
        : GuardedCallback(std::move(gate), owner)
    {
    }

    void OnEvent(const std::string& udid, const std::string& eventName, const std::string& data) override
    {
        if (eventName != kDataChangedEvent) {
            return;
        }
        Run([this, &udid, &data]() { owner_->OnDeviceEvent(udid, data); });
    }
};

class DeviceController::ControllerScanCallback : public OHOS::IotcManagement::DeviceScanCallback,
                                                  public DeviceController::GuardedCallback {
public:
    ControllerScanCallback(std::shared_ptr<CallbackGate> gate, DeviceController* owner, uint64_t generation)
        : GuardedCallback(std::move(gate), owner), generation_(generation)
    {
    }

    void OnDeviceDiscovered(const std::vector<DeviceInfo>& scanResult) override
    {
        Run([this, &scanResult]() { owner_->OnDeviceDiscovered(generation_, scanResult); });
    }

    void OnDeviceDiscoveryFinished() override
    {
        Run([this]() { owner_->OnScanFinished(generation_); });
    }

    void OnFailure(int32_t errorCode, const std::string& msg) override
    {
        Run([this, errorCode, &msg]() { owner_->OnScanFailed(generation_, errorCode, msg); });
    }

private:
    uint64_t generation_;
};

class DeviceController::ControllerConnectCallback : public OHOS::IotcManagement::DeviceConnectCallback,
                                                     public DeviceController::GuardedCallback {
public:
    ControllerConnectCallback(std::shared_ptr<CallbackGate> gate, DeviceController* owner, std::string udid)
        : GuardedCallback(std::move(gate), owner), udid_(std::move(udid))
    {
    }

    void OnDeviceConnect(std::shared_ptr<ConnectSession> session) override
    {
        Run([this, &session]() { owner_->OnConnected(udid_, session); });
    }

    void OnFailure(int32_t errorCode, const std::string& /*msg*/) override
    {
        Run([this, errorCode]() { owner_->OnConnectFailed(udid_, errorCode); });
    }

private:
    std::string udid_;
};

class DeviceController::ControllerPairCallback : public OHOS::IotcManagement::BaseCallback,
                                                  public DeviceController::GuardedCallback {
public:
    ControllerPairCallback(std::shared_ptr<CallbackGate> gate, DeviceController* owner, std::string udid)
        : GuardedCallback(std::move(gate), owner), udid_(std::move(udid))
    {
    }

    void OnResult(int32_t code, const std::string& /*data*/, const std::string& msg) override
    {
        Run([this, code, &msg]() { owner_->OnPairResult(udid_, code, msg); });
    }

private:
    std::string udid_;
};

const char* DeviceStateName(DeviceState state)
{
    switch (state) {
        case DeviceState::kConnecting:
            return "connecting";
        case DeviceState::kOnline:
            return "online";
        case DeviceState::kOffline:
            return "offline";
    }
    return "offline";
}

DeviceController::DeviceController() : gate_(std::make_shared<CallbackGate>()) {}

DeviceController::~DeviceController()
{
    /* 先关闸门再停止：关闸门之后到回调在闸门处就被挡住，不会碰正在销毁的对象；
     * 停止会等关闸门前已经进入的回调结束。 */
    {
        std::lock_guard<std::mutex> gateLock(gate_->mutex);
        gate_->closed = true;
    }
    Stop();
}

bool DeviceController::EnterCallback()
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (stopping_) {
        return false;
    }
    ++callbacksInFlight_;
    return true;
}

void DeviceController::LeaveCallback()
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (--callbacksInFlight_ == 0) {
        timerCv_.notify_all();
    }
}

int32_t DeviceController::Start(const ControllerOptions& options, EventSink sink)
{
    Stop();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        options_ = options;
        sink_ = std::move(sink);
        store_ = PairedDeviceStore(options.storePath);
        entries_.clear();
        discovered_.clear();
        pairing_.clear();
        stopping_ = false;
        /* 记录文件读不出（被破坏）时按「还没有接入过设备」继续。 */
        std::vector<PairedDevice> records;
        (void)store_.Load(records);
        for (PairedDevice& record : records) {
            Entry entry;
            entry.record = std::move(record);
            entries_.push_back(std::move(entry));
        }
    }

    OHOS::IotcManagement::SetKvRootDir(options.kvRootDir);
    issuer_ = std::make_shared<RecordingIssuer>();
    OHOS::IotcManagement::SetCredentialIssuer(issuer_);
    observer_ = std::make_shared<ControllerEventObserver>(gate_, this);
    const int32_t rc = manager_.InitDevice();
    if (rc != kOk) {
        std::lock_guard<std::mutex> lock(mutex_);
        stopping_ = true;
        sink_ = nullptr;
        return rc;
    }
    /* 先发起第一轮扫描，再启动定时线程：否则定时线程一启动就看到「有离线设备、
     * 没有扫描在进行」，与这里同时各发起一轮扫描。 */
    StartScan();
    timerThread_ = std::thread([this]() {
        while (true) {
            std::unique_lock<std::mutex> lock(mutex_);
            if (stopping_) {
                return;
            }
            timerCv_.wait_until(lock, NextDeadlineLocked());
            if (stopping_) {
                return;
            }
            lock.unlock();
            OnTimer();
        }
    });
    return kOk;
}

void DeviceController::Stop()
{
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (stopping_) {
            return;
        }
        stopping_ = true;
    }
    timerCv_.notify_all();
    if (timerThread_.joinable()) {
        timerThread_.join();
    }
    {
        /* stopping_ 置位之后不再有新的回调进入；等已经进入的回调结束，它们还在用本对象的
         * 状态。 */
        std::unique_lock<std::mutex> lock(mutex_);
        timerCv_.wait(lock, [this]() { return callbacksInFlight_ == 0; });
    }
    /* 停扫描、退订全部上报、断开会话、清缓存；可重复调用。 */
    (void)manager_.ReleaseDevice();
    std::lock_guard<std::mutex> lock(mutex_);
    for (Entry& entry : entries_) {
        entry.session.reset();
        entry.state = DeviceState::kOffline;
    }
    sink_ = nullptr;
}

void DeviceController::StartScan()
{
    /* 「停上一轮、开新一轮」必须是一个不可分割的动作。两个线程同时做这件事时，
     * 协议核心会忽略后一次开始（它看到上一轮还在进行），而实际在跑的那一轮属于
     * 较早的代次、收尾回调被当作过期忽略——扫描状态就永远停在「进行中」，既不再
     * 重扫也不连接设备（上板时启动那一刻就发生过：界面线程与定时线程各发起了一轮）。
     * 这里用单独的锁把这两步串起来；协议核心的回调只取 mutex_，不会与它互等。 */
    std::lock_guard<std::mutex> scanLock(scanMutex_);
    /* 停掉可能还在跑的上一轮；旧一轮的回调凭代次号被忽略。 */
    manager_.StopScanDevice();
    uint64_t generation = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (stopping_) {
            return;
        }
        discovered_.clear();
        generation = ++scanGeneration_;
        scanInFlight_ = true;
        lastScanAt_ = std::chrono::steady_clock::now();
    }
    ScanRequest request; /* duration=8000ms、scanType=ALL（官方默认） */
    manager_.StartScanDevice(request, std::make_shared<ControllerScanCallback>(gate_, this, generation));
}

void DeviceController::Pair(const std::string& udid)
{
    bool notDiscovered = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (stopping_ || FindEntry(entries_, udid) != nullptr || pairing_.count(udid) != 0) {
            return;
        }
        const DeviceInfo* info = FindDevice(discovered_, udid);
        if (info == nullptr) {
            notDiscovered = true;
        } else {
            pairing_[udid] = *info;
        }
    }
    if (notDiscovered) {
        /* 配对要求目标在本轮扫描结果里（api.md 能力二）。 */
        Post(EventBuilder("pairFailed").String("udid", udid).Number("code", 1003)
            .String("msg", "设备不在最近的扫描结果里，请重新扫描").Build());
        return;
    }
    Post(ChangedEvent());
    OHOS::IotcManagement::ConfigureNetworkRequest request;
    request.udid = udid;
    request.pinCode = options_.pinCode;
    request.connectType = ScanProtocol::COAP;
    manager_.ConfigureNetwork(request, std::make_shared<ControllerPairCallback>(gate_, this, udid));
}

void DeviceController::Remove(const std::string& udid)
{
    std::shared_ptr<ConnectSession> session;
    bool sendUnpair = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        Entry* entry = FindEntry(entries_, udid);
        if (stopping_ || entry == nullptr || entry->removing) {
            return;
        }
        entry->removing = true;
        entry->unpairConfirmed = false;
        entry->awaitingReceipt = false; /* 不再把探活的回读当成状态依据 */
        if (entry->session != nullptr) {
            /* 设备在线（或会话刚建立）：先发解除配对命令，等设备回读确认（api.md 能力三）。 */
            entry->deadline = std::chrono::steady_clock::now() + options_.timing.receiptTimeout;
            session = entry->session;
            sendUnpair = true;
        }
    }
    if (!sendUnpair) {
        FinishRemove(udid); /* 设备离线：通知不到它，直接删掉控制中枢侧的记录 */
        return;
    }
    const int32_t rc = session->SendCommand(kCommandChannel, kUnpairCommand);
    if (rc != kOk) {
        std::lock_guard<std::mutex> lock(mutex_);
        Entry* entry = FindEntry(entries_, udid);
        if (entry != nullptr && entry->session == session) {
            entry->deadline = std::chrono::steady_clock::time_point(); /* 提交失败：不必再等 */
        }
    }
}

std::string DeviceController::SnapshotJson() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    std::string out = "{\"paired\":[";
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        const Entry& entry = entries_[i];
        const PairedDevice& record = entry.record;
        const DeviceInfo* fresh = FindDevice(discovered_, record.udid);
        const bool found = fresh != nullptr;
        /* 显示信息优先取本轮发现结果（地址可能变了），没有发现时用记录里的。 */
        const std::string item = DeviceListModel::ToJsonFields(record.udid,
            found ? fresh->prodId : record.prodId,
            found ? fresh->deviceModel : "",
            found ? fresh->deviceSn : record.deviceSn,
            found ? fresh->baseUrl : record.baseUrl,
            std::string("\"state\":\"") + DeviceStateName(entry.state) + "\"");
        if (i > 0) {
            out += ",";
        }
        out += item;
    }
    out += "],\"discovered\":[";
    bool first = true;
    for (const DeviceInfo& device : discovered_) {
        if (HasEntry(device.udid)) {
            continue; /* 已接入的设备只列在已接入列表里 */
        }
        if (!first) {
            out += ",";
        }
        out += DeviceListModel::ToJson(device);
        first = false;
    }
    out += "]}";
    return out;
}

std::string DeviceController::MediaToken(const std::string& udid) const
{
    std::lock_guard<std::mutex> lock(mutex_);
    for (const Entry& entry : entries_) {
        if (entry.record.udid == udid) {
            return OHOS::IotcManagement::DeriveMediaToken(entry.record.authCode);
        }
    }
    return std::string();
}

bool DeviceController::SnapshotTarget(const std::string& udid, std::string& host, std::string& token) const
{
    std::lock_guard<std::mutex> lock(mutex_);
    for (const Entry& entry : entries_) {
        if (entry.record.udid != udid) {
            continue;
        }
        if (entry.removing || entry.state != DeviceState::kOnline || entry.record.authCode.empty()) {
            return false;
        }
        const DeviceInfo* fresh = FindDevice(discovered_, udid);
        host = fresh != nullptr ? fresh->baseUrl : entry.record.baseUrl;
        token = OHOS::IotcManagement::DeriveMediaToken(entry.record.authCode);
        return !token.empty();
    }
    return false;
}

std::vector<std::string> DeviceController::PairedUdids() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::string> udids;
    for (const Entry& entry : entries_) {
        if (!entry.removing) {
            udids.push_back(entry.record.udid);
        }
    }
    return udids;
}

void DeviceController::OnDeviceDiscovered(uint64_t generation, const std::vector<DeviceInfo>& devices)
{
    bool changed = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (generation != scanGeneration_) {
            return; /* 旧一轮扫描的回调 */
        }
        for (const DeviceInfo& device : devices) {
            /* 控制端每轮扫描问两个端口：5683 的发现应答带类型与序列号；设备配对后
             * 5686 也会应答（带凭据标识，供建会话前核对），但没有类型与序列号，
             * 设备标识也不同。后者不是另一台设备，不进可发现列表。 */
            if (device.deviceSn.empty()) {
                continue;
            }
            if (FindDevice(discovered_, device.udid) == nullptr) {
                discovered_.push_back(device);
                changed = true;
            }
            Entry* entry = FindEntry(entries_, device.udid);
            if (entry != nullptr &&
                (entry->record.baseUrl != device.baseUrl || entry->record.deviceSn != device.deviceSn ||
                    entry->record.prodId != device.prodId)) {
                entry->record.baseUrl = device.baseUrl;
                entry->record.deviceSn = device.deviceSn;
                entry->record.prodId = device.prodId;
                SaveRecordsLocked();
            }
        }
    }
    if (changed) {
        Post(ChangedEvent());
    }
}

void DeviceController::OnScanFinished(uint64_t generation)
{
    std::vector<std::shared_ptr<ConnectSession>> stale;
    std::vector<std::string> toConnect;
    std::size_t count = 0;
    bool changed = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (generation != scanGeneration_) {
            return;
        }
        scanInFlight_ = false;
        for (Entry& entry : entries_) {
            const bool found = FindDevice(discovered_, entry.record.udid) != nullptr;
            if (entry.removing) {
                continue;
            }
            if (!found) {
                /* 这一轮没有发现它：还没有连上的设备记为离线。已经在线的设备不动——
                 * 在线与否只看探活的回读（见文件头），发现应答偶尔丢一次不该把在线的
                 * 设备判成离线、拆掉它的会话；它真的不在了，下一次探活等不到回读自然会离线。 */
                if (entry.state != DeviceState::kOffline && entry.state != DeviceState::kOnline) {
                    entry.connecting = false;
                    MarkOfflineLocked(entry, stale);
                    changed = true;
                }
                continue;
            }
            /* 等这一轮扫描结束再连接：协议核心按扫描结果核对凭据、建立会话，两个端口的
             * 应答到齐后它的记录才是完整的（发现途中就连接，核对会失败）。
             * 正在重新连接的设备由定时线程负责，这里不动它。 */
            if (!entry.connecting && entry.session == nullptr && entry.reconnects == 0) {
                toConnect.push_back(entry.record.udid);
            }
        }
        count = std::count_if(discovered_.begin(), discovered_.end(), [this](const DeviceInfo& device) {
            return !HasEntry(device.udid);
        });
    }
    for (const auto& session : stale) {
        (void)session->UnsubscribeEvent();
        (void)session->Release();
    }
    for (const std::string& udid : toConnect) {
        Connect(udid, false);
    }
    if (changed) {
        Post(ChangedEvent());
    }
    Post(EventBuilder("scanFinished").Number("count", static_cast<int64_t>(count)).Build());
}

void DeviceController::OnScanFailed(uint64_t generation, int32_t errorCode, const std::string& msg)
{
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (generation != scanGeneration_) {
            return;
        }
        scanInFlight_ = false;
    }
    /* 扫描本身失败（如网络不可用）：不据此判定已接入设备离线。 */
    Post(EventBuilder("scanFailed").Number("code", errorCode).String("msg", msg).Build());
}

void DeviceController::Connect(const std::string& udid, bool keepState)
{
    AuthInfo credential;
    bool changed = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        Entry* entry = FindEntry(entries_, udid);
        if (stopping_ || entry == nullptr || entry->removing || entry->connecting) {
            return;
        }
        credential = CredentialOf(entry->record);
        entry->connecting = true;
        /* 探活没有等到回读后的重新连接不改状态：设备照常显示原来的状态。 */
        if (!keepState && entry->state != DeviceState::kConnecting) {
            entry->state = DeviceState::kConnecting;
            changed = true;
        }
    }
    if (changed) {
        Post(ChangedEvent());
    }
    OHOS::IotcManagement::ConnectRequest request;
    request.udid = udid;
    request.connectType = ScanProtocol::COAP;
    request.authInfo = credential;
    manager_.ConnectDevice(request, std::make_shared<ControllerConnectCallback>(gate_, this, udid));
}

void DeviceController::OnConnected(const std::string& udid, std::shared_ptr<ConnectSession> session)
{
    /* 旧会话必须先断开：退订会清掉协议核心里全部设备的事件登记（上游语义），
     * 放在订阅新会话之后做，会把新会话的订阅一并清掉。 */
    std::shared_ptr<ConnectSession> old;
    bool keep = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        Entry* entry = FindEntry(entries_, udid);
        if (entry != nullptr && !entry->removing && !stopping_) {
            keep = true;
            entry->connecting = false;
            old = entry->session;
            entry->session.reset();
        }
    }
    if (old != nullptr) {
        (void)old->UnsubscribeEvent();
        (void)old->Release();
    }
    /* 订阅上报。失败时协议核心只经它自己的回调对象报错，不会重入这里；
     * 退订与断开会等待协议核心的事件线程退出，所以这些调用都不能持有 mutex_。 */
    const int32_t subscribeRet = keep ? session->SubscribeEvent(observer_) : -1;
    DeviceController::ProbeList probes;
    DeviceController::SessionList stale; /* 这台设备此刻没有会话，它只用来满足 MarkOfflineLocked */
    {
        std::lock_guard<std::mutex> lock(mutex_);
        Entry* entry = FindEntry(entries_, udid);
        if (entry != nullptr && !entry->removing && !stopping_ && subscribeRet == kOk) {
            entry->session = session;
            QueueProbeLocked(*entry, probes);
        } else {
            keep = false; /* 等连接期间设备被移除，或订阅失败：会话随即断开 */
            if (entry != nullptr) {
                /* 判为离线，重新连接的计数一并清零：否则定时线程会照着旧的计数再连一次，
                 * 或者重复判离线。 */
                MarkOfflineLocked(*entry, stale);
            }
        }
    }
    if (!keep) {
        (void)session->UnsubscribeEvent();
        (void)session->Release();
    }
    SendProbes(probes);
    Post(ChangedEvent());
}

void DeviceController::OnConnectFailed(const std::string& udid, int32_t /*errorCode*/)
{
    {
        std::lock_guard<std::mutex> lock(mutex_);
        Entry* entry = FindEntry(entries_, udid);
        if (entry == nullptr) {
            return;
        }
        entry->connecting = false;
        if (entry->reconnects > 0) {
            return; /* 这次连接是探活没有等到回读后的重新连接，没有连上：状态不变，要不要再连一次由定时线程决定 */
        }
        entry->state = DeviceState::kOffline;
    }
    Post(ChangedEvent());
}

void DeviceController::OnPairResult(const std::string& udid, int32_t code, const std::string& msg)
{
    if (code == kPairProgress) {
        return; /* 进度回调（101/102/103），等最终结果 */
    }
    bool added = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        DeviceInfo info; /* 发起配对时记下的发现信息 */
        const auto pending = pairing_.find(udid);
        if (pending != pairing_.end()) {
            info = pending->second;
            pairing_.erase(pending);
        }
        if (code == kOk) {
            AuthInfo credential;
            if (issuer_ != nullptr && issuer_->Issued(udid, credential) &&
                FindEntry(entries_, udid) == nullptr) {
                Entry entry;
                entry.record.udid = udid;
                StoreCredential(entry.record, credential);
                entry.record.prodId = info.prodId;
                entry.record.deviceSn = info.deviceSn;
                entry.record.baseUrl = info.baseUrl;
                /* 配对完成到连上之间显示「连接中」：接着的那轮扫描结束就会发起连接。 */
                entry.state = DeviceState::kConnecting;
                entries_.push_back(std::move(entry));
                SaveRecordsLocked();
                added = true;
            }
        }
    }
    if (code != kOk) {
        Post(EventBuilder("pairFailed").String("udid", udid).Number("code", code).String("msg", msg).Build());
        Post(ChangedEvent());
        return;
    }
    if (!added) {
        Post(EventBuilder("pairFailed").String("udid", udid).Number("code", -1)
            .String("msg", "配对成功但没有拿到凭据").Build());
    }
    Post(ChangedEvent());
    /* 配对后重扫再连接：协议核心连接前要在扫描结果里找到设备，发现缓存也要反映
     * 已配对的状态（api.md 能力二）。 */
    StartScan();
}

void DeviceController::OnDeviceEvent(const std::string& udid, const std::string& data)
{
    PersonPassedEvent person;
    const bool hasPerson = FindPersonPassed(data, person);
    WakeReportEvent wake;
    const bool hasWake = FindWakeReport(data, wake);
    bool changed = false;
    bool finishRemoval = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        Entry* entry = FindEntry(entries_, udid);
        if (entry == nullptr) {
            return;
        }
        /* 设备回读状态时带着它的麦克风和扬声器特征：记下来，并唤醒正在等它的读取 */
        entry->voiceFeatures->Offer(data);
        if (entry->removing) {
            /* 解除配对命令的回执：设备受理后回读 cust.unpair 并上报（契约 §2）。
             * 收到后不在这里收尾——本回调跑在协议核心的事件线程上，而收尾要退订、
             * 停掉事件监听（等待这个线程退出）。把截止时刻提前到现在，由定时线程收尾。 */
            if (ReportHasService(data, kUnpairServiceId)) {
                entry->unpairConfirmed = true;
                entry->deadline = std::chrono::steady_clock::now();
                finishRemoval = true;
            }
        } else if (entry->awaitingReceipt) {
            /* 探活指令的回读到了：设备在应答，而且它的上报能送到控制中枢。 */
            entry->awaitingReceipt = false;
            entry->reconnects = 0;
            if (entry->state != DeviceState::kOnline) {
                entry->state = DeviceState::kOnline;
                changed = true;
            }
        }
    }
    if (hasPerson) {
        Post(EventBuilder("personPassed").String("udid", udid).String("eventId", person.eventId)
            .Number("timestamp", person.timestampMs).Build());
    }
    if (hasWake) {
        Post(EventBuilder("wakeReported").String("udid", udid).String("wakeId", wake.wakeId)
            .Real("score", wake.score).Real("loudness", wake.loudness)
            .Number("timestamp", wake.timestampMs).Build());
    }
    if (finishRemoval) {
        timerCv_.notify_all();
    }
    if (changed) {
        Post(ChangedEvent());
    }
}

void DeviceController::OnTimer()
{
    std::vector<std::shared_ptr<ConnectSession>> stale;
    DeviceController::ProbeList probes;
    std::vector<std::string> removalsToFinish;
    std::vector<std::string> toReconnect;
    bool changed = false;
    bool recover = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto now = std::chrono::steady_clock::now();
        if (scanInFlight_ && now - lastScanAt_ >= options_.timing.scanStuckAfter) {
            /* 兜底：一轮扫描远用不了这么久，收尾回调一定是丢了（例如协议核心忽略了
             * 一次重叠的开始请求）。放开「扫描进行中」的标记，离线设备才会被重扫。 */
            scanInFlight_ = false;
        }
        for (Entry& entry : entries_) {
            if (entry.removing) {
                if (now >= entry.deadline) {
                    removalsToFinish.push_back(entry.record.udid);
                }
                continue;
            }
            if (entry.awaitingReceipt) {
                if (now < entry.deadline) {
                    continue;
                }
                /* 这一次没有等到回读：不一定断开了（台架的网络会短暂丢包），先不判离线，
                 * 状态不变，界面照常显示原来的样子。指令失败时协议核心已经作废了这个会话，
                 * 之后再发指令都会被拒绝，所以要做的不是重发，而是放掉它、重新连接。 */
                entry.awaitingReceipt = false;
                if (entry.session != nullptr) {
                    stale.push_back(entry.session);
                    entry.session.reset();
                }
                if (entry.reconnects == 0) {
                    entry.reconnects = 1; /* 第一次重新连接马上开始 */
                    entry.reconnectAt = now + options_.timing.reconnectDelay;
                    toReconnect.push_back(entry.record.udid);
                }
                /* 已经重新连接过、仍没有等到回读：要不要再连一次见下一段。 */
            }
            if (entry.reconnects > 0) {
                /* 正在重新连接：连接的结果由协议核心的回调交给 OnConnected 或 OnConnectFailed。 */
                if (entry.connecting) {
                    continue;
                }
                if (entry.reconnects < kReconnectAttempts && now >= entry.reconnectAt) {
                    entry.reconnects += 1;
                    toReconnect.push_back(entry.record.udid);
                } else if (entry.reconnects >= kReconnectAttempts) {
                    MarkOfflineLocked(entry, stale); /* 重新连接之后仍没有等到回读：离线 */
                    changed = true;
                }
                continue;
            }
            if (entry.state == DeviceState::kOnline && now - entry.lastProbeAt >= options_.timing.probeInterval) {
                QueueProbeLocked(entry, probes);
            }
        }
        const bool anyOffline = std::any_of(entries_.begin(), entries_.end(), [](const Entry& entry) {
            return entry.state == DeviceState::kOffline && !entry.removing;
        });
        if (anyOffline && !scanInFlight_ && now - lastScanAt_ >= options_.timing.recoverInterval) {
            recover = true;
        }
    }
    SendProbes(probes);
    for (const auto& session : stale) {
        (void)session->UnsubscribeEvent();
        (void)session->Release();
    }
    for (const std::string& udid : removalsToFinish) {
        FinishRemove(udid);
    }
    if (changed) {
        Post(ChangedEvent());
    }
    for (const std::string& udid : toReconnect) {
        Connect(udid, true);
    }
    if (recover) {
        StartScan(); /* 有离线设备：定期重扫，设备回来后自动重新连接 */
    }
}

void DeviceController::SendProbes(const ProbeList& probes)
{
    bool changed = false;
    for (const auto& probe : probes) {
        const int32_t rc = probe.second->SendCommand(kCommandChannel, kProbeCommand);
        if (rc == kOk) {
            continue;
        }
        /* 提交失败：协议核心已经作废了这个会话（指令传输失败后会话被清除）。 */
        std::lock_guard<std::mutex> lock(mutex_);
        Entry* entry = FindEntry(entries_, probe.first);
        if (entry != nullptr && entry->session == probe.second) {
            entry->awaitingReceipt = false;
            entry->state = DeviceState::kOffline;
            entry->reconnects = 0;
            changed = true;
        }
    }
    if (changed) {
        Post(ChangedEvent());
    }
}

void DeviceController::FinishRemove(const std::string& udid)
{
    std::shared_ptr<ConnectSession> session;
    bool confirmed = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        Entry* entry = FindEntry(entries_, udid);
        if (entry == nullptr) {
            return;
        }
        confirmed = entry->unpairConfirmed;
        session = entry->session;
        entries_.erase(std::remove_if(entries_.begin(), entries_.end(), [&udid](const Entry& item) {
            return item.record.udid == udid;
        }));
        SaveRecordsLocked();
    }
    if (session != nullptr) {
        (void)session->UnsubscribeEvent(); /* 退订并停掉事件监听 */
        (void)session->Release();          /* 删协议核心一侧的会话 */
    }
    /* 移除是凭据纪元的边界。协议核心的扫描缓存里还留着这台设备
     * 旧凭据时代的条目（旧 devId 派生的键）；重新配对会换发新 devId，旧条目
     * 会让新凭据的应答汇合不到连接要读的条目上——重连每轮 1031，直到重启
     * 应用（2026-12-08 14:17 双边验收实证，当天 50 分钟卡死）。这里清掉缓存，
     * 下面紧跟的重扫自动重建干净拓扑；清空全缓存的代价 = 一轮扫描（本应用
     * 单设备台面，无并行的其它配对可被打断）。 */
    manager_.ClearScanCache();
    Post(ChangedEvent());
    Post(EventBuilder("removed").String("udid", udid).Bool("deviceConfirmed", confirmed).Build());
    /* 移除后重扫一轮：可发现列表里这台设备是移除前扫到的旧记录，重扫后列表才是实际情况
     * （设备恢复出厂回到未配对状态后仍在网，就出现在可发现列表里；不在网就不出现）。 */
    StartScan();
}

bool DeviceController::ReadVoiceFeatures(const std::string& udid, VoiceFeatures& out)
{
    std::shared_ptr<VoiceFeatureReader> reader;
    std::shared_ptr<ConnectSession> session;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        Entry* entry = FindEntry(entries_, udid);
        if (entry == nullptr) {
            return false;
        }
        reader = entry->voiceFeatures;
        session = entry->session;
    }
    if (session != nullptr) {
        /* 读到过一次时 Read 立刻返回，不再发指令（特征是设备的属性）。没有读到过时它发出指令并等设备
         * 应答，可能要几秒，所以不能占着 mutex_：期间设备的上报要进得来（OnDeviceEvent）。 */
        reader->Read([session]() {
            return session->SendCommand(kCommandChannel, kReadVoiceServiceCommand) == kOk;
        }, options_.timing.voiceFeaturesTimeout, kVoiceFeatureAttempts);
    }
    if (!reader->Known()) {
        return false;
    }
    out = reader->Features();
    return true;
}

void DeviceController::MarkOfflineLocked(Entry& entry, SessionList& stale)
{
    if (entry.session != nullptr) {
        stale.push_back(entry.session);
        entry.session.reset();
    }
    entry.awaitingReceipt = false;
    entry.state = DeviceState::kOffline;
    entry.reconnects = 0;
}

void DeviceController::QueueProbeLocked(Entry& entry, ProbeList& probes)
{
    if (entry.session == nullptr) {
        return;
    }
    entry.awaitingReceipt = true;
    entry.lastProbeAt = std::chrono::steady_clock::now();
    entry.deadline = entry.lastProbeAt + options_.timing.receiptTimeout;
    probes.emplace_back(entry.record.udid, entry.session);
}

DeviceController::Entry* DeviceController::FindEntry(std::vector<Entry>& entries, const std::string& udid)
{
    for (Entry& entry : entries) {
        if (entry.record.udid == udid) {
            return &entry;
        }
    }
    return nullptr;
}

bool DeviceController::HasEntry(const std::string& udid) const
{
    for (const Entry& entry : entries_) {
        if (entry.record.udid == udid) {
            return true;
        }
    }
    return false;
}

const DeviceInfo* DeviceController::FindDevice(const std::vector<DeviceInfo>& devices, const std::string& udid)
{
    for (const DeviceInfo& device : devices) {
        if (device.udid == udid) {
            return &device;
        }
    }
    return nullptr;
}

void DeviceController::SaveRecordsLocked()
{
    std::vector<PairedDevice> records;
    for (const Entry& entry : entries_) {
        records.push_back(entry.record);
    }
    (void)store_.Save(records);
}

void DeviceController::Post(const std::string& eventJson)
{
    EventSink sink;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        sink = sink_;
    }
    if (sink) {
        sink(eventJson);
    }
}

std::chrono::steady_clock::time_point DeviceController::NextDeadlineLocked() const
{
    using Clock = std::chrono::steady_clock;
    const auto now = Clock::now();
    Clock::time_point next = now + std::chrono::milliseconds(500);
    const auto consider = [&next](Clock::time_point candidate) {
        if (candidate < next) {
            next = candidate;
        }
    };
    for (const Entry& entry : entries_) {
        if (entry.removing || entry.awaitingReceipt) {
            consider(entry.deadline);
        } else if (entry.reconnects > 0) {
            if (!entry.connecting) {
                consider(entry.reconnectAt); /* 等连接结果的时候没有截止时刻，定时线程按默认的间隔醒来 */
            }
        } else if (entry.state == DeviceState::kOnline) {
            consider(entry.lastProbeAt + options_.timing.probeInterval);
        }
    }
    const bool anyOffline = std::any_of(entries_.begin(), entries_.end(), [](const Entry& entry) {
        return entry.state == DeviceState::kOffline && !entry.removing;
    });
    if (anyOffline && !scanInFlight_) {
        consider(lastScanAt_ + options_.timing.recoverInterval);
    }
    return next;
}

} // namespace OneConnectApp
