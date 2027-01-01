add_executable(hgn_app_tests test_layout.cpp test_city_view.cpp test_signs.cpp ${CMAKE_SOURCE_DIR}/src/app/city_view.cpp)
target_include_directories(hgn_app_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(hgn_app_tests PRIVATE SDL3::SDL3 GTest::gtest_main)
gtest_discover_tests(hgn_app_tests TEST_PREFIX app.)

add_executable(hgn_app_input_tests test_input.cpp)
target_link_libraries(hgn_app_input_tests PRIVATE hgn_app GTest::gtest_main)
gtest_discover_tests(hgn_app_input_tests TEST_PREFIX app.)
