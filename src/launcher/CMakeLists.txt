find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets Svg Concurrent LinguistTools)
set(CMAKE_AUTOMOC ON)

add_library(hgn_launcher STATIC
    startup.cpp settings_store.cpp context.cpp diagnostics.cpp game_runner.cpp
    theme.cpp widgets.cpp texts.cpp media_picker.cpp import_wizard.cpp main_window.cpp
    play_page.cpp installation_page.cpp settings_pages.cpp saves_page.cpp multiplayer_page.cpp diagnostics_page.cpp
    # listed for moc
    context.h settings_store.h game_runner.h import_wizard.h main_window.h)
target_link_libraries(hgn_launcher PUBLIC hgn_core hgn_saves Qt6::Widgets Qt6::Svg Qt6::Concurrent SDL3::SDL3)

file(GLOB launcher_art CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/art/*.svg)
qt_add_resources(hgn_launcher launcher_art PREFIX /art BASE ${CMAKE_CURRENT_SOURCE_DIR}/art FILES ${launcher_art})
qt_add_resources(hgn_launcher launcher_icon PREFIX /icon BASE ${CMAKE_CURRENT_SOURCE_DIR}/../../packaging/icon FILES ${CMAKE_CURRENT_SOURCE_DIR}/../../packaging/icon/hooligans-native.svg)
# After changing visible text: cmake --build <dir> --target update_translations
qt_add_translations(hgn_launcher
    TS_FILES i18n/hooligans-launcher_de.ts i18n/hooligans-launcher_tr.ts
    PLURALS_TS_FILE i18n/hooligans-launcher_en.ts
    RESOURCE_PREFIX /i18n
    LUPDATE_OPTIONS -locations none -no-obsolete)

add_executable(hooligans-launcher main.cpp)
target_link_libraries(hooligans-launcher PRIVATE hgn_launcher hgn_installer)
install(TARGETS hooligans-launcher RUNTIME DESTINATION bin)
