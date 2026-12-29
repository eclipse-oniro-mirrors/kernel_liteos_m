/*
 * 读取设备的麦克风和扬声器特征的电脑版测试。解析上报的那一部分在
 * device_report_test.cpp 里；这里测的是限时等待：用替身模拟设备的应答、不应答和应答来晚。
 * 上报的样例取自 docs/contracts/wake-event.md 第 1 节和第 3 节。
 */

#include "voice_features.h"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <string>
#include <thread>

namespace OneConnectApp {
namespace {

/* 真实摄像头：有麦克风、没有扬声器 */
const char* kCameraReport = R"({"services":[{"sid":"switch","data":{"on":0}},)"
    R"({"sid":"cust.voice","data":{"mic":true,"speaker":false}}],"seq":4})";
/* 虚拟摄像头：都有 */
const char* kVirtualCameraReport =
    R"({"services":[{"sid":"cust.voice","data":{"mic":true,"speaker":true}}],"seq":5})";

/* 等待的上限：设备应当应答的用例里放宽一些，免得机器忙时误判 */
constexpr auto kGenerous = std::chrono::milliseconds(5000);
/* 设备不应答的用例里用短一些的时限，让测试快 */
constexpr auto kShort = std::chrono::milliseconds(40);

TEST(VoiceFeatureReaderTest, RemembersTheFeaturesOfAReport)
{
    VoiceFeatureReader reader;
    EXPECT_FALSE(reader.Known());

    reader.Offer(kCameraReport);

    EXPECT_TRUE(reader.Known());
    EXPECT_TRUE(reader.Features().mic);
    EXPECT_FALSE(reader.Features().speaker);
}

TEST(VoiceFeatureReaderTest, RemembersTheLatestReport)
{
    VoiceFeatureReader reader;
    reader.Offer(kCameraReport);
    reader.Offer(kVirtualCameraReport);

    EXPECT_TRUE(reader.Features().speaker);
}

TEST(VoiceFeatureReaderTest, ReturnsKnownFeaturesWithoutAskingTheDevice)
{
    VoiceFeatureReader reader;
    reader.Offer(kVirtualCameraReport);
    int asks = 0;

    const bool read = reader.Read([&] {
        ++asks;
        return true;
    }, kGenerous, 2);

    EXPECT_TRUE(read);
    EXPECT_EQ(0, asks);
}

TEST(VoiceFeatureReaderTest, AsksTheDeviceAndWaitsForItsReport)
{
    VoiceFeatureReader reader;
    std::atomic<int> asks { 0 };
    /* 设备：收到指令后过一会儿才上报。一直等不到指令时到时间就退出，不让测试挂住 */
    const auto giveUpAt = std::chrono::steady_clock::now() + kGenerous;
    std::thread device([&] {
        while (asks.load() == 0 && std::chrono::steady_clock::now() < giveUpAt) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        if (asks.load() > 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            reader.Offer(kCameraReport);
        }
    });

    const bool read = reader.Read([&] {
        ++asks;
        return true;
    }, kGenerous, 2);
    device.join();

    EXPECT_TRUE(read);
    EXPECT_EQ(1, asks);
    EXPECT_TRUE(reader.Features().mic);
    EXPECT_FALSE(reader.Features().speaker);
}

TEST(VoiceFeatureReaderTest, GivesUpAfterTheRetriesWhenTheDeviceDoesNotAnswer)
{
    VoiceFeatureReader reader;
    int asks = 0;
    const auto startedAt = std::chrono::steady_clock::now();

    const bool read = reader.Read([&] {
        ++asks;
        return true;
    }, kShort, 2);
    const auto elapsed = std::chrono::steady_clock::now() - startedAt;

    EXPECT_FALSE(read);
    EXPECT_EQ(2, asks);
    /* 两次都等满了时限才放弃 */
    EXPECT_GE(elapsed, kShort + kShort);
}

TEST(VoiceFeatureReaderTest, UsesAReportThatArrivesAfterTheWaitEnded)
{
    VoiceFeatureReader reader;
    EXPECT_FALSE(reader.Read([] { return true; }, kShort, 1));

    /* 设备的应答来晚了 */
    reader.Offer(kVirtualCameraReport);

    int asks = 0;
    const bool read = reader.Read([&] {
        ++asks;
        return true;
    }, kGenerous, 2);
    EXPECT_TRUE(read);
    EXPECT_EQ(0, asks);
}

TEST(VoiceFeatureReaderTest, DoesNotWaitWhenTheCommandCannotBeSent)
{
    VoiceFeatureReader reader;
    int asks = 0;
    const auto startedAt = std::chrono::steady_clock::now();

    const bool read = reader.Read([&] {
        ++asks;
        return false; /* 指令没有发出去（会话已经断了） */
    }, kGenerous, 3);
    const auto elapsed = std::chrono::steady_clock::now() - startedAt;

    EXPECT_FALSE(read);
    EXPECT_EQ(1, asks);
    EXPECT_LT(elapsed, kGenerous);
}

} // namespace
} // namespace OneConnectApp
