add_executable(hgn_app_tests test_layout.cpp)
target_include_directories(hgn_app_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(hgn_app_tests PRIVATE GTest::gtest_main)
gtest_discover_tests(hgn_app_tests TEST_PREFIX app.)
