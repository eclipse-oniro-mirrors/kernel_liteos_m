/*
 * 已接入设备记录（应用沙箱里的 JSON 文件）的电脑版测试。
 */

#include "paired_device_store.h"

#include <gtest/gtest.h>

#include <unistd.h>

#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

namespace OneConnectApp {
namespace {

std::string TempStorePath()
{
    static int counter = 0;
    return ::testing::TempDir() + "/oneconnect_paired_store_" + std::to_string(getpid()) + "_"
        + std::to_string(counter++) + ".json";
}

PairedDevice SampleDevice(const std::string& udid)
{
    PairedDevice device;
    device.udid = udid;
    device.devId = "0123456789abcdef0123456789abcdef";
    device.authCodeId = "fedcba9876543210fedcba9876543210";
    device.authCode = "00112233445566778899aabbccddeeff";
    device.uidHash = "A1B2C3D4E5F60718293A4B5C6D7E8F90A1B2C3D4E5F60718293A4B5C6D7E8F90";
    device.prodId = "00414";
    device.deviceSn = "VC-*901";
    device.baseUrl = "192.168.137.1";
    return device;
}

void WriteText(const std::string& path, const std::string& text)
{
    std::ofstream out(path);
    out << text;
}

TEST(PairedDeviceStoreTest, SaveThenLoadRoundTripsEveryField)
{
    const std::string path = TempStorePath();
    PairedDeviceStore store(path);
    const PairedDevice saved = SampleDevice("UDID-1");

    ASSERT_TRUE(store.Save({ saved }));
    std::vector<PairedDevice> loaded;
    ASSERT_TRUE(store.Load(loaded));
    ASSERT_EQ(1u, loaded.size());
    EXPECT_EQ("UDID-1", loaded[0].udid);
    EXPECT_EQ("0123456789abcdef0123456789abcdef", loaded[0].devId);
    EXPECT_EQ("fedcba9876543210fedcba9876543210", loaded[0].authCodeId);
    EXPECT_EQ("00112233445566778899aabbccddeeff", loaded[0].authCode);
    EXPECT_EQ("A1B2C3D4E5F60718293A4B5C6D7E8F90A1B2C3D4E5F60718293A4B5C6D7E8F90", loaded[0].uidHash);
    EXPECT_EQ("00414", loaded[0].prodId);
    EXPECT_EQ("VC-*901", loaded[0].deviceSn);
    EXPECT_EQ("192.168.137.1", loaded[0].baseUrl);
    ::remove(path.c_str());
}

TEST(PairedDeviceStoreTest, LoadReturnsEmptyListWhenFileIsMissing)
{
    const std::string path = TempStorePath();
    PairedDeviceStore store(path);

    std::vector<PairedDevice> loaded;
    EXPECT_TRUE(store.Load(loaded));
    EXPECT_TRUE(loaded.empty());
}

TEST(PairedDeviceStoreTest, LoadReportsCorruptedFile)
{
    const std::string path = TempStorePath();
    WriteText(path, "{\"version\":1,\"devices\":[{\"udid\":\"A\"");
    PairedDeviceStore store(path);

    std::vector<PairedDevice> loaded;
    EXPECT_FALSE(store.Load(loaded));
    EXPECT_TRUE(loaded.empty());
    ::remove(path.c_str());
}

TEST(PairedDeviceStoreTest, LoadSkipsEntriesWithoutUdid)
{
    const std::string path = TempStorePath();
    WriteText(path, "{\"version\":1,\"devices\":[{\"devId\":\"orphan\"},"
        "{\"udid\":\"UDID-KEEP\",\"devId\":\"kept\",\"prodId\":\"00414\"}]}");
    PairedDeviceStore store(path);

    std::vector<PairedDevice> loaded;
    ASSERT_TRUE(store.Load(loaded));
    ASSERT_EQ(1u, loaded.size());
    EXPECT_EQ("UDID-KEEP", loaded[0].udid);
    EXPECT_EQ("kept", loaded[0].devId);
    ::remove(path.c_str());
}

TEST(PairedDeviceStoreTest, SaveReplacesPreviousRecords)
{
    const std::string path = TempStorePath();
    PairedDeviceStore store(path);
    ASSERT_TRUE(store.Save({ SampleDevice("UDID-1"), SampleDevice("UDID-2") }));

    ASSERT_TRUE(store.Save({ SampleDevice("UDID-3") }));
    std::vector<PairedDevice> loaded;
    ASSERT_TRUE(store.Load(loaded));
    ASSERT_EQ(1u, loaded.size());
    EXPECT_EQ("UDID-3", loaded[0].udid);
    ::remove(path.c_str());
}

} // namespace
} // namespace OneConnectApp
