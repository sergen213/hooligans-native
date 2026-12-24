#pragma once
// The compiler put a copy of the class library into each module. Constructors and the class registry depend on the copy.
#include "port/port.h"

namespace hgn::base {
using port::addr;

struct Library {
    const char* module;
    addr object = 0, node = 0, list = 0, data_node = 0, data_list = 0, text_node = 0, text_list = 0; // virtual tables: tObject, tNode = 0, tList = 0, ...
    addr reference_node = 0, reference_list = 0;
    addr class_base = 0, property_base = 0;                                      // XIIIClass, XIIIProperty
    addr xiii_object = 0, xiii_node = 0, xiii_list = 0;
    addr first_class = 0, last_property = 0;                                     // variables of the class registry
    addr random_state = 0;
    addr xiii_objects = 0, destroy_object_element = 0, compare_object_elements = 0, compare_key_with_object = 0; // class XIIIObjects and functions for its array

    addr at(addr preferred) const { return port::place(module, preferred); }
};
inline constexpr Library kProgram{
    .module = "hooligans", .object = 0x4f2d54, .node = 0x4f2d7c, .list = 0x4f2da4, .data_node = 0x4f2ddc, .data_list = 0x4f2e04,
    .reference_node = 0x4f2f0c, .reference_list = 0x4f2f34, .class_base = 0x4f2ef4, .property_base = 0x4f2efc, .xiii_object = 0x4f2f6c,
    .xiii_node = 0x4f341c, .xiii_list = 0x4f32c4, .first_class = 0x546878, .last_property = 0x54687c, .random_state = 0x546bc8,
    .xiii_objects = 0x4f65cc, .destroy_object_element = 0x447e80, .compare_object_elements = 0x447ee0,
    .compare_key_with_object = 0x447f40,
};
inline constexpr Library kLogic{
    .module = "logix", .object = 0x10092334, .node = 0x1009235c, .list = 0x10092384, .data_node = 0x100923bc, .class_base = 0x10092414,
    .property_base = 0x1009241c, .xiii_object = 0x1009242c, .xiii_node = 0x100924ac, .xiii_list = 0x100926dc, .first_class = 0x100c41b8,
    .last_property = 0x100c41bc, .random_state = 0x100c42a0, .xiii_objects = 0x100925ec, .destroy_object_element = 0x1005e8b0,
    .compare_object_elements = 0x1005e910, .compare_key_with_object = 0x1005e970,
};
inline constexpr Library kPlatform{
    .module = "xiiigame", .object = 0x100315bc, .node = 0x100315e4, .list = 0x1003160c, .text_node = 0x10031644,
    .text_list = 0x1003166c,
};
} // namespace hgn::base
