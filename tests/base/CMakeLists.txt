add_executable(hgn_text_tests test_text.cpp)
target_link_libraries(hgn_text_tests PRIVATE hgn_base GTest::gtest_main)
gtest_discover_tests(hgn_text_tests TEST_PREFIX base.)

if(NOT HGN_COMPARE) # runs beside the original, or tests what does
    return()
endif()
add_executable(hgn_base_tests test_base.cpp)
target_link_libraries(hgn_base_tests PRIVATE hgn_base hgn_compare GTest::gtest_main)
gtest_discover_tests(hgn_base_tests TEST_PREFIX base. DISCOVERY_MODE PRE_TEST)
