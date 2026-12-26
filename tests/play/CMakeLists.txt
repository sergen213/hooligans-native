add_executable(hgn_shade_tests test_shade.cpp)
target_link_libraries(hgn_shade_tests PRIVATE hgn_play GTest::gtest_main)
gtest_discover_tests(hgn_shade_tests TEST_PREFIX shade.)
if(NOT HGN_COMPARE) # runs beside the original, or tests what does
    return()
endif()
add_executable(hgn_play_tests test_play.cpp)
target_link_libraries(hgn_play_tests PRIVATE hgn_play hgn_logic hgn_match hgn_net hgn_platform hgn_compare GTest::gtest_main)
gtest_discover_tests(hgn_play_tests TEST_PREFIX play. DISCOVERY_MODE PRE_TEST)
