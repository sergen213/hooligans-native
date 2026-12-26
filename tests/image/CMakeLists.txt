if(NOT HGN_COMPARE) # runs beside the original, or tests what does
    return()
endif()
add_executable(hgn_image_tests test_image.cpp)
target_link_libraries(hgn_image_tests PRIVATE hgn_play hgn_screens hgn_opponents hgn_match hgn_logic hgn_triggers hgn_ui hgn_base hgn_image hgn_platform hgn_net hgn_compare GTest::gtest_main)
gtest_discover_tests(hgn_image_tests TEST_PREFIX image. DISCOVERY_MODE PRE_TEST)
