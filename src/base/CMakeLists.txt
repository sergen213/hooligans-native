add_library(hgn_base STATIC animator.cpp array.cpp bindings.cpp cell.cpp debug.cpp engine.cpp graphic.cpp image.cpp level.cpp list.cpp media.cpp memory.cpp node.cpp object.cpp objects.cpp page.cpp random.cpp registry.cpp resources.cpp rtti.cpp schema.cpp sorted_list.cpp stream.cpp text.cpp)
target_link_libraries(hgn_base PUBLIC hgn_port)
# offsetof on classes with bases: the compiler of the original laid them out the same way, and static_assert checks the sizes.
target_compile_options(hgn_base PUBLIC -Wno-invalid-offsetof)
