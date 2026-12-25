add_library(hgn_net STATIC loop.cpp socket.cpp protocol.cpp connection.cpp server.cpp search.cpp program.cpp bindings.cpp)
target_link_libraries(hgn_net PUBLIC hgn_port hgn_core)
