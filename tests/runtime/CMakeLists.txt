add_executable(test_runtime test_runtime.cpp seh_test.cpp seh_guest.S)
target_link_libraries(test_runtime PRIVATE hgn_runtime GTest::gtest_main)
gtest_discover_tests(test_runtime)
