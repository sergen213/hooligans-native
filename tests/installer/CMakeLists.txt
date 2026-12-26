find_package(LibArchive REQUIRED)
find_package(ZLIB REQUIRED)
add_executable(hgn_installer_tests installer_test.cpp formats_test.cpp texts_test.cpp)
target_link_libraries(hgn_installer_tests PRIVATE hgn_installer hgn_image LibArchive::LibArchive ZLIB::ZLIB GTest::gtest_main)

gtest_discover_tests(hgn_installer_tests TEST_PREFIX installer. PROPERTIES TIMEOUT 120)
