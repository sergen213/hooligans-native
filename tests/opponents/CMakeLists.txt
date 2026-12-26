if(NOT HGN_COMPARE) # runs beside the original, or tests what does
    return()
endif()
add_executable(hgn_opponents_tests test_opponents.cpp)
target_link_libraries(hgn_opponents_tests PRIVATE hgn_opponents hgn_net hgn_platform hgn_compare GTest::gtest_main)
gtest_discover_tests(hgn_opponents_tests TEST_PREFIX opponents. DISCOVERY_MODE PRE_TEST)
