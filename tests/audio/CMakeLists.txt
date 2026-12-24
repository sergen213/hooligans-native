add_executable(test_audio mixer_test.cpp)
target_link_libraries(test_audio PRIVATE hgn_audio GTest::gtest_main)
gtest_discover_tests(test_audio TEST_PREFIX audio.)
