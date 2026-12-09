add_executable(CoverLayoutTest CoverLayoutTest.cpp
  ${REPO_ROOT}/src/components/themes/cover/CoverLayout.cpp)
target_include_directories(CoverLayoutTest PRIVATE ${REPO_ROOT}/src)
target_link_libraries(CoverLayoutTest PRIVATE crosspoint_test_common GTest::gtest_main ArduinoJson)
gtest_discover_tests(CoverLayoutTest)
