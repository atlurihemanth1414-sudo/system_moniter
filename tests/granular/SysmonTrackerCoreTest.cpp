#include <gtest/gtest.h>
#include "daemon/sysmon-tracker-core.h"

// Note: Testing daemon logic often involves system calls; 
// here we focus on the testable logic units like normalization.

TEST(SysmonTrackerCoreTest, NormalizeAppName) {
    EXPECT_EQ(normalize("Brave Browser"), "brave");
    EXPECT_EQ(normalize("Code - Insiders"), "vscode");
    EXPECT_EQ(normalize("NotRecognizedApp"), "NotRecognizedApp");
}

TEST(SysmonTrackerCoreTest, GetDbPath) {
    std::string path = getDbPath();
    EXPECT_TRUE(path.find("sysmon.db") != std::string::npos);
}

TEST(SysmonTrackerCoreTest, OpenAndRecord) {
    sqlite3 *db = openDb();
    ASSERT_NE(db, nullptr);
    EXPECT_NO_THROW(recordTime(db, "test_app", "2026-04-13", 10));
    sqlite3_close(db);
}
