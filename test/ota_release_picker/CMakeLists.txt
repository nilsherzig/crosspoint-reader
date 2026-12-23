add_executable(OtaReleasePickerTest
  OtaReleasePickerTest.cpp
  ${REPO_ROOT}/src/network/OtaReleasePicker.cpp
  ${REPO_ROOT}/lib/JsonParser/ReleaseJsonParser.cpp
  ${REPO_ROOT}/freeink-sdk/libs/network/JsonSax/src/StreamingJsonParser.cpp
)

target_include_directories(OtaReleasePickerTest PRIVATE
  ${REPO_ROOT}/src/network
  ${REPO_ROOT}/lib/JsonParser
  ${REPO_ROOT}/freeink-sdk/libs/network/JsonSax/include
)

target_link_libraries(OtaReleasePickerTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(OtaReleasePickerTest)
