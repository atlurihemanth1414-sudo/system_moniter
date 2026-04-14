#include <gtest/gtest.h>
#include "monitors/DiskMonitor.h"
#include <fstream>
#include <cstdio>
#include <unistd.h>

class DiskMonitorDeepTest : public ::testing::Test {
protected:
    const std::string mockMounts = "mock_mounts.txt";
    const std::string mockStats = "mock_diskstats.txt";
    void SetUp() override { 
        std::remove(mockMounts.c_str());
        std::remove(mockStats.c_str());
    }
    void TearDown() override {
        std::remove(mockMounts.c_str());
        std::remove(mockStats.c_str());
    }
};

TEST_F(DiskMonitorDeepTest, IORateCalculation) {
    // Initial read
    std::ofstream s1(mockStats);
    // Major Minor Name reads_completed reads_merged sectors_read ms_reading writes_completed writes_merged sectors_written ...
    s1 << "8 0 sda 100 0 1000 0 100 0 1000 0\n";
    s1.close();

    DiskMonitor mon(mockMounts, mockStats);
    mon.read(); 

    // Wait 1s and update stats
    usleep(1000000); 
    std::ofstream s2(mockStats);
    // +1000 sectors read (512,000 bytes), +2000 sectors written (1,024,000 bytes)
    s2 << "8 0 sda 200 0 2000 0 200 0 3000 0\n";
    s2.close();
    
    mon.read();
    
    EXPECT_GT(mon.readBytesPerSec(), 500000.0);
    EXPECT_LT(mon.readBytesPerSec(), 520000.0);
    EXPECT_GT(mon.writeBytesPerSec(), 1000000.0);
}

TEST_F(DiskMonitorDeepTest, EmptyStats) {
    std::ofstream s(mockStats);
    s << "";
    s.close();
    DiskMonitor mon(mockMounts, mockStats);
    mon.read();
    EXPECT_DOUBLE_EQ(mon.readBytesPerSec(), 0.0);
}
