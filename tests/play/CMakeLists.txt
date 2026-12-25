add_executable(hgn_play_tests test_play.cpp)
target_link_libraries(hgn_play_tests PRIVATE hgn_play hgn_logic hgn_match hgn_net hgn_platform hgn_win32 GTest::gtest_main)
gtest_discover_tests(hgn_play_tests TEST_PREFIX play. DISCOVERY_MODE PRE_TEST)
