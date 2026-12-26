#pragma once
// The settings of ours for the original program: changes of its machine code after its files are mapped and before they start. With them a
// picture of the original can be compared with one of ours at every size. Each function checks the code first and returns false when it is
// not that of the verified files.
#include "core/config.h"

namespace hgn::game {
bool patch_viewport(const Settings&);             // any size of the picture; menus in its middle
bool patch_camera(const Settings&);
bool patch_cursor(const Settings&);               // the pointer is not drawn into the picture
bool patch_scenery(const Settings&);
bool patch_all(const Settings&);                  // and the crash guards
uint32_t pace_original(uint32_t now);             // for win32::set_time_hook
} // namespace hgn::game
