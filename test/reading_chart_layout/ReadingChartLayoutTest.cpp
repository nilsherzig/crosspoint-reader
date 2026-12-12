#include <gtest/gtest.h>

#include "ReadingChartLayout.h"

namespace rc = readingchart;

TEST(ReadingChartLayout, BarsStayInsideTheAreaForEveryMonthLengthAndWidth) {
  for (const int count : {24, 28, 29, 30, 31}) {
    for (int width = 1; width <= 800; ++width) {
      const rc::Bars bars = rc::layoutBars(16, width, count);
      ASSERT_GE(bars.barWidth, 1) << count << " bars in " << width;
      ASSERT_LE(bars.barWidth, bars.slot);
      ASSERT_GE(bars.originX, 16);
      if (width >= count) {
        ASSERT_LE(bars.originX + bars.slot * count, 16 + width) << count << " bars in " << width;
      }
    }
  }
}

TEST(ReadingChartLayout, PortraitAndLandscapeWidthsOfTheX4Pro) {
  const rc::Bars month = rc::layoutBars(16, 448, 31);
  EXPECT_EQ(month.slot, 14);
  EXPECT_EQ(month.barWidth, 11);
  EXPECT_EQ(month.originX, 16 + (448 - 14 * 31) / 2);

  const rc::Bars day = rc::layoutBars(16, 768, 24);
  EXPECT_EQ(day.slot, 32);
  EXPECT_EQ(day.barWidth, 24);
}

TEST(ReadingChartLayout, NothingToLayOut) {
  EXPECT_EQ(rc::layoutBars(10, 300, 0).barWidth, 0);
  EXPECT_EQ(rc::layoutBars(10, 0, 31).barWidth, 0);
}

TEST(ReadingChartLayout, BarHeightScalesAndKeepsShortSessionsVisible) {
  EXPECT_EQ(rc::barHeight(0, 3600, 100), 0);
  EXPECT_EQ(rc::barHeight(1800, 3600, 100), 50);
  EXPECT_EQ(rc::barHeight(3600, 3600, 100), 100);
  EXPECT_EQ(rc::barHeight(9999, 3600, 100), 100);  // never above the chart
  EXPECT_EQ(rc::barHeight(10, 3600, 100), 2);      // ten seconds still show
  EXPECT_EQ(rc::barHeight(10, 3600, 1), 1);
  EXPECT_EQ(rc::barHeight(10, 0, 100), 0);
  EXPECT_EQ(rc::barHeight(UINT32_MAX - 1, UINT32_MAX, 30000), 29999);  // no overflow
}

TEST(ReadingChartLayout, ScaleIsTheNextRoundDuration) {
  EXPECT_EQ(rc::scaleFor(0), 900u);
  EXPECT_EQ(rc::scaleFor(900), 900u);
  EXPECT_EQ(rc::scaleFor(901), 1800u);
  EXPECT_EQ(rc::scaleFor(2100), 3600u);  // 35 min on a 1 h scale
  EXPECT_EQ(rc::scaleFor(5040), 5400u);  // 1 h 24 min on a 1 h 30 min scale
  EXPECT_EQ(rc::scaleFor(86400), 86400u);
  EXPECT_EQ(rc::scaleFor(100000), 100000u);
}

TEST(ReadingChartLayout, TimelineColumnsCoverTheDayWithoutGaps) {
  for (const int width : {1, 446, 448, 766}) {
    EXPECT_EQ(rc::timelineSecond(0, width), 0u);
    EXPECT_EQ(rc::timelineSecond(width, width), 86400u);
    for (int column = 0; column < width; ++column) {
      ASSERT_LT(rc::timelineSecond(column, width), rc::timelineSecond(column + 1, width));
    }
  }
  EXPECT_EQ(rc::timelineSecond(224, 448), 43200u);  // noon in the middle
  EXPECT_EQ(rc::timelineSecond(3, 0), 0u);
}
