if(NOT TARGET hgn_launcher) # HGN_BUILD_LAUNCHER=OFF
    return()
endif()
find_package(Qt6 REQUIRED COMPONENTS Test)
add_executable(test_launcher test_ui.cpp test_wizard_look.cpp)
target_include_directories(test_launcher PRIVATE ${CMAKE_SOURCE_DIR}/tests)
target_link_libraries(test_launcher PRIVATE hgn_launcher Qt6::Test GTest::gtest)
# Offscreen, no sound card, no desktop scaling. Every test uses its own temporary XDG directories.
set(launcher_environment "QT_QPA_PLATFORM=offscreen;SDL_AUDIODRIVER=dummy;LC_ALL=C.UTF-8;QT_ACCESSIBILITY=0")
gtest_discover_tests(test_launcher PROPERTIES ENVIRONMENT "${launcher_environment}" TIMEOUT 60 DISCOVERY_MODE PRE_TEST)

# Renders every page and wizard state to PNG files; see the head of the file.
add_executable(launcher_capture capture.cpp)
target_include_directories(launcher_capture PRIVATE ${CMAKE_SOURCE_DIR}/tests)
target_link_libraries(launcher_capture PRIVATE hgn_launcher Qt6::Test)
