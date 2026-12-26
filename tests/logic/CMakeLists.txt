if(NOT HGN_COMPARE) # runs beside the original, or tests what does
    return()
endif()
add_executable(hgn_logic_tests world.cpp test_parts.cpp test_level.cpp test_creation.cpp test_people.cpp test_matches.cpp)
target_link_libraries(hgn_logic_tests PRIVATE hgn_triggers hgn_logic hgn_compare GTest::gtest_main)
gtest_discover_tests(hgn_logic_tests TEST_PREFIX logic. DISCOVERY_MODE PRE_TEST)
