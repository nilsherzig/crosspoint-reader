add_executable(ReadingChartLayoutTest
  ReadingChartLayoutTest.cpp
)

target_include_directories(ReadingChartLayoutTest PRIVATE
  ${REPO_ROOT}/src/activities/home
)

target_link_libraries(ReadingChartLayoutTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(ReadingChartLayoutTest)
