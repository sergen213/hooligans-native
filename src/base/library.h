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
    addr texts = 0;                               // start of the data with the names of classes and properties
    addr image = 0;                               // tImage
    addr xiii_objects = 0, destroy_object_element = 0, compare_object_elements = 0, compare_key_with_object = 0; // class XIIIObjects and functions for its array

    addr sorted_list = 0, graphic_node = 0, graphic_list = 0, animator = 0, level = 0, engine = 0, media_node = 0, command_node = 0, command_list = 0, cell = 0, complex_control = 0, page = 0, cached_sequence = 0; // XIIISortedList, ...
    addr saved_graphic = 0, saved_graphics = 0;   // tGraphicNode, tGraphicList
    addr at(addr preferred) const { return port::place(module, preferred); }
};
inline constexpr Library kProgram{
    .module = "hooligans", .object = 0x4f2d54, .node = 0x4f2d7c, .list = 0x4f2da4, .data_node = 0x4f2ddc, .data_list = 0x4f2e04,
    .reference_node = 0x4f2f0c, .reference_list = 0x4f2f34, .class_base = 0x4f2ef4, .property_base = 0x4f2efc, .xiii_object = 0x4f2f6c,
    .xiii_node = 0x4f341c, .xiii_list = 0x4f32c4, .first_class = 0x546878, .last_property = 0x54687c, .random_state = 0x546bc8, .texts = 0x528000, .image = 0x4f2e5c,
    .xiii_objects = 0x4f65cc, .destroy_object_element = 0x447e80, .compare_object_elements = 0x447ee0,
    .compare_key_with_object = 0x447f40, .sorted_list = 0x4f8734, .graphic_node = 0x4f2fec, .graphic_list = 0x4f355c, .animator = 0x4f40c4, .level = 0x4f3e34, .engine = 0x4f36b4,
    .media_node = 0x4f45a4, .command_node = 0x4f4304, .command_list = 0x4f445c, .cell = 0x4f477c, .complex_control = 0x4f4f9c, .page = 0x4f497c, .cached_sequence = 0x4f205c,
    .saved_graphic = 0x4f3dd4, .saved_graphics = 0x4f3dfc,
};
inline constexpr Library kLogic{
    .module = "logix", .object = 0x10092334, .node = 0x1009235c, .list = 0x10092384, .data_node = 0x100923bc, .class_base = 0x10092414,
    .property_base = 0x1009241c, .xiii_object = 0x1009242c, .xiii_node = 0x100924ac, .xiii_list = 0x100926dc, .first_class = 0x100c41b8,
    .last_property = 0x100c41bc, .random_state = 0x100c42a0, .texts = 0x100b0000, .xiii_objects = 0x100925ec, .destroy_object_element = 0x1005e8b0,
    .compare_object_elements = 0x1005e910, .compare_key_with_object = 0x1005e970,
};
inline constexpr Library kPlatform{
    .module = "xiiigame", .object = 0x100315bc, .node = 0x100315e4, .list = 0x1003160c, .text_node = 0x10031644,
    .text_list = 0x1003166c, .image = 0x100316b4,
};
} // namespace hgn::base
