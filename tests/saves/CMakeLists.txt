add_executable(hgn_saves_tests test_saves.cpp)
target_link_libraries(hgn_saves_tests PRIVATE hgn_saves GTest::gtest_main)
target_include_directories(hgn_saves_tests PRIVATE ${CMAKE_SOURCE_DIR}/tests)
gtest_discover_tests(hgn_saves_tests TEST_PREFIX saves.)
