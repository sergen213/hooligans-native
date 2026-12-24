add_executable(hgn_core_tests core_test.cpp)
target_link_libraries(hgn_core_tests PRIVATE hgn_core GTest::gtest_main)
gtest_discover_tests(hgn_core_tests TEST_PREFIX core.)
