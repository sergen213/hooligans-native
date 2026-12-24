add_executable(test_win32 pixels_test.cpp mixer_test.cpp input_test.cpp pointer_test.cpp)
target_link_libraries(test_win32 PRIVATE hgn_win32 GTest::gtest_main)
gtest_discover_tests(test_win32 TEST_PREFIX win32.)
