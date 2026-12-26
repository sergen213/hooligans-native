// The window for the texts of the tutorial and the missions, and what a mission does when it stops for a menu and goes on.
#include "base/rtti.h"
#include "play/bindings.h"
#include "play/panels.h"
#include "play/parts.h"
#include "play/running.h"
#include "play/sounds.h"
#include "platform/cd_audio.h"

namespace hgn::play {
using namespace parts;
namespace {
// ---- messages -------------------------------------------------------------------------------------------
Ptr<XIIIFontNode>& font_of(MessageWindow* w) { return reinterpret_cast<Ptr<XIIIFontNode>&>(w->unused); }
void set_bounds(XIIICell* c, int32_t x, int32_t y, int32_t width, int32_t height) { call(c, XIIICell::kSetBounds, x, y, width, height); }
void on_populate_messages(MessageWindow* w) {
    set_bounds(w, 0, 0, the_engine()->screen_width, 1);
    XIIIFontNode* const font = font::add(the_engine()->fonts.get(), program_text(0x52ce08), 10, 3, 1, -1);
    font::load_plain(font, '!', '`');
    font_of(w).value = guest::to_guest(font);
    for (int32_t letter = 'a'; letter <= 'z'; ++letter) call(font, font::kSetLetter, letter, font->letters[letter - 0x20].get()); // small letters look like capital ones
}
struct Text { char text[4096]; };                 // as large as that of the original
// Puts a new line in the place of the last space that leaves the line short enough. Returns the number of lines.
int32_t wrap(char* line, XIIIFontNode* font, int32_t width) {
    int32_t lines = 1;
    while (line) {
        char* space = nullptr;
        while (font::text_width(font, line, true) > width) {
            char* const before = space;
            space = std::strrchr(line, ' ');
            if (!space) break;
            *space = 0;
            if (before) *before = ' ';
        }
        if (!space) return lines;                 // fault of the original: a word that is too long hides what follows
        *space = '\n';
        ++lines;
        line = space + 1;
    }
    return lines;
}
// pulses: how long the message is there, -1 for always.
XIIIPage* show_message(MessageWindow* w, const char* message, int32_t pulses) {
    constexpr int32_t kLineHeight = 10;
    XIIIPage* const page = make_page();
    w->append(page);
    const auto* const before = static_cast<XIIIPage*>(page->previous.get());
    const int32_t top = before ? before->text_height + before->top : 1;
    const port::Temporary<Text> text;
    std::strcpy(text->text, message);
    const int32_t lines = wrap(text->text, font_of(w).get(), w->width);
    const port::Temporary<Color> purple;
    *purple = kPurple;
    page->create(0, top, w->width, lines * kLineHeight, &*purple, font_of(w).get(), true);
    set_bounds(w, w->left, w->top - page->text_height, w->width, w->height + page->text_height);
    set_key(page->paper.get());
    page->print(text->text);
    if (pulses == -1) {
        call(page->sequence.get(), Sequence::kSetRepeats, -1);
        page->start_animation();
        return page;
    }
    call(page->sequence.get(), Sequence::kSetRepeats, 1);
    call(page->sequence.get(), Sequence::kSetFramesPerPulse, kStepsPerPulse);
    page->start_animation();
    call(page->frame.get(), Frame::kSetDuration, pulses);
    call(page, XIIISprite::kSetCounters, 1, pulses);
    return page;
}

// ---- the mission ----------------------------------------------------------------------------------------
void on_resume(RunningMission* l) {
    mission::on_resume(l);
    call(the_engine(), XIIIEngine::kSetFramesPerPulse, 0u);
    call(the_engine(), XIIIEngine::kSetFramesPerPulse, uint32_t(kStepsPerPulse));
    MediaList::unfreeze(files()->sounds.get());
    l->music_begins = false;
    platform::resume_cd_audio();
    l->panels_hovered = 0;
    const bool shadows = port::virtual_call<bool>(l, MissionLevel::kShowsShadows);
    for (XIIINode* n = thing_layer()->first.get(); n; n = n->next.get())
        if (const addr a = base::part_of_class(n, ".?AVHGAppearance@@")) appearance::show_shadow(guest::ptr<Appearance>(a), shadows);
    const float volume = port::virtual_call<float>(l, MissionLevel::kVolume);
    for (XIIINode* n = files()->sounds->first.get(); n; n = n->next.get())
        if (Sound2D* const s = base::object_cast<Sound2D>(n)) sounds::update_volume(s, volume);
}
bool on_pause(RunningMission* l) {
    l->music_begins = true;
    return platform::stop_cd_audio();
}

// ---- small ones -----------------------------------------------------------------------------------------
void debug_color(SpaceObject*, Color* c) { *c = {0x20, 0xf0, 0xf0}; }
// Deletes an object that is known by its second part.
template <class T, uint32_t kPart, addr kDelete> T* delete_by_part(uint8_t* part, uint32_t give_back) {
    return port::Original<T*(T*, uint32_t)>{"hooligans", kDelete}(reinterpret_cast<T*>(part - kPart), give_back);
}
template <auto Function> constexpr port::Binding at(addr place, const char* name) { return port::bind<Function>("hooligans", place, name); }
constexpr port::Binding kTable[] = {
    at<&on_populate_messages>(0x41a6b0, "HGMessageWindow::on_populate"), at<&show_message>(0x41a730, "HGMessageWindow::show_message"),
    at<&on_resume>(0x407c30, "HGGameLevel::on_resume"), at<&on_pause>(0x407d40, "HGGameLevel::on_pause"), at<&debug_color>(0x407980, "XIIIBSPObject::debug_color"),
    at<&delete_by_part<ViewPort, 0x24, 0x407a30>>(0x409930, "HGViewPort::list.delete"), at<&delete_by_part<Thing, 0x24, 0x4395c0>>(0x43acb0, "HGThing::node.delete"),
};
} // namespace
std::span<const port::Binding> message_bindings() { return kTable; }
} // namespace hgn::play
