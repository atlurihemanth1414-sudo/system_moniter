#include <gtest/gtest.h>
#include "monitors/EnergyMonitor.h"
#include <fstream>
#include <cstdio>
#include <filesystem>
#include <unistd.h>

namespace fs = std::filesystem;

class EnergyMonitorDeepTest : public ::testing::Test {
protected:
    const std::string mockProc = "mock_proc_energy/";
    const std::string mockSys = "mock_sys_energy/";
    
    void SetUp() override {
        fs::create_directories(mockProc);
        fs::create_directories(mockSys + "class/powercap/intel-rapl:0");
        fs::create_directories(mockSys + "class/power_supply");
    }
    
    void TearDown() override {
        fs::remove_all(mockProc);
        fs::remove_all(mockSys);
    }
};

TEST_F(EnergyMonitorDeepTest, RaplPowerCalculation) {
    std::string raplPath = mockSys + "class/powercap/intel-rapl:0/";
    std::ofstream(raplPath + "energy_uj") << "100000000"; // 100J
    
    EnergyMonitor mon(mockProc, mockSys);
    mon.read(); // Baseline

    usleep(1000000);
    
    std::ofstream(raplPath + "energy_uj") << "115000000"; // +15J in 1s -> 15W
    mon.read();
    
    EXPECT_TRUE(mon.hasHardwareEnergy());
    EXPECT_NEAR(mon.packagePowerW(), 15.0, 1.0);
}

TEST_F(EnergyMonitorDeepTest, AppEnergyAttribution) {
    // Mock /proc/stat
    std::ofstream(mockProc + "stat") << "cpu 1000 0 0 0 0 0 0 0 0 0\n";
    
    // Mock a process
    fs::create_directories(mockProc + "100");
    std::ofstream(mockProc + "100/stat") << "100 (test-app) S 1 100 0 0 0 0 0 0 0 0 100 0 0 0\n";
    
    EnergyMonitor mon(mockProc, mockSys);
    mon.read(); // Baseline
    
    usleep(1000000);
    
    // System delta = 1000 ticks, App delta = 500 ticks -> 50% share
    std::ofstream(mockProc + "stat") << "cpu 2000 0 0 0 0 0 0 0 0 0\n";
    std::ofstream(mockProc + "100/stat") << "100 (test-app) S 1 100 0 0 0 0 0 0 0 0 600 0 0 0\n";
    
    mon.read();
    
    auto apps = mon.perAppEnergy();
    ASSERT_FALSE(apps.empty());
    EXPECT_EQ(apps[0].appName, "test-app");
    EXPECT_NEAR(apps[0].percent, 100.0, 0.1);
}
