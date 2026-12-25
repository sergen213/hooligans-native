add_library(hgn_match STATIC exchange.cpp session.cpp checks.cpp incoming.cpp lobby.cpp bindings.cpp)
target_link_libraries(hgn_match PUBLIC hgn_net hgn_logic hgn_base hgn_port)
