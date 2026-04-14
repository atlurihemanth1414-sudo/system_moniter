#include <gtest/gtest.h>
#include "monitors/CpuMonitor.h"
#include <fstream>
#include <cstdio>
#include <string>

// Retain live test to ensure default param fallback reads real system correctly
TEST(CpuMonitorLiveTest, InstantiationAndLiveRead) {
    CpuMonitor monitor;
    EXPECT_NO_THROW(monitor.read());
    EXPECT_GE(monitor.overallUsage(), 0.0);
    EXPECT_LE(monitor.overallUsage(), 100.0);
    EXPECT_GE(monitor.coreCount(), 0);
}

// Advanced mock suite for edge limits
class CpuMonitorMockTest : public ::testing::Test {
protected:
    const std::string mockFile = "mock_stat.txt";

    void SetUp() override {
        std::remove(mockFile.c_str());
    }

    void TearDown() override {
        std::remove(mockFile.c_str());
    }

    void writeMockData(const std::string& data) {
        std::ofstream out(mockFile);
        out << data;
    }
};

TEST_F(CpuMonitorMockTest, MissingFileResilience) {
    std::remove(mockFile.c_str());
    CpuMonitor monitor(mockFile);
    EXPECT_NO_THROW(monitor.read());
    EXPECT_DOUBLE_EQ(monitor.overallUsage(), 0.0);
}

// Tests initial delta calculation on very first read
TEST_F(CpuMonitorMockTest, InitialDeltaIsZero) {
    writeMockData("cpu  100 0 100 200 0 0 0 0\n");
    CpuMonitor monitor(mockFile);
    monitor.read();
    EXPECT_DOUBLE_EQ(monitor.overallUsage(), 0.0);
}

// Test 0% usage (all ticks go into idle state across delta step)
TEST_F(CpuMonitorMockTest, Calculate0PercentUsage) {
    writeMockData("cpu  100 0 100 200 0 0 0 0\ncpu0 100 0 100 200 0 0 0 0\n");
    CpuMonitor monitor(mockFile);
    monitor.read();

    // +100 idle ticks, +0 active ticks -> usage 0%
    writeMockData("cpu  100 0 100 300 0 0 0 0\ncpu0 100 0 100 300 0 0 0 0\n");
    monitor.read();

    EXPECT_DOUBLE_EQ(monitor.overallUsage(), 0.0);
    ASSERT_EQ(monitor.coreCount(), 1);
    EXPECT_DOUBLE_EQ(monitor.perCoreUsage()[0], 0.0);
}

// Test 100% usage (all ticks go into active state across delta step)
TEST_F(CpuMonitorMockTest, Calculate100PercentUsage) {
    writeMockData("cpu  100 0 100 200 0 0 0 0\ncpu0 100 0 100 200 0 0 0 0\n");
    CpuMonitor monitor(mockFile);
    monitor.read();

    // +50 user ticks, +50 sys ticks, +0 idle ticks -> usage 100%
    writeMockData("cpu  150 0 150 200 0 0 0 0\ncpu0 150 0 150 200 0 0 0 0\n");
    monitor.read();

    EXPECT_DOUBLE_EQ(monitor.overallUsage(), 100.0);
    ASSERT_EQ(monitor.coreCount(), 1);
    EXPECT_DOUBLE_EQ(monitor.perCoreUsage()[0], 100.0);
}

// Test exactly 50% usage limit
TEST_F(CpuMonitorMockTest, Calculate50PercentUsage) {
    writeMockData("cpu  100 0 0 100 0 0 0 0\n");
    CpuMonitor monitor(mockFile);
    monitor.read();

    // +50 user ticks (active), +50 idle ticks. Total delta = 100.
    writeMockData("cpu  150 0 0 150 0 0 0 0\n");
    monitor.read();

    EXPECT_DOUBLE_EQ(monitor.overallUsage(), 50.0);
}
