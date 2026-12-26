# Runs the original program beside our functions. Not part of the game: see HGN_COMPARE in the root file.
add_library(hgn_compare STATIC machine.cpp switch.S seh.cpp seh32.S loader.cpp hook.cpp journal.cpp leftover.cpp check.cpp patches.cpp crash_guards.cpp
    win32/kernel32.cpp win32/files.cpp win32/locale.cpp win32/user32.cpp win32/gdi32.cpp win32/pixels.cpp win32/misc.cpp win32/ddraw.cpp win32/dsound.cpp win32/winmm.cpp win32/mixer.cpp
    win32/winsock.cpp win32/amstream.cpp)
target_link_libraries(hgn_compare PUBLIC hgn_game hgn_platform hgn_port hgn_runtime hgn_audio hgn_core PRIVATE hgn_video)
# Guest transitions switch stacks, which a CET shadow stack would reject.
target_compile_options(hgn_compare PRIVATE -fcf-protection=none)
