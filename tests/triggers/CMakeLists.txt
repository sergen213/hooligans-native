if(NOT HGN_COMPARE) # runs beside the original, or tests what does
    return()
endif()
add_executable(hgn_triggers_tests test_triggers.cpp)
target_link_libraries(hgn_triggers_tests PRIVATE hgn_triggers hgn_compare GTest::gtest_main)
gtest_discover_tests(hgn_triggers_tests TEST_PREFIX triggers. DISCOVERY_MODE PRE_TEST)
