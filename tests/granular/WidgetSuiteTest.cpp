#include <gtest/gtest.h>
#include <QApplication>
#include "widgets/MetricsTab.h"
#include "widgets/ProcessesTab.h"

TEST(WidgetTest, MetricsTabInstantiation) {
    EXPECT_NO_THROW({
        MetricsTab tab;
        tab.show();
        tab.hide();
    });
}

TEST(WidgetTest, ProcessesTabInstantiation) {
    EXPECT_NO_THROW({
        ProcessesTab tab;
        tab.show();
        tab.hide();
    });
}
