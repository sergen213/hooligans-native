if(NOT HGN_COMPARE) # runs beside the original, or tests what does
    return()
endif()
add_executable(hgn_screens_tests test_screens.cpp)
target_link_libraries(hgn_screens_tests PRIVATE hgn_screens hgn_logic hgn_compare GTest::gtest_main)
gtest_discover_tests(hgn_screens_tests TEST_PREFIX screens. DISCOVERY_MODE PRE_TEST)
