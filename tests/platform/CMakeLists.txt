if(NOT HGN_COMPARE) # runs beside the original, or tests what does
    return()
endif()
if(NOT TARGET hgn_platform)
    return()
endif()
add_executable(hgn_platform_tests original.cpp test_cd_audio.cpp test_files.cpp test_graphic.cpp test_program.cpp test_sound.cpp)
target_link_libraries(hgn_platform_tests PRIVATE hgn_platform hgn_compare hgn_audio GTest::gtest_main)
gtest_discover_tests(hgn_platform_tests TEST_PREFIX platform. DISCOVERY_MODE PRE_TEST)
