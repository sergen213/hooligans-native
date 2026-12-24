find_package(GTest REQUIRED)
include(GoogleTest)
# Every tests/<name>/CMakeLists.txt is picked up. Tests needing the user's game data must GTEST_SKIP() when HGN_GAME_DIR is
# unset, so the public suite runs without proprietary files.
file(GLOB test_folders CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*/CMakeLists.txt)
foreach(file IN LISTS test_folders)
    get_filename_component(folder ${file} DIRECTORY)
    add_subdirectory(${folder})
endforeach()
