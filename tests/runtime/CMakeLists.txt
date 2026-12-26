add_executable(hgn_runtime_tests test_native.cpp)
target_link_libraries(hgn_runtime_tests PRIVATE hgn_port GTest::gtest_main)
gtest_discover_tests(hgn_runtime_tests TEST_PREFIX runtime.)

if(NOT HGN_COMPARE) # the 32-bit side of src/compare
    return()
endif()
add_executable(test_runtime test_runtime.cpp seh_test.cpp seh_guest.S)
target_link_libraries(test_runtime PRIVATE hgn_compare GTest::gtest_main)
gtest_discover_tests(test_runtime)
