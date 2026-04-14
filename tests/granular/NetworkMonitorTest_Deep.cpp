#include <gtest/gtest.h>
#include "monitors/NetworkMonitor.h"
#include <fstream>
#include <cstdio>
#include <unistd.h>

class NetworkMonitorDeepTest : public ::testing::Test {
protected:
    const std::string mockFile = "mock_netdev.txt";
    void SetUp() override { std::remove(mockFile.c_str()); }
    void TearDown() override { std::remove(mockFile.c_str()); }
};

TEST_F(NetworkMonitorDeepTest, ThroughputCalculation) {
    std::ofstream f1(mockFile);
    f1 << "Inter-|   Receive                                                |  Transmit\n";
    f1 << " face |bytes    packets errs drop fifo frame compressed multicast|bytes    packets errs drop fifo colls carrier compressed\n";
    f1 << "  eth0:    1000      10    0    0    0     0          0         0     2000      20    0    0    0     0       0          0\n";
    f1.close();

    NetworkMonitor mon(mockFile);
    mon.read();

    usleep(1000000);

    std::ofstream f2(mockFile);
    f2 << "Inter-|   Receive                                                |  Transmit\n";
    f2 << " face |bytes    packets errs drop fifo frame compressed multicast|bytes    packets errs drop fifo colls carrier compressed\n";
    f2 << "  eth0:    2000      20    0    0    0     0          0         0     4000      40    0    0    0     0       0          0\n";
    f2.close();

    mon.read();

    EXPECT_NEAR(mon.rxBytesPerSec(), 1000.0, 50.0);
    EXPECT_NEAR(mon.txBytesPerSec(), 2000.0, 50.0);
}

TEST_F(NetworkMonitorDeepTest, MultipleInterfaces) {
    std::ofstream f(mockFile);
    f << "header\nheader\n";
    f << "  eth0: 100 0 0 0 0 0 0 0 200 0\n";
    f << " wlan0: 300 0 0 0 0 0 0 0 400 0\n";
    f.close();
    NetworkMonitor mon(mockFile);
    mon.read();
    EXPECT_EQ(mon.interfaces().size(), 2);
    EXPECT_EQ(mon.totalRxBytes(), 400);
}
