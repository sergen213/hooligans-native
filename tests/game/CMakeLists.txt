add_executable(hgn_game_tests test_game.cpp test_zoom.cpp)
target_link_libraries(hgn_game_tests PRIVATE hgn_game GTest::gtest_main)
gtest_discover_tests(hgn_game_tests TEST_PREFIX game.)
