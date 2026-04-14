#include <gtest/gtest.h>
#include "monitors/MemoryMonitor.h"
#include <fstream>
#include <cstdio>

class MemoryMonitorDeepTest : public ::testing::Test {
protected:
    const std::string mockFile = "mock_meminfo.txt";
    void SetUp() override { std::remove(mockFile.c_str()); }
    void TearDown() override { std::remove(mockFile.c_str()); }
    void writeMock(const std::string& data) {
        std::ofstream out(mockFile);
        out << data;
    }
};

TEST_F(MemoryMonitorDeepTest, Usage0Percent) {
    writeMock("MemTotal:        1000000 kB\n"
              "MemAvailable:    1000000 kB\n"
              "SwapTotal:        500000 kB\n"
              "SwapFree:         500000 kB\n");
    MemoryMonitor mon(mockFile);
    mon.read();
    EXPECT_DOUBLE_EQ(mon.usagePercent(), 0.0);
    EXPECT_DOUBLE_EQ(mon.usedMB(), 0.0);
}

TEST_F(MemoryMonitorDeepTest, Usage50Percent) {
    writeMock("MemTotal:        1000000 kB\n"
              "MemAvailable:     500000 kB\n"
              "SwapTotal:             0 kB\n"
              "SwapFree:              0 kB\n");
    MemoryMonitor mon(mockFile);
    mon.read();
    EXPECT_NEAR(mon.usagePercent(), 50.0, 0.1);
}

TEST_F(MemoryMonitorDeepTest, Usage100Percent) {
    writeMock("MemTotal:        1000000 kB\n"
              "MemAvailable:          0 kB\n");
    MemoryMonitor mon(mockFile);
    mon.read();
    EXPECT_DOUBLE_EQ(mon.usagePercent(), 100.0);
}

TEST_F(MemoryMonitorDeepTest, SwapUsage) {
    writeMock("MemTotal:        1000000 kB\n"
              "MemAvailable:     800000 kB\n"
              "SwapTotal:        1000000 kB\n"
              "SwapFree:          250000 kB\n");
    MemoryMonitor mon(mockFile);
    mon.read();
    EXPECT_NEAR(mon.swapUsedMB(), 732.42, 0.1);
}

TEST_F(MemoryMonitorDeepTest, MissingFile) {
    MemoryMonitor mon("non_existent_file");
    EXPECT_NO_THROW(mon.read());
    EXPECT_DOUBLE_EQ(mon.totalMB(), 0.0);
}
