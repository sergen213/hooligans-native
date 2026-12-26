if(NOT HGN_COMPARE) # runs beside the original, or tests what does
    return()
endif()
add_executable(hgn_ui_tests test_ui.cpp)
target_link_libraries(hgn_ui_tests PRIVATE hgn_ui hgn_compare GTest::gtest_main)
gtest_discover_tests(hgn_ui_tests TEST_PREFIX ui. DISCOVERY_MODE PRE_TEST)
