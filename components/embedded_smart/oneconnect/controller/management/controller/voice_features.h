/*
 * 读取设备的麦克风和扬声器特征（特征的定义见 docs/contracts/wake-event.md 第 1 节）。
 *
 * 设备回读语音服务的状态时带着这两个特征。读它的指令（发给设备管理的 Ask）由调用方给出：
 * 字符状态数组里一个不带 data 的元素就是「读取这个服务」。设备上报过一次之后特征就知道了，
 * 特征是设备的属性，读到一次就一直有效。
 */

#ifndef ONECONNECT_APP_VOICE_FEATURES_H
#define ONECONNECT_APP_VOICE_FEATURES_H

#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <string>

#include "device_report.h"

namespace OneConnectApp {

class VoiceFeatureReader {
public:
    /* 发出让设备回读状态的指令；返回指令是否已经发出去。 */
    using Ask = std::function<bool()>;

    /* 设备的一条上报交进来（任何线程）。上报里带着特征时记下它们，并唤醒正在等待的读取。 */
    void Offer(const std::string& report);

    /* 读设备的特征：已经读到过时直接给出；否则发出指令，在 timeout 内等带着特征的上报，
     * 等不到时再试，最多 attempts 次。指令发不出去时不再等待。返回是否读到了。 */
    bool Read(const Ask& ask, std::chrono::milliseconds timeout, int attempts);

    /* 已经从设备的上报里读到过特征。 */
    bool Known() const;
    /* 读到的特征（Known() 为真之后才有意义）。 */
    VoiceFeatures Features() const;

private:
    mutable std::mutex mutex_;
    std::condition_variable changed_; /* 读到了特征 */
    VoiceFeatures features_;
    bool known_ = false;
};

} // namespace OneConnectApp

#endif // ONECONNECT_APP_VOICE_FEATURES_H
