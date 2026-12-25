#include "game/crash_guards.h"
#include "game/patch_set.h"
#include <cstring>

namespace hgn::game {
namespace {
using namespace guest;
constexpr addr kCopyEnd = 0x480ad9, kPictureMade = 0x441402, kGoalStep = 0x498878, kGoalDone = 0x499410, kNewBackground = 0x423bd0,
    kButtonRemembers = 0x41b946, kButtonKeeps = 0x41b960;
// A plan of the computer opponent owns its list of targets or borrows it (0x52, bit 0). The original copies plans with a borrowed
// list (0x480a20). When the owner is deleted first, the next planning round reads freed memory (0x47b554) and may crash. Here every
// copy gets a list of its own, made by the game's functions in the way 0x47b190 does it, and the game deletes it with the plan.
uint32_t own_targets(uint32_t plan) {
    const addr from = ref<addr>(plan + 0x5e);
    if (!from) return 0;
    const auto game = [](addr a) { return mapped("hooligans", a); };
    const addr list = call(game(0x49d240), {0x24});             // operator new
    if (!list) return 0;
    thiscall(game(0x466c30), list, {0});
    for (int32_t i = 0; i < ref<int32_t>(from + 0x1c); ++i) {
        const uint32_t target = ref<uint32_t>(ref<addr>(from + 0x14) + uint32_t(i) * 4);
        if (thiscall(game(0x448430), list + 8, {list + 0x14, list + 0x18, list + 0x1c, ref<uint32_t>(list + 0x1c) + 1, ref<uint32_t>(list + 0x20), 4}) & 0xff)
            ref<uint32_t>(ref<addr>(list + 0x14) + ref<uint32_t>(list + 0x1c) * 4 - 4) = target;
    }
    ref<addr>(plan + 0x5e) = list;
    ref<uint32_t>(plan + 0x52) |= 1;
    return 0;
}
// Writes a short piece of 32-bit code at `at` in our own page.
struct Writer {
    addr at;
    Writer& bytes(std::initializer_list<uint8_t> b) { std::memcpy(ptr(at), b.begin(), b.size()); at += addr(b.size()); return *this; }
    Writer& word(uint32_t v) { std::memcpy(ptr(at), &v, 4); at += 4; return *this; }
    Writer& to(addr target) { return word(target - (at + 4)); } // operand of a call or jump
};
// The places have been checked. All replace whole instructions, which the code here carries out.
bool install_detours() {
    const auto game = [](addr a) { return mapped("hooligans", a); };
    const addr page = alloc_pages(0x1000, true);
    if (!page) return false;
    // The copy function counts its calls at the end, with the new plan in esi: pushad; push esi; call; popad; mov eax, [counter]; ret
    Writer{page}.bytes({0x60, 0x56, 0xe8}).to(stdcall_thunk<own_targets>("own_targets")).bytes({0x61, 0xa1}).word(game(0x547f34)).bytes({0xc3});
    Writer{game(kCopyEnd)}.bytes({0xe8}).to(page);
    // A see-through copy of a figure is made picture by picture (0x441360). Some pictures are empty, 0 by 0 pixels, and there is no
    // copy of them. The original goes on with nothing and crashes at 0x44140a; a sister function (0x4411d0) skips them, and so does this:
    // test eax, eax; je next; mov ecx, [edi+0x28]; mov esi, eax; mov eax, [edi+0x2c]; jmp back
    const addr skip = page + 0x40;
    Writer{skip}.bytes({0x85, 0xc0, 0x0f, 0x84}).to(game(0x44152c)).bytes({0x8b, 0x4f, 0x28, 0x8b, 0xf0, 0x8b, 0x47, 0x2c, 0xe9}).to(game(kPictureMade + 8));
    Writer{game(kPictureMade)}.bytes({0xe9}).to(skip).bytes({0x90, 0x90, 0x90});
    // A goal of the opponent that hands out vehicles and buildings starts in two parts (0x4981c0). When nothing is free, the second part
    // fails, the first stays, and the next round takes the goal for started and crashes for want of its list (0x49887b). Here the goal
    // is stopped by its own function (vtable, 0x100) and left out for this round, so that it can start again later:
    // mov eax, [esi+0x48]; test eax, eax; je none; mov esi, [eax+0x2c]; jmp back
    // none: mov eax, [esi]; mov ecx, esi; call [eax+0x100]; xor eax, eax; jmp to the function's own "return 0"
    const addr goal = page + 0x80;
    Writer{goal}.bytes({0x8b, 0x46, 0x48, 0x85, 0xc0, 0x74, 0x08, 0x8b, 0x70, 0x2c, 0xe9}).to(game(kGoalStep + 6))
        .bytes({0x8b, 0x06, 0x8b, 0xce, 0xff, 0x90, 0x00, 0x01, 0x00, 0x00, 0x31, 0xc0, 0xe9}).to(game(0x498867));
    Writer{game(kGoalStep)}.bytes({0xe9}).to(goal).bytes({0x90});
    // The same goal is asked whether it is finished (0x499410), also without a list. A sister function (0x4976a0) then answers "no":
    // mov eax, [ecx+0x48]; xor ecx, ecx; test eax, eax; je none; jmp back; none: ret (eax is 0)
    const addr done = page + 0xc0;
    Writer{done}.bytes({0x8b, 0x41, 0x48, 0x33, 0xc9, 0x85, 0xc0, 0x74, 0x05, 0xe9}).to(game(kGoalDone + 5)).bytes({0xc3});
    Writer{game(kGoalDone)}.bytes({0xe9}).to(done);
    // A menu button remembers the address of the background it was painted on (+0x14d) and paints itself again only for another address. The
    // page deletes its background and makes a new one in another colour, which may get the same address; then the button keeps its old
    // colours. Whether that happens depends on the heap. Here the button remembers the number of the background instead.
    const addr number = page + 0x1f0;
    ref<uint32_t>(number) = 1;
    // inc [number]; sub esp, 0x2c; push ebx; push ebp; jmp back
    Writer{page + 0x100}.bytes({0xff, 0x05}).word(number).bytes({0x83, 0xec, 0x2c, 0x53, 0x55, 0xe9}).to(game(kNewBackground + 5));
    Writer{game(kNewBackground)}.bytes({0xe9}).to(page + 0x100);
    // The program compares ecx with the present background next. mov ecx, [esi+0x14d]; cmp ecx, [number]; mov ecx, [edx+0xbc]; je same; not ecx; same: ret
    Writer{page + 0x140}.bytes({0x8b, 0x8e, 0x4d, 0x01, 0x00, 0x00, 0x3b, 0x0d}).word(number).bytes({0x8b, 0x8a, 0xbc, 0x00, 0x00, 0x00, 0x74, 0x02, 0xf7, 0xd1, 0xc3});
    Writer{game(kButtonRemembers)}.bytes({0xe8}).to(page + 0x140).bytes({0x90});
    // push eax; mov eax, [number]; mov [esi+0x14d], eax; pop eax; ret
    Writer{page + 0x180}.bytes({0x50, 0xa1}).word(number).bytes({0x89, 0x86, 0x4d, 0x01, 0x00, 0x00, 0x58, 0xc3});
    Writer{game(kButtonKeeps)}.bytes({0xe8}).to(page + 0x180).bytes({0x90});
    return true;
}
} // namespace

// The arrows in the panel of a shop act a moment after the click and then look for the panel that is open. When the player has
// selected something else meanwhile, there is no shop, and the original reads from address 4 (0x40efbb, 0x40f01b). With the check,
// the late click does nothing.
bool install_crash_guards() {
    const bool known = apply("the crash guards", {
        {"hooligans", kCopyEnd, {0xa1, 0x34, 0x7f, 0x54, 0x00}, {}},
        {"hooligans", kPictureMade, {0x8b, 0x4f, 0x28, 0x8b, 0xf0, 0x8b, 0x47, 0x2c, 0x8b, 0x16}, {}},
        {"hooligans", 0x44152c, {0x8b, 0x43, 0x0c, 0x89, 0x45, 0xe4}, {}},
        {"hooligans", 0x498867, {0x8b, 0x4d, 0xf4, 0x64, 0x89, 0x0d}, {}},
        {"hooligans", kGoalStep, {0x8b, 0x46, 0x48, 0x8b, 0x70, 0x2c, 0x85, 0xf6}, {}},
        {"hooligans", kGoalDone, {0x8b, 0x41, 0x48, 0x33, 0xc9, 0x8b, 0x50, 0x28, 0x85, 0xd2}, {}},
        {"hooligans", kNewBackground, {0x83, 0xec, 0x2c, 0x53, 0x55, 0x56}, {}},
        {"hooligans", kButtonRemembers, {0x8b, 0x8e, 0x4d, 0x01, 0x00, 0x00, 0x8b, 0x9a, 0xbc, 0x00, 0x00, 0x00, 0x3b, 0xcb}, {}},
        {"hooligans", kButtonKeeps, {0x89, 0x9e, 0x4d, 0x01, 0x00, 0x00}, {}},
        {"hooligans", 0x40efac,
            {0x8b, 0xc8, 0x8a, 0x86, 0x40, 0x01, 0x00, 0x00, 0x83, 0xc4, 0x14, 0x84, 0xc0, 0x74, 0x0c, 0x8b, 0x51, 0x04,
             0x42, 0x52, 0xe8, 0x9b, 0x09, 0x00, 0x00, 0x5e, 0xc3, 0x8b, 0x41, 0x04, 0x48, 0x50, 0xe8, 0x8f, 0x09, 0x00,
             0x00},
            {0x83, 0xc4, 0x14, 0x85, 0xc0, 0x74, 0x1e, 0x89, 0xc1, 0x8b, 0x41, 0x04, 0x80, 0xbe, 0x40, 0x01, 0x00, 0x00,
             0x00, 0x74, 0x02, 0x40, 0x40, 0x48, 0x50, 0xe8, 0x96, 0x09, 0x00, 0x00, 0x5e, 0xc3, 0x90, 0x90, 0x90, 0x90,
             0x90}},
        {"hooligans", 0x40f00c,
            {0x8b, 0xc8, 0x8a, 0x86, 0x40, 0x01, 0x00, 0x00, 0x83, 0xc4, 0x14, 0x84, 0xc0, 0x74, 0x13, 0x8b, 0x51, 0x04,
             0x42, 0x52, 0xe8, 0x3b, 0x09, 0x00, 0x00, 0xc6, 0x86, 0x41, 0x01, 0x00, 0x00, 0x01, 0x5e, 0xc3, 0x8b, 0x41,
             0x04, 0x48, 0x50, 0xe8, 0x28, 0x09, 0x00, 0x00, 0xc6, 0x86, 0x41, 0x01, 0x00, 0x00, 0x01, 0x5e, 0xc3},
            {0x83, 0xc4, 0x14, 0x85, 0xc0, 0x74, 0x2e, 0x89, 0xc1, 0x8b, 0x41, 0x04, 0x80, 0xbe, 0x40, 0x01, 0x00, 0x00,
             0x00, 0x74, 0x02, 0x40, 0x40, 0x48, 0x50, 0xe8, 0x36, 0x09, 0x00, 0x00, 0xc6, 0x86, 0x41, 0x01, 0x00, 0x00,
             0x01, 0x5e, 0xc3, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90}}});
    return known && install_detours();
}
} // namespace hgn::game
