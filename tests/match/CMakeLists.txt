add_executable(hgn_match_tests test_checks.cpp test_messages.cpp ../net/main.cpp)
target_include_directories(hgn_match_tests PRIVATE ../net)
target_link_libraries(hgn_match_tests PRIVATE hgn_match GTest::gtest)
gtest_discover_tests(hgn_match_tests TEST_PREFIX match. DISCOVERY_MODE PRE_TEST)
