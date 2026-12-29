#include "voice_features.h"

namespace OneConnectApp {

void VoiceFeatureReader::Offer(const std::string& report)
{
    VoiceFeatures features;
    if (!FindVoiceFeatures(report, features)) {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        features_ = features;
        known_ = true;
    }
    changed_.notify_all();
}

bool VoiceFeatureReader::Read(const Ask& ask, std::chrono::milliseconds timeout, int attempts)
{
    std::unique_lock<std::mutex> lock(mutex_);
    for (int attempt = 0; attempt < attempts && !known_; ++attempt) {
        /* 指令在锁外发：发送可能要等一会儿，期间设备的上报要进得来 */
        lock.unlock();
        const bool sent = ask();
        lock.lock();
        if (!sent) {
            break; /* 指令没有发出去：会话已经断了，等也不会有应答 */
        }
        changed_.wait_for(lock, timeout, [this] { return known_; });
    }
    return known_;
}

bool VoiceFeatureReader::Known() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return known_;
}

VoiceFeatures VoiceFeatureReader::Features() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return features_;
}

} // namespace OneConnectApp
