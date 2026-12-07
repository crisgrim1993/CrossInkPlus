add_executable(PassageExtractorTest PassageExtractorTest.cpp
  ${REPO_ROOT}/src/util/PassageExtractor.cpp)
target_include_directories(PassageExtractorTest PRIVATE ${REPO_ROOT}/src)
target_link_libraries(PassageExtractorTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(PassageExtractorTest)
