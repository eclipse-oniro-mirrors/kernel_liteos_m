/*
 * 设备上报解析（有人经过事件、唤醒上报、指令回执）的电脑版测试。载荷样例取自两项目
 * 共用的契约：docs/contracts/person-passed-event.md 第 2 节、docs/contracts/wake-event.md
 * 第 2 节、docs/contracts/unpair-command.md。
 */

#include "device_report.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace OneConnectApp {
namespace {

const char* kPersonPassedReport = R"({"services":[{"sid":"cust.detection","data":{)"
    R"("eventType":"cust.personPassed","eventId":"1f0a2b3c4d5e6f708192a3b4",)"
    R"("timestamp":1767225600123}}],"seq":7})";

const char* kSwitchStateReport = R"({"services":[{"sid":"switch","data":{"on":0}}],"seq":0})";

TEST(DeviceReportTest, ServiceIdsFollowReportOrder)
{
    const std::string report = R"({"services":[{"sid":"switch","data":{"on":1}},)"
        R"({"sid":"cust.detection","data":{"eventType":"cust.personPassed"}}],"seq":3})";

    const std::vector<std::string> ids = ReportServiceIds(report);
    ASSERT_EQ(2u, ids.size());
    EXPECT_EQ("switch", ids[0]);
    EXPECT_EQ("cust.detection", ids[1]);
}

TEST(DeviceReportTest, ServiceIdsAreEmptyWhenReportIsNotParseable)
{
    EXPECT_TRUE(ReportServiceIds("not json").empty());
    EXPECT_TRUE(ReportServiceIds(R"({"seq":1})").empty());
}

TEST(DeviceReportTest, PersonPassedIsTakenFromTheDetectionService)
{
    PersonPassedEvent event;
    ASSERT_TRUE(FindPersonPassed(kPersonPassedReport, event));
    EXPECT_EQ("1f0a2b3c4d5e6f708192a3b4", event.eventId);
    EXPECT_EQ(1767225600123, event.timestampMs);
}

TEST(DeviceReportTest, PersonPassedIsAbsentFromOrdinaryStateReports)
{
    PersonPassedEvent event;
    EXPECT_FALSE(FindPersonPassed(kSwitchStateReport, event));
    EXPECT_FALSE(FindPersonPassed("", event));
}

TEST(DeviceReportTest, PersonPassedIsFoundAmongOtherServices)
{
    const std::string report = R"({"services":[{"sid":"switch","data":{"on":0}},)"
        R"({"sid":"cust.detection","data":{"eventType":"cust.personPassed","eventId":"ab12"}},)"
        R"({"sid":"cust.unpair","data":{"unpair":0}}],"seq":9})";

    PersonPassedEvent event;
    ASSERT_TRUE(FindPersonPassed(report, event));
    EXPECT_EQ("ab12", event.eventId);
    EXPECT_EQ(0, event.timestampMs); /* 报文里没有时间戳时保持 0 */
}

TEST(DeviceReportTest, DetectionServiceWithoutTheEventIsNotPersonPassed)
{
    const std::string report = R"({"services":[{"sid":"cust.detection",)"
        R"("data":{"eventType":"cust.otherEvent"}}]})";

    PersonPassedEvent event;
    EXPECT_FALSE(FindPersonPassed(report, event));
}

TEST(DeviceReportTest, ReceiptIsRecognisedByServiceName)
{
    const std::string report = R"({"services":[{"sid":"switch","data":{"on":0}},)"
        R"({"sid":"cust.unpair","data":{"unpair":0}}],"seq":4})";

    EXPECT_TRUE(ReportHasService(report, "cust.unpair"));
    EXPECT_TRUE(ReportHasService(report, "switch"));
    EXPECT_FALSE(ReportHasService(report, "cust.detection"));
    EXPECT_FALSE(ReportHasService("garbage", "cust.unpair"));
}

/* 唤醒上报的线格式（docs/contracts/wake-event.md 第 2 节）：服务 cust.voice，事件
 * cust.wake，带 wakeId、score、loudness、timestamp。 */
const char* kWakeReport = R"({"services":[{"sid":"cust.voice","data":{)"
    R"("eventType":"cust.wake","wakeId":"0a1b2c3d4e5f60718293a4b5",)"
    R"("score":88.5,"loudness":40,"timestamp":1767225600123}}],"seq":9})";

TEST(DeviceReportTest, WakeReportIsTakenFromTheVoiceService)
{
    WakeReportEvent event;
    ASSERT_TRUE(FindWakeReport(kWakeReport, event));
    EXPECT_EQ("0a1b2c3d4e5f60718293a4b5", event.wakeId);
    EXPECT_DOUBLE_EQ(88.5, event.score);
    EXPECT_DOUBLE_EQ(40, event.loudness);
    EXPECT_EQ(1767225600123, event.timestampMs);
}

TEST(DeviceReportTest, WakeReportIsAbsentFromOtherReports)
{
    WakeReportEvent event;
    EXPECT_FALSE(FindWakeReport(kPersonPassedReport, event));
    EXPECT_FALSE(FindWakeReport(kSwitchStateReport, event));
    EXPECT_FALSE(FindWakeReport("", event));
}

TEST(DeviceReportTest, WakeReportIsFoundAmongOtherServices)
{
    const std::string report = R"({"services":[{"sid":"switch","data":{"on":0}},)"
        R"({"sid":"cust.voice","data":{"eventType":"cust.wake","wakeId":"ab12",)"
        R"("score":90,"loudness":35}}],"seq":3})";

    WakeReportEvent event;
    ASSERT_TRUE(FindWakeReport(report, event));
    EXPECT_EQ("ab12", event.wakeId);
    EXPECT_DOUBLE_EQ(90, event.score);
    EXPECT_DOUBLE_EQ(35, event.loudness);
    EXPECT_EQ(0, event.timestampMs); /* 报文里没有时间戳时保持 0 */
}

TEST(DeviceReportTest, VoiceServiceWithoutTheEventIsNotWakeReport)
{
    const std::string report = R"({"services":[{"sid":"cust.voice",)"
        R"("data":{"eventType":"cust.otherEvent"}}]})";

    WakeReportEvent event;
    EXPECT_FALSE(FindWakeReport(report, event));
}

/* 麦克风和扬声器的特征（docs/contracts/wake-event.md 第 1 节）：服务 cust.voice 的只读特征，
 * 设备回读状态时带着。 */
TEST(DeviceReportTest, VoiceFeaturesAreTakenFromTheVoiceService)
{
    /* 真实摄像头的声明：有麦克风、没有扬声器 */
    const std::string report = R"({"services":[{"sid":"switch","data":{"on":0}},)"
        R"({"sid":"cust.voice","data":{"mic":true,"speaker":false}}],"seq":4})";

    VoiceFeatures features;
    ASSERT_TRUE(FindVoiceFeatures(report, features));
    EXPECT_TRUE(features.mic);
    EXPECT_FALSE(features.speaker);
}

TEST(DeviceReportTest, WakeReportOfTheVoiceServiceIsNotVoiceFeatures)
{
    VoiceFeatures features;
    EXPECT_FALSE(FindVoiceFeatures(kWakeReport, features));
}

TEST(DeviceReportTest, VoiceFeaturesNeedBothBooleans)
{
    VoiceFeatures features;
    EXPECT_FALSE(FindVoiceFeatures(R"({"services":[{"sid":"cust.voice","data":{"mic":true}}],"seq":1})",
        features));
    EXPECT_FALSE(FindVoiceFeatures(
        R"({"services":[{"sid":"cust.voice","data":{"mic":"true","speaker":"false"}}],"seq":1})", features));
    EXPECT_FALSE(FindVoiceFeatures(kSwitchStateReport, features));
    EXPECT_FALSE(FindVoiceFeatures("", features));
}

} // namespace
} // namespace OneConnectApp
