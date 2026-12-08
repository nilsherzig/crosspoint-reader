add_executable(ReadingCalendarTest
  ReadingCalendarTest.cpp
  ${REPO_ROOT}/src/sync/ReadingCalendar.cpp
)

target_include_directories(ReadingCalendarTest PRIVATE
  ${REPO_ROOT}/src/sync
)

target_link_libraries(ReadingCalendarTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(ReadingCalendarTest)
