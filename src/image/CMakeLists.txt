find_package(OpenSSL REQUIRED COMPONENTS Crypto)
add_library(hgn_image STATIC bindings.cpp hooligans.cpp image.cpp logix.cpp player_texts.cpp)
target_link_libraries(hgn_image PUBLIC hgn_runtime hgn_core PRIVATE OpenSSL::Crypto)
