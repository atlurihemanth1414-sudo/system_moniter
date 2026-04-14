#include <gtest/gtest.h>
#include "monitors/BatteryTracker.h"
#include <fstream>
#include <cstdio>
#include <filesystem>
#include <unistd.h>

namespace fs = std::filesystem;

class BatteryTrackerDeepTest : public ::testing::Test {
protected:
    const std::string mockDb = "test_tracker.db";
    const std::string mockProc = "mock_proc_tracker/";
    const std::string mockSys = "mock_sys_tracker/";
    
    void SetUp() override {
        std::remove(mockDb.c_str());
        fs::create_directories(mockProc);
        fs::create_directories(mockSys + "class/power_supply/BAT0");
    }
    
    void TearDown() override {
        std::remove(mockDb.c_str());
        fs::remove_all(mockProc);
        fs::remove_all(mockSys);
    }
};

TEST_F(BatteryTrackerDeepTest, AttributionAndDatabasePersistence) {
    // 10W drain
    std::ofstream(mockSys + "class/power_supply/BAT0/power_now") << "10000000\n";
    std::ofstream(mockProc + "stat") << "cpu 1000 0 0 0 0 0 0 0 0 0\n";
    
    fs::create_directories(mockProc + "500");
    std::ofstream(mockProc + "500/stat") << "500 (heavy-app) S 1 500 0 0 0 0 0 0 0 0 100 0 0 0\n";
    
    {
        BatteryTracker tracker(mockDb, mockProc, mockSys);
        ASSERT_TRUE(tracker.hasBattery());
        tracker.tick(); // Baseline
        
        // App uses 100% of CPU delta (100 ticks)
        std::ofstream(mockProc + "stat") << "cpu 1100 0 0 0 0 0 0 0 0 0\n";
        std::ofstream(mockProc + "500/stat") << "500 (heavy-app) S 1 500 0 0 0 0 0 0 0 0 200 0 0 0\n";
        
        tracker.tick();
        
        auto drain = tracker.currentDrain();
        ASSERT_FALSE(drain.empty());
        EXPECT_EQ(drain[0].appName, "heavy-app");
        EXPECT_NEAR(drain[0].drainPercent, 100.0, 0.1);
    }
    
    // Re-open tracker and check if database persistent
    {
        BatteryTracker tracker(mockDb, mockProc, mockSys);
        auto stats = tracker.weeklyStats();
        ASSERT_FALSE(stats.empty());
        EXPECT_EQ(stats[0].appName, "heavy-app");
        EXPECT_GT(stats[0].totalWh, 0.0);
    }
}
