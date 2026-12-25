#include "screens/sounds.h"
#include "base/random.h"
#include "screens/menu.h"
#include "screens/tables.h"
#include "ui/sprite.h"

namespace hgn::screens::sounds {
namespace {
constexpr int32_t kCount = 24, kLoop = 0, kFirstAmbient = 2, kLastAmbient = 11, kEndless = -1;
struct Entry {
    addr sound;
    Ptr<const char> file;
    int32_t volume;
};
Entry* entries() { return guest::ptr<Entry>(kProgram.at(0x52e9a8)); }
bool& ambient_on() { return guest::ref<bool>(kProgram.at(0x52e9a0)); }
addr& ambient_sound() { return guest::ref<addr>(kProgram.at(0x545f70)); } // the last one

XIIICommandNode* construct_ambient(XIIICommandNode* n) {
    construct_command_node(kProgram, n);
    use_table(n, tables::kAmbient);
    return n;
}
template <class F> void add_ambient(F delay) {    // the delay is chosen after the memory was taken
    XIIICommandNode* const command = create<XIIICommandNode, construct_ambient>();
    const uint32_t now = uint32_t(the_menu()->frame_counter);
    XIIICommandList* const commands = the_menu()->cell->commands.get();
    commands->add_user(now + delay(), command);
}
} // namespace

HGMenuSound* construct(HGMenuSound* s) {
    sprite::construct(s);
    use_table(s, tables::kMenuSound);
    for (int32_t i = 0; i < kCount; ++i) {
        Entry& e = entries()[i];
        e.sound = platform::load_sound(e.file.get());
        platform::set_sound_volume(e.sound, e.volume);
    }
    return s;
}
void destruct(HGMenuSound* s) {
    use_table(s, tables::kMenuSound);
    for (int32_t i = 0; i < kCount; ++i) platform::destroy_sound(entries()[i].sound);
    port::Original<void(XIIISprite*)>{"hooligans", 0x461130, port::Convention::Thiscall}(s);
}
void on_populate(HGMenuSound*) {
    call(the_menu()->cell->commands.get(), XIIICommandList::kSetOnce, true);
    add_ambient([] { return Random(kProgram).up_to(72) + 96; });
}
void on_ambient(XIIICommandNode*) {
    if (!ambient_on()) return;
    ambient_sound() = get(Random(kProgram).between(kFirstAmbient, kLastAmbient));
    platform::play_sound(ambient_sound(), 1);
    add_ambient([] { return (Random(kProgram).up_to(4) + 15) * 24; });
}
void on_force(HGMenuSound*) {
    platform::play_sound(entries()[kLoop].sound, kEndless);
    ambient_on() = true;
}
void on_prevent(HGMenuSound*) {
    platform::stop_sound(entries()[kLoop].sound);
    if (ambient_sound()) platform::stop_sound(ambient_sound());
    ambient_sound() = 0;
    ambient_on() = false;
}
addr get(int32_t number) { return number >= 1 && number <= kCount ? entries()[number - 1].sound : 0; }
void set_volume(int32_t index, int32_t volume) { platform::set_sound_volume(entries()[index].sound, volume); }
void stop_ambient() { ambient_on() = false; }
} // namespace hgn::screens::sounds
