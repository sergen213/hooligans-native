if(NOT HGN_COMPARE) # runs beside the original, or tests what does
    return()
endif()
add_executable(hgn_net_tests test_net.cpp test_original.cpp main.cpp)
target_link_libraries(hgn_net_tests PRIVATE hgn_net hgn_compare GTest::gtest)
gtest_discover_tests(hgn_net_tests TEST_PREFIX net. DISCOVERY_MODE PRE_TEST PROPERTIES RUN_SERIAL TRUE)
