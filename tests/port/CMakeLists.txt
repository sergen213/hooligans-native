if(NOT HGN_COMPARE) # runs beside the original, or tests what does
    return()
endif()
add_executable(hgn_port_tests test_port.cpp)
target_link_libraries(hgn_port_tests PRIVATE hgn_base hgn_port hgn_compare GTest::gtest_main)
gtest_discover_tests(hgn_port_tests TEST_PREFIX port. DISCOVERY_MODE PRE_TEST)
