add_library(hgn_base STATIC array.cpp bindings.cpp debug.cpp list.cpp memory.cpp node.cpp object.cpp objects.cpp random.cpp registry.cpp rtti.cpp schema.cpp stream.cpp text.cpp)
target_link_libraries(hgn_base PUBLIC hgn_port)
