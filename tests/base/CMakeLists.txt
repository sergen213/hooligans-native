add_executable(hgn_base_tests test_base.cpp)
target_link_libraries(hgn_base_tests PRIVATE hgn_base hgn_win32 GTest::gtest_main)
gtest_discover_tests(hgn_base_tests TEST_PREFIX base. DISCOVERY_MODE PRE_TEST)
