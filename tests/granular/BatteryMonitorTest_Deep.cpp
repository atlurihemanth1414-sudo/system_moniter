#include <gtest/gtest.h>
#include "monitors/BatteryMonitor.h"
#include <fstream>
#include <cstdio>
#include <filesystem>

namespace fs = std::filesystem;

class BatteryMonitorDeepTest : public ::testing::Test {
protected:
    const std::string mockRoot = "mock_sys_battery/";
    void SetUp() override {
        fs::create_directories(mockRoot + "BAT0");
    }
    void TearDown() override {
        fs::remove_all(mockRoot);
    }
    void writeVal(const std::string& file, const std::string& val) {
        std::ofstream out(mockRoot + "BAT0/" + file);
        out << val;
    }
};

TEST_F(BatteryMonitorDeepTest, FullStatus) {
    writeVal("capacity", "95");
    writeVal("status", "Charging");
    writeVal("power_now", "15000000"); // 15W
    
    BatteryMonitor mon(mockRoot);
    mon.read();
    
    EXPECT_TRUE(mon.hasBattery());
    EXPECT_DOUBLE_EQ(mon.percent(), 95.0);
    EXPECT_EQ(mon.status(), "Charging");
    EXPECT_NEAR(mon.powerDrawWatts(), 15.0, 0.1);
}

TEST_F(BatteryMonitorDeepTest, DischargingFallback) {
    writeVal("capacity", "20");
    writeVal("status", "Discharging");
    writeVal("voltage_now", "12000000"); // 12V
    writeVal("current_now", "1000000");  // 1A -> 12W
    
    BatteryMonitor mon(mockRoot);
    mon.read();
    
    EXPECT_NEAR(mon.powerDrawWatts(), 12.0, 0.1);
}

TEST_F(BatteryMonitorDeepTest, NoBattery) {
    fs::remove_all(mockRoot);
    fs::create_directories(mockRoot);
    BatteryMonitor mon(mockRoot);
    mon.read();
    EXPECT_FALSE(mon.hasBattery());
}
