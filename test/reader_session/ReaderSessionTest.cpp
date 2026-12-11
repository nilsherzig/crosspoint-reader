#include <gtest/gtest.h>

#include "ReaderSession.h"

namespace {

TEST(ReaderSession, UsesOnlyBoundedScalarState) { EXPECT_LE(sizeof(ReaderSession), 48u); }

void anchor(ReaderSession& session, uint32_t ms, int64_t epoch, int progress, bool fromChip = false) {
  session.onRenderComplete(ms, epoch, fromChip, progress);
}

void turnAndRender(ReaderSession& session, bool forward, bool succeeded, uint32_t ms, int64_t epoch, int progress) {
  session.noteTurn(forward, succeeded);
  session.onRenderComplete(ms, epoch, false, progress);
}

TEST(ReaderSession, IgnoresDwellsUnderTwoSeconds) {
  ReaderSession session;
  anchor(session, 1000, 100, 1000);
  turnAndRender(session, true, true, 2999, 102, 1100);

  EXPECT_EQ(session.durationSeconds(), 0u);
  EXPECT_FALSE(session.isEmitWorthy());
}

TEST(ReaderSession, AccumulatesSuccessfulForwardDwellsAndCompactsEndTime) {
  ReaderSession session;
  anchor(session, 1000, 100, 1000);
  turnAndRender(session, true, true, 6000, 105, 1100);
  turnAndRender(session, true, true, 13000, 112, 1200);

  EXPECT_EQ(session.startTime(), 100);
  EXPECT_EQ(session.durationSeconds(), 12u);
  EXPECT_EQ(session.endTime(), 112);
  EXPECT_EQ(session.endTime(), session.startTime() + session.durationSeconds());
  EXPECT_EQ(session.startProgressBp(), 1000);
  EXPECT_EQ(session.endProgressBp(), 1200);
  EXPECT_TRUE(session.isEmitWorthy());
}

TEST(ReaderSession, ExcludesBackwardSkipAndFailedTurns) {
  ReaderSession session;
  anchor(session, 1000, 100, 1000);
  turnAndRender(session, false, true, 11000, 110, 900);
  turnAndRender(session, true, false, 21000, 120, 1100);
  session.noteTurn(false, false);  // owner uses this signal for skips
  session.onRenderComplete(31000, 130, false, 2000);

  EXPECT_EQ(session.durationSeconds(), 0u);
}

TEST(ReaderSession, CapsOneDwellAtThirtyMinutes) {
  ReaderSession session;
  anchor(session, 1000, 100, 1000);
  turnAndRender(session, true, true, 3601000, 3700, 2000);

  EXPECT_EQ(session.durationSeconds(), 1800u);
  EXPECT_EQ(session.endTime(), 1900);
}

TEST(ReaderSession, KeepsFirstEpochAndProgressAcrossContributions) {
  ReaderSession session;
  anchor(session, 1000, 1000, 3000);
  turnAndRender(session, true, true, 5000, 1004, 3100);
  turnAndRender(session, true, true, 11000, 1010, 3300);

  EXPECT_EQ(session.startTime(), 1000);
  EXPECT_EQ(session.startProgressBp(), 3000);
  EXPECT_EQ(session.endProgressBp(), 3300);
  EXPECT_EQ(session.durationSeconds(), 10u);
}

TEST(ReaderSession, KeepsTheClockSourceOfTheStart) {
  ReaderSession session;
  anchor(session, 1000, 1000, 3000, true);
  turnAndRender(session, true, true, 5000, 1004, 3100);
  turnAndRender(session, true, true, 11000, 1010, 3300);
  EXPECT_EQ(session.startTime(), 1000);
  EXPECT_TRUE(session.startFromChip());

  session.reset();
  EXPECT_FALSE(session.startFromChip());
  anchor(session, 1000, 1000, 3000);
  turnAndRender(session, true, true, 5000, 1004, 3100);
  EXPECT_FALSE(session.startFromChip());
}

TEST(ReaderSession, ClampsProgressRangeAndMonotonicEnd) {
  ReaderSession session;
  anchor(session, 1000, 100, -50);
  turnAndRender(session, true, true, 7000, 106, 12000);
  turnAndRender(session, true, true, 13000, 112, 5000);

  EXPECT_EQ(session.startProgressBp(), 0);
  EXPECT_EQ(session.endProgressBp(), 10000);
}

TEST(ReaderSession, RequiresTenSecondsAndTrustedStart) {
  ReaderSession session;
  anchor(session, 1000, 0, 1000);
  turnAndRender(session, true, true, 11000, 10, 1100);
  EXPECT_EQ(session.durationSeconds(), 0u);

  turnAndRender(session, true, true, 20000, 19, 1200);
  EXPECT_EQ(session.durationSeconds(), 9u);
  EXPECT_FALSE(session.isEmitWorthy());

  turnAndRender(session, true, true, 22000, 21, 1300);
  EXPECT_EQ(session.durationSeconds(), 11u);
  EXPECT_TRUE(session.isEmitWorthy());
  EXPECT_GT(session.endTime(), session.startTime());
}

TEST(ReaderSession, ResetClearsSummaryAnchorAndPendingTurn) {
  ReaderSession session;
  anchor(session, 1000, 100, 1000);
  session.noteTurn(true, true);
  session.reset();
  session.onRenderComplete(12000, 111, false, 2000);

  EXPECT_EQ(session.startTime(), 0);
  EXPECT_EQ(session.durationSeconds(), 0u);
  EXPECT_EQ(session.startProgressBp(), 0);
  EXPECT_EQ(session.endProgressBp(), 0);
  EXPECT_FALSE(session.isEmitWorthy());
}

TEST(ReaderSession, MonotonicElapsedHandlesMillisWrap) {
  ReaderSession session;
  anchor(session, 0xfffffc18u, 100, 1000);
  turnAndRender(session, true, true, 4000u, 105, 1100);

  EXPECT_EQ(session.durationSeconds(), 5u);
}

// --- Progress covered by reading, as opposed to progress between two positions ---------------

// Renders a page that no page turn led to: a link, the chapter list, a percent jump or a sync.
void jump(ReaderSession& session, uint32_t ms, int64_t epoch, int progress) {
  session.onRenderComplete(ms, epoch, false, progress);
}

TEST(ReaderSession, FootnoteAtTheEndOfTheBookAddsNoReadProgress) {
  ReaderSession session;
  anchor(session, 0, 100, 600);
  turnAndRender(session, true, true, 60000, 160, 650);
  jump(session, 65000, 165, 9900);                       // footnote link
  turnAndRender(session, true, true, 75000, 175, 9910);  // the footnote runs onto a second page
  jump(session, 80000, 180, 650);                        // back to the text
  turnAndRender(session, true, true, 140000, 240, 700);

  EXPECT_EQ(session.readProgressBp(), 110u);  // 50 + 10 + 50, not 9300
  EXPECT_EQ(session.pagesRead(), 3u);
  EXPECT_EQ(session.positionBp(), 700);
  EXPECT_EQ(session.durationSeconds(), 130u);
}

TEST(ReaderSession, ChapterListJumpForwardCountsOnlyThePagesTurned) {
  ReaderSession session;
  anchor(session, 0, 100, 500);
  turnAndRender(session, true, true, 30000, 130, 520);
  jump(session, 40000, 140, 6000);
  turnAndRender(session, true, true, 70000, 170, 6020);
  turnAndRender(session, true, true, 100000, 200, 6040);

  EXPECT_EQ(session.readProgressBp(), 60u);
  EXPECT_EQ(session.pagesRead(), 3u);
  EXPECT_EQ(session.positionBp(), 6040);
}

TEST(ReaderSession, JumpBackAndRereadCountsThePagesReadAgain) {
  ReaderSession session;
  anchor(session, 0, 100, 5000);
  turnAndRender(session, true, true, 30000, 130, 5020);
  jump(session, 40000, 140, 1000);
  turnAndRender(session, true, true, 70000, 170, 1020);
  turnAndRender(session, true, true, 100000, 200, 1040);

  EXPECT_EQ(session.readProgressBp(), 60u);
  EXPECT_EQ(session.pagesRead(), 3u);
  EXPECT_EQ(session.positionBp(), 1040);  // where the reader is, not the furthest page seen
}

TEST(ReaderSession, ChapterSkipAddsNoReadProgress) {
  ReaderSession session;
  anchor(session, 0, 100, 1000);
  turnAndRender(session, true, true, 30000, 130, 1020);
  session.noteTurn(false, true);  // the owner reports a skip as not forward
  session.onRenderComplete(40000, 140, false, 3000);
  turnAndRender(session, true, true, 70000, 170, 3020);

  EXPECT_EQ(session.readProgressBp(), 40u);
  EXPECT_EQ(session.pagesRead(), 2u);
}

TEST(ReaderSession, SyncedPositionFromAnotherDeviceAddsNoReadProgress) {
  ReaderSession session;
  anchor(session, 0, 100, 200);
  turnAndRender(session, true, true, 30000, 130, 220);
  jump(session, 31000, 131, 4500);  // remote position applied
  turnAndRender(session, true, true, 61000, 161, 4520);

  EXPECT_EQ(session.readProgressBp(), 40u);
  EXPECT_EQ(session.positionBp(), 4520);
}

TEST(ReaderSession, LookingAtTheEndOfTheBookAndReturningAddsNoReadProgress) {
  ReaderSession session;
  anchor(session, 0, 100, 1300);
  turnAndRender(session, true, true, 30000, 130, 1320);
  jump(session, 40000, 140, 10000);
  jump(session, 50000, 150, 1320);
  turnAndRender(session, true, true, 80000, 180, 1340);

  EXPECT_EQ(session.readProgressBp(), 40u);
  EXPECT_EQ(session.positionBp(), 1340);
}

TEST(ReaderSession, SessionThatEndsInsideAFootnoteKeepsItsReadProgressSmall) {
  ReaderSession session;
  anchor(session, 0, 100, 600);
  turnAndRender(session, true, true, 30000, 130, 620);
  jump(session, 35000, 135, 9900);
  turnAndRender(session, true, true, 45000, 145, 9910);

  EXPECT_EQ(session.readProgressBp(), 30u);
  EXPECT_EQ(session.pagesRead(), 2u);
}

TEST(ReaderSession, PagesFlippedInUnderTwoSecondsAreNotRead) {
  ReaderSession session;
  anchor(session, 0, 100, 1000);
  turnAndRender(session, true, true, 30000, 130, 1020);
  turnAndRender(session, true, true, 31000, 131, 1040);  // flipped past
  turnAndRender(session, true, true, 32000, 132, 1060);  // flipped past
  turnAndRender(session, true, true, 62000, 162, 1080);

  EXPECT_EQ(session.readProgressBp(), 40u);
  EXPECT_EQ(session.pagesRead(), 2u);
  EXPECT_EQ(session.positionBp(), 1080);
}

TEST(ReaderSession, BackwardAndFailedTurnsAddNoPages) {
  ReaderSession session;
  anchor(session, 0, 100, 1000);
  turnAndRender(session, true, true, 30000, 130, 1020);
  turnAndRender(session, false, true, 60000, 160, 1000);
  turnAndRender(session, true, false, 90000, 190, 1000);

  EXPECT_EQ(session.readProgressBp(), 20u);
  EXPECT_EQ(session.pagesRead(), 1u);
  EXPECT_EQ(session.positionBp(), 1000);
}

TEST(ReaderSession, ShrinkingPageEstimateNeverMakesReadProgressNegative) {
  ReaderSession session;
  anchor(session, 0, 100, 1000);
  // The chapter's page count estimate grows while it is laid out, so the same place reads as less progress.
  turnAndRender(session, true, true, 30000, 130, 990);
  EXPECT_EQ(session.readProgressBp(), 0u);
  EXPECT_EQ(session.pagesRead(), 1u);

  turnAndRender(session, true, true, 60000, 160, 1010);
  EXPECT_EQ(session.readProgressBp(), 10u);  // net of both turns
}

TEST(ReaderSession, ReadProgressIsIndependentOfStartAndEndProgress) {
  ReaderSession session;
  anchor(session, 0, 100, 600);
  turnAndRender(session, true, true, 30000, 130, 620);
  jump(session, 35000, 135, 9900);
  turnAndRender(session, true, true, 45000, 145, 9910);

  // from/to keep their meaning for the server: first counted page and furthest page.
  EXPECT_EQ(session.startProgressBp(), 600);
  EXPECT_EQ(session.endProgressBp(), 9910);
  EXPECT_EQ(session.readProgressBp(), 30u);
}

TEST(ReaderSession, ResetClearsReadProgressPagesAndPosition) {
  ReaderSession session;
  anchor(session, 0, 100, 1000);
  turnAndRender(session, true, true, 30000, 130, 1020);
  session.reset();

  EXPECT_EQ(session.readProgressBp(), 0u);
  EXPECT_EQ(session.pagesRead(), 0u);
  EXPECT_EQ(session.positionBp(), 0);
}

TEST(ReaderSession, PlainReadingMatchesTheDistanceBetweenStartAndEnd) {
  ReaderSession session;
  anchor(session, 0, 100, 1000);
  for (int page = 1; page <= 20; ++page) {
    turnAndRender(session, true, true, page * 30000u, 100 + page * 30, 1000 + page * 15);
  }

  EXPECT_EQ(session.readProgressBp(), 300u);
  EXPECT_EQ(session.readProgressBp(), static_cast<uint32_t>(session.endProgressBp() - session.startProgressBp()));
  EXPECT_EQ(session.pagesRead(), 20u);
  EXPECT_EQ(session.positionBp(), 1300);
}

}  // namespace
