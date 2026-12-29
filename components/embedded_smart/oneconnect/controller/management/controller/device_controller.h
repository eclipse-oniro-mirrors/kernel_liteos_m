/*
 * 设备管理编排：控制中枢应用里「配对、连接、订阅、探活、移除」这些动作的次序与状态，
 * 都收在这里。它只调用协议核心的公开接口（core/include），向界面送出
 * JSON 事件并提供状态快照；线程切换、参数编组在原生桥里，界面在 ArkTS 里。
 *
 * 依据的事实（出处见 core/docs/api.md）：
 *   - 凭据由调用方保管：配对成功的凭据写进已接入设备记录（PairedDeviceStore）；
 *   - 连接要求设备在本轮扫描结果里：配对后、每轮扫描后都重新连接已接入设备；
 *   - 设备只向会话活跃的控制端上报，订阅后要先发一条指令：这里发空的字符状态
 *     数组（设备上报全部服务的状态，不改设备状态，也不依赖设备有哪些服务）；
 *   - 协议核心不主动通知掉线：在线的设备定期发上面这条指令并等设备回读；没有等到回读时
 *     先不判离线，重新连接一次（指令失败时协议核心已经作废了会话，重发会被拒绝），隔一会儿
 *     再连一次；两次都没有等到回读才判为离线（网络短暂中断时会有一次指令收不到应答）；
 *     有离线设备时定期重扫，设备回来后自动重新连接；
 *   - 协议核心停止扫描时不等它的扫描线程退出，设备的应答可能在停止之后才交给回调：
 *     回调进入本对象前先登记（GuardedCallback），Stop() 等已登记的回调结束，
 *     停止或销毁之后到的回调直接丢弃；
 *   - 扫描进行中再请求扫描，协议核心会忽略后一次：重新扫描的「停、起」两步不可分割
 *     （scanMutex_），第一轮扫描先于定时线程发出，另有一个扫描看门狗。
 *
 * 事件（JSON 文本，在协议核心的回调线程或本类的定时线程上送出）：
 *   {"type":"changed"}                                      状态快照有变化
 *   {"type":"scanFinished","count":N}                       一轮扫描结束，N 为可发现设备数
 *   {"type":"scanFailed","code":N,"msg":"…"}                扫描失败
 *   {"type":"pairFailed","udid":"…","code":N,"msg":"…"}     配对失败
 *   {"type":"personPassed","udid":"…","eventId":"…","timestamp":N}   有人经过
 *   {"type":"wakeReported","udid":"…","wakeId":"…","score":N,"loudness":N,"timestamp":N}
 *                                                           唤醒上报（设备检测到了唤醒词）
 *   {"type":"removed","udid":"…","deviceConfirmed":true}    移除完成；deviceConfirmed 表示
 *                                                           设备已确认收到解除配对命令
 *
 * 以上都由本类送出。原生桥（bridge/oneconnect_napi.cpp）只负责切换线程，把它们转交给界面，
 * 自己不产生别的事件。
 */

#ifndef ONECONNECT_APP_DEVICE_CONTROLLER_H
#define ONECONNECT_APP_DEVICE_CONTROLLER_H

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "device_report.h"
#include "iotc_device_manager.h"
#include "iotc_management_callback.h"
#include "paired_device_store.h"
#include "voice_features.h"

namespace OneConnectApp {

/* 各时间间隔可以在测试里调短。 */
struct ControllerTiming {
    std::chrono::milliseconds probeInterval { 20000 };   /* 在线设备的探活周期 */
    std::chrono::milliseconds receiptTimeout { 5000 };   /* 发出指令后等设备回读的时间 */
    /* 探活没有等到回读时不立即判离线，而是重新连接：第一次马上开始；之后没有连上，或者
     * 连上了仍没有等到回读时，最早再隔 reconnectDelay 连一次（从第一次超时算起）。两次都
     * 没有等到回读才判离线。
     * 设备真的断开时，判离线大约要 receiptTimeout + reconnectDelay + receiptTimeout。 */
    std::chrono::milliseconds reconnectDelay { 5000 };
    std::chrono::milliseconds recoverInterval { 10000 }; /* 有离线设备时两次重扫的最短间隔 */
    std::chrono::milliseconds scanStuckAfter { 90000 };  /* 一轮扫描超过这个时间还没有收尾，视为收尾丢失 */
    std::chrono::milliseconds voiceFeaturesTimeout { 1500 }; /* 读麦克风和扬声器的特征时，发出指令后等设备回读的时间 */
};

struct ControllerOptions {
    std::string kvRootDir; /* 协议核心的键值根目录（应用沙箱内） */
    std::string storePath; /* 已接入设备记录文件 */
    std::string pinCode;   /* 配对用的固定开发 PIN */
    ControllerTiming timing;
};

enum class DeviceState {
    kConnecting, /* 会话已建立或在建立，还没等到设备回读 */
    kOnline,     /* 最近一次探活收到了设备的回读；之后重新连接期间仍保持在线 */
    kOffline,    /* 等不到回读，或本轮扫描没有发现它 */
};

const char* DeviceStateName(DeviceState state);

class DeviceController {
public:
    using EventSink = std::function<void(const std::string& eventJson)>;

    DeviceController();
    ~DeviceController();

    DeviceController(const DeviceController&) = delete;
    DeviceController& operator=(const DeviceController&) = delete;

    /* 初始化协议核心、读出已接入设备记录、开始第一轮扫描。返回 0 或协议核心的错误码。 */
    int32_t Start(const ControllerOptions& options, EventSink sink);

    /* 停止：结束探活线程、断开全部会话、释放协议核心。之后可以重新 Start。
     * 停止之后协议核心的回调不再进入本对象。 */
    void Stop();

    /* 重新扫描：刷新可发现设备列表，并重新连接本轮被发现到的已接入设备。 */
    void StartScan();

    /* 用固定 PIN 配对一台本轮扫描发现的设备。 */
    void Pair(const std::string& udid);

    /* 移除一台已接入设备：设备在线时先发解除配对命令、等设备确认，再删掉控制中枢侧的记录；
     * 设备离线时直接删掉记录。 */
    void Remove(const std::string& udid);

    /* 当前状态快照（JSON）：
     * {"paired":[{"udid","prodId","typeLabel","displayName","deviceSn","baseUrl",
     *             "state":"connecting|online|offline"}],
     *  "discovered":[{"udid","prodId","typeLabel","displayName","deviceSn","baseUrl"}]}
     * discovered 是最近一轮扫描发现、且尚未接入的设备。 */
    std::string SnapshotJson() const;

    /* 取图通道用的令牌（docs/contracts/snapshot-image.md 第 4 节）：用这台已接入设备的配对凭据算出，
     * 控制中枢向它取图时放在请求头里。设备不在已接入列表里，或者它的记录里没有配对凭据时返回空串。 */
    std::string MediaToken(const std::string& udid) const;

    /* 取图的目标（交给 agent 的取图用它）：设备在线、并且记录里带有配对凭据时返回 true，并给出
     * 设备的地址（不带端口）和取图用的令牌。设备不在已接入列表里、不在线、或者没有配对凭据时
     * 返回 false。地址优先取本轮发现结果里的，因为设备的地址可能变了。 */
    bool SnapshotTarget(const std::string& udid, std::string& host, std::string& token) const;

    /* 已接入设备的标识；正在移除的不算。 */
    std::vector<std::string> PairedUdids() const;

    /* 读设备的麦克风和扬声器特征（特征见 docs/contracts/wake-event.md 第 1 节）。
     * 读到过一次就直接给出；没有读到过时向设备发读取语音服务的指令，最多等
     * voiceFeaturesTimeout 两次。设备不在已接入列表里、没有连着，或者等不到回读时返回 false，
     * out 不变。调用可能阻塞几秒；不能在协议核心的回调线程上调用（等的就是那条线程送来的上报）。 */
    bool ReadVoiceFeatures(const std::string& udid, VoiceFeatures& out);

private:
    struct Entry;
    struct CallbackGate;
    class GuardedCallback;
    class ControllerScanCallback;
    class ControllerConnectCallback;
    class ControllerPairCallback;
    class ControllerEventObserver;
    class RecordingIssuer;

    /* 一条待发出的指令：目标设备的标识与它的会话。锁内登记、锁外发送。 */
    using ProbeList = std::vector<std::pair<std::string, std::shared_ptr<OHOS::IotcManagement::ConnectSession>>>;
    using SessionList = std::vector<std::shared_ptr<OHOS::IotcManagement::ConnectSession>>;

    void OnDeviceDiscovered(uint64_t generation, const std::vector<OHOS::IotcManagement::DeviceInfo>& devices);
    void OnScanFinished(uint64_t generation);
    void OnScanFailed(uint64_t generation, int32_t errorCode, const std::string& msg);
    void OnConnected(const std::string& udid, std::shared_ptr<OHOS::IotcManagement::ConnectSession> session);
    void OnConnectFailed(const std::string& udid, int32_t errorCode);
    void OnPairResult(const std::string& udid, int32_t code, const std::string& msg);
    void OnDeviceEvent(const std::string& udid, const std::string& data);
    void OnTimer();

    /* 凭记录里的凭据连接一台已接入设备；正在连接时忽略。keepState 为真时不把状态改成
     * 「连接中」：探活没有等到回读后的重新连接，设备照常显示原来的状态。 */
    void Connect(const std::string& udid, bool keepState);
    /* 登记一次探活（须持锁）：记下等回读的截止时刻。 */
    void QueueProbeLocked(Entry& entry, ProbeList& probes);
    /* 发出已登记的探活；提交失败说明协议核心已作废该会话，相应设备判为离线。 */
    void SendProbes(const ProbeList& probes);
    /* 回调登记（由 GuardedCallback 调用）：协议核心停止扫描、释放时并不等它的线程
     * 退出，回调可能在 Stop() 之后才到。已停止时返回 false；否则登记一个在途的回调，
     * Stop() 会等在途回归为零。 */
    bool EnterCallback();
    void LeaveCallback();
    /* 判为离线（须持锁）：断开的会话放进 stale，由调用方在锁外释放。 */
    void MarkOfflineLocked(Entry& entry, SessionList& stale);
    /* 删掉控制中枢侧的设备记录并断开会话，送出 changed 与 removed 事件。 */
    void FinishRemove(const std::string& udid);
    /* 送出事件。事件接收方可能回调本类，所以调用它时不能持有 mutex_。 */
    void Post(const std::string& eventJson);
    void SaveRecordsLocked();
    std::chrono::steady_clock::time_point NextDeadlineLocked() const;

    static Entry* FindEntry(std::vector<Entry>& entries, const std::string& udid);
    /* 某台设备是否已接入（调用方持锁）。 */
    bool HasEntry(const std::string& udid) const;
    static const OHOS::IotcManagement::DeviceInfo* FindDevice(
        const std::vector<OHOS::IotcManagement::DeviceInfo>& devices, const std::string& udid);

    mutable std::mutex mutex_; /* 保护下面这些状态 */
    std::mutex scanMutex_; /* 让「停上一轮、开新一轮」成为一个不可分割的动作，见 StartScan */
    ControllerOptions options_;
    EventSink sink_;
    OHOS::IotcManagement::DeviceManager manager_;
    std::shared_ptr<RecordingIssuer> issuer_;
    std::shared_ptr<ControllerEventObserver> observer_;
    PairedDeviceStore store_;
    std::vector<Entry> entries_; /* 已接入设备 */
    std::vector<OHOS::IotcManagement::DeviceInfo> discovered_; /* 最近一轮扫描的发现结果（按 udid 去重） */
    /* 配对进行中的设备 → 发起配对时它的发现信息。配对成功后写设备记录要用这些信息；
     * 配对期间如果有人重新扫描，发现结果会被清空，所以不能等配对结果回来再去列表里找。 */
    std::map<std::string, OHOS::IotcManagement::DeviceInfo> pairing_;
    uint64_t scanGeneration_ = 0; /* 每开始一轮扫描加一；旧一轮的回调据此忽略 */
    bool scanInFlight_ = false;
    std::chrono::steady_clock::time_point lastScanAt_;
    bool stopping_ = false;
    unsigned int callbacksInFlight_ = 0; /* 正在执行中的协议核心回调数 */
    /* 回调的闸门。回调对象自己持有一份，所以设备管理对象销毁之后再到回调也只在闸门上
     * 被挡住，不会碰已销毁的对象。 */
    std::shared_ptr<CallbackGate> gate_;
    std::thread timerThread_;
    std::condition_variable timerCv_;
};

} // namespace OneConnectApp

#endif // ONECONNECT_APP_DEVICE_CONTROLLER_H
