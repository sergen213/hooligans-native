#include "screens/lists.h"
#include "base/stream.h"
#include "base/text.h"
#include "platform/files.h"
#include "screens/pages.h"
#include "screens/tables.h"
#include "ui/control.h"
#include "ui/sprite.h"
#include <algorithm>
#include <cstdio>
#include <string>

namespace hgn::screens {
namespace {
void set_member(Ptr<char>& member, const char* text) { member.value = guest::to_guest(copy_text(text)); }
XIIIPage* add_text_page(XIIIList* to, int32_t left, int32_t top, int32_t width, int32_t height, XIIIFontNode* font) {
    XIIIPage* const p = add_page(to);
    port::Temporary<Color> color;
    *color = kTransparent;
    p->create(left, top, width, height, &*color, font, true);
    leave_out_transparent(p);
    return p;
}
XIIIPage* add_picture(XIIIList* to, int32_t left, int32_t top, const char* picture) {
    XIIIPage* const p = add_page(to);
    p->create_from_picture(left, top, picture, nullptr, true);
    leave_out_transparent(p);
    return p;
}
} // namespace

void construct_line(XIIIPage* line, addr table) {
    construct_page(kProgram, line);
    use_table(line, table);
    sprite::set_uses_input(line, true);
    // The temporary page's body keeps its owner's stack address after destruction.
    struct Locals { uint8_t padding[8]; XIIIPage page; };
    port::Temporary<Locals> locals;
    construct_page(kProgram, &locals->page);
    destruct_object(kProgram, &locals->page);
}

int32_t read_line(XIIIStream* stream, files::Path& to) { // a file from somebody else can hold any length
    port::Temporary<char> c;
    size_t n = 0;
    while (stream->read(&*c, 1) && *c && *c != '\n') if (*c != '\r' && n + 1 < to.size()) to[n++] = *c;
    to[n] = 0;
    return int32_t(n);
}

// ---- players --------------------------------------------------------------------------------------------
bool on_load_profile(ProfileData* p, XIIIStream* stream) {
    stream->read_integer(&p->address_count);
    if (p->address_count == 0) {
        p->addresses.value = 0;
        return true;
    }
    p->addresses.value = allocate(uint32_t(p->address_count) * sizeof(Address));
    for (int32_t i = 0; i < p->address_count; ++i) for (uint8_t& part : p->addresses.get()[i]) stream->read(&part, 1);
    return true;
}
bool on_save_profile(ProfileData* p, XIIIStream* stream) {
    stream->write_integer(uint32_t(p->address_count));
    for (int32_t i = 0; i < p->address_count; ++i) for (const uint8_t part : p->addresses.get()[i]) stream->write_byte(part);
    return true;
}

namespace profile_list {
namespace {
constexpr int32_t kLineHeight = 11;
int32_t& showing() { return guest::ref<int32_t>(kProgram.at(0x545f48)); } // the page changes meanwhile and asks for the player again
ProfileData* construct_profile(ProfileData* p) {
    construct_xiii_node(kProgram, p);
    use_table(p, tables::kProfileData);
    p->master_volume = p->music_volume = p->effects_volume = 100;
    p->player.value = p->team.value = 0;
    p->player_icon = p->team_icon = 0;
    p->level_name.value = 0;
    p->last_level = 0;
    p->game_speed = 50;
    p->scroll_speed = 31;
    p->shadows = false;
    p->gore = true;
    p->connection = 0;
    return p;
}
ProfilePage* construct_page_of_list(ProfilePage* p) {
    construct_line(p, tables::kProfilePage);
    p->chosen = p->hovered = false;
    p->press_sound.value = 0;
    return p;
}
constexpr char kProfiles[] = "Profiles";
XIIIList* construct_nodes(XIIIList* l) { return construct_xiii_list(kProgram, l); }
} // namespace
ProfileData* create_profile(void*) { return create<ProfileData, construct_profile>(); }
ProfileList* construct(ProfileList* l) {
    construct_cell(kProgram, l);
    use_table(l, tables::kProfileList);
    l->current.value = l->confirmed.value = 0;
    l->unknown_80 = false;
    return l;
}
void on_populate(ProfileList* l) {
    load(l);
    if (!l->profiles) {
        l->profiles.value = guest::to_guest(create<XIIIList, construct_nodes>());
        return;
    }
    for (XIIINode* n = l->profiles->first.get(); n; n = n->next.get()) {
        auto* const profile = static_cast<ProfileData*>(n);
        if (!profile->player) set_member(profile->player, "ERROR");
        if (!profile->team) set_member(profile->team, "ERROR");
    }
}
void on_free(ProfileList* l) {
    save(l);
    destroy_object(l->profiles.get());
}
void on_prevent(ProfileList* l) {
    for (XIIINode *n = l->first.get(), *next; n; n = next) {
        next = n->next.get();
        the_engine()->retire(n);
    }
}
void on_force(ProfileList* l) {
    plate_button::choose(the_menu()->menu_bar[0].get());
    if (!l->profiles->count) add_new(l);
    l->lines = 0;
    for (XIIINode* n = l->profiles->first.get(); n; n = n->next.get()) add_line(l, static_cast<ProfileData*>(n));
    menu::show_names(nullptr);
    if (l->profiles->count == 1 && l->first) show(l, static_cast<ProfilePage*>(l->first.get())->profile.get());
    for (XIIINode* n = l->first.get(); n; n = n->next.get())
        if (auto* const page = object_cast<ProfilePage>(n); page && page->profile.value == l->current.value) {
            profile_page::choose(page, 1);
            return;
        }
}
void load(ProfileList* l) {
    XIIIFileStream* const stream = create<XIIIFileStream, construct_file_stream>();
    port::Temporary<int32_t> number;
    if (stream->open_for_reading(GuestText(kProfiles), 1, 0)) {
        l->profiles.value = guest::to_guest(load_object(kProgram, stream, nullptr));
        if (!stream->read_integer(&*number)) *number = 0;
        stream->close();
    }
    destroy_object(stream);
    HGMenuLevel* const menu = the_menu();
    if (!l->profiles) {
        menu->player_name.assign(GuestText("BULCH"));
        return;
    }
    auto* const profile = static_cast<ProfileData*>(l->profiles->at(*number));
    l->current.value = guest::to_guest(profile);
    if (!profile) return;
    menu::set_colors(profile->color1, profile->color2);
    menu->player_name.assign(profile->player.get());
    menu::set_icons(profile->player_icon, profile->team_icon);
    menu::set_addresses(profile->address_count, profile->addresses.get());
}
void save(ProfileList* l) {
    l->current->address_count = menu::copy_addresses(reinterpret_cast<Ptr<Address>*>(&l->current->addresses));
    XIIIFileStream* const stream = create<XIIIFileStream, construct_file_stream>();
    // The index ends the file. Start with an empty staging file even when the previous list was longer.
    if (stream->open(GuestText(kProfiles), hgn::platform::kWrite, hgn::platform::kCreate, 0, 1, 0)) {
        if (save_object(kProgram, l->profiles.get(), stream, 0)) stream->write_integer(uint32_t(index(l)));
        stream->close();
    }
    destroy_object(stream);
}
void add_new(ProfileList* l) {
    ProfileData* const profile = create_profile(nullptr);
    set_member(profile->player, "BULCH");
    set_member(profile->team, "FC HOOLIGANS");
    profile->player_icon = profile->team_icon = 0;
    profile->color1 = 0;
    profile->color2 = 8;
    profile->last_level = 0;
    profile->address_count = 0;
    profile->addresses.value = 0;
    profile->master_volume = files::get_master_volume();
    profile->music_volume = files::get_music_volume();
    scroll_cell::set_size(l, l->width, l->profiles->count + 1, kLineHeight, 5);
    l->profiles->append(profile);
    profile_page::choose(add_line(l, profile), 1);
    control::focus(the_menu()->name_edit.get());
}
ProfilePage* add_line(ProfileList* l, ProfileData* profile) {
    ProfilePage* const p = create<ProfilePage, construct_page_of_list>();
    p->profile.value = guest::to_guest(profile);
    l->append(p);
    port::Temporary<Color> color;
    *color = kTransparent;
    p->create(2, l->lines * kLineHeight + 2, 0x125, kLineHeight, &*color, nullptr, true);
    p->press_sound.value = guest::to_guest(static_cast<const char*>(kClickSound));
    p->force_animation();
    ++l->lines;
    return p;
}
int32_t index(ProfileList* l) {
    int32_t i = 0;
    for (XIIINode* n = l->profiles->first.get(); n; n = n->next.get(), ++i) if (auto* const p = object_cast<ProfileData>(n); p && p == l->current.get()) return i;
    return -1;
}
void show(ProfileList* l, ProfileData* profile) {
    if (showing()) return;
    if (l->current) {
        if (l->current->addresses) guest::free(l->current->addresses.value);
        l->current->address_count = menu::copy_addresses(reinterpret_cast<Ptr<Address>*>(&l->current->addresses));
    }
    l->current.value = guest::to_guest(profile);
    menu::set_addresses(profile->address_count, profile->addresses.get());
    menu::set_colors(l->current->color1, l->current->color2);
    the_menu()->player_name.assign(l->current->player.get());
    the_menu()->last_level = l->current->last_level;
    showing() = 1;
    menu::go_to_page(HGMenuLevel::kPlayers);
    showing() = 0;
    menu::set_icons(l->current->player_icon, l->current->team_icon);
    menu::show_names(l->current.get());
    PlateButton* const confirm = the_menu()->confirm_player.get();
    l->current.value != l->confirmed.value ? control::enable(confirm) : control::disable(confirm);
    confirm->force_animation();
}
ProfileData* current(ProfileList* l) { return l->current.get(); }
void rename(ProfileList* l, char* player, char* team) {
    ProfileData* const old = l->current.get();
    const bool same_player = !std::strcmp(player, old->player.get());
    if (same_player && !std::strcmp(team, old->team.get())) return; // both texts are lost, as in the original
    bool ask_team = !same_player;
    if (l->current->player) guest::free(l->current->player.value);
    if (l->current->team) guest::free(l->current->team.value);
    if (*player) {
        l->current->player.value = guest::to_guest(player);
        if (std::ranges::count_if(std::string_view(player), [](char c) { return c != ' '; }) < 3 || *player == ' ') {
            set_member(l->current->player, "LAMER");
            guest::free(guest::to_guest(player));
        }
    } else {
        set_member(l->current->player, "BULCH");
        ask_team = true;
    }
    if (*team) l->current->team.value = guest::to_guest(team);
    else set_member(l->current->team, "FC HOOLIGANS");
    l->prevent_animation();
    l->force_animation();
    if (ask_team) control::focus(the_menu()->team_edit.get());
}
void remove(ProfileList* l, int32_t number) {
    the_engine()->retire(l->profiles->remove_at(number));
    if (l->first) show(l, static_cast<ProfilePage*>(l->first.get())->profile.get());
}
void set_colors(ProfileList* l, int32_t color1, int32_t color2) {
    l->current->color1 = color1;
    l->current->color2 = color2;
}
void set_icons(ProfileList* l, int32_t player, int32_t team) {
    l->current->player_icon = player;
    l->current->team_icon = team;
}
} // namespace profile_list

namespace profile_page {
namespace {
void highlight_all(ProfilePage* p, bool on) { for (XIIIPage* const part : {p->name.get(), p->level.get()}) highlight(part, p->paper.get(), on); }
} // namespace
void on_populate(ProfilePage* p) {
    leave_out_transparent(p);
    call(p, XIIISprite::kSetTransparencyCheck, false);
    XIIIPage* const name = add_page(p->list.get());
    p->name.value = guest::to_guest(name);
    port::Temporary<Color> color;
    *color = kTransparent;
    name->create(p->left, p->top + 2, 150, 11, &*color, the_menu()->font.get(), true);
    leave_out_transparent(name);
    print(name, p->profile->player.get());
    const auto picture = guest::ptr<char>(kProgram.at(0x545e10));
    std::sprintf(picture, "MNMIDLVL%d", p->profile->last_level + 1);
    XIIIPage* const level = add_page(p->list.get());
    p->level.value = guest::to_guest(level);
    level->create_from_picture(p->left + 140, p->top, picture, nullptr, true);
    leave_out_transparent(level);
}
void on_prevent(ProfilePage* p) {
    p->name->prevent_animation();
    p->level->prevent_animation();
}
void on_force(ProfilePage* p) {
    p->name->force_animation();
    p->level->force_animation();
}
bool on_mouse_enter(ProfilePage* p, Input*) {
    if (!p->chosen && !p->hovered) {
        p->hovered = true;
        highlight_all(p, true);
    }
    return true;
}
bool on_mouse_leave(ProfilePage* p, Input*) {
    if (!p->chosen && p->hovered) {
        p->hovered = false;
        highlight_all(p, false);
    }
    return true;
}
bool on_mouse_click(ProfilePage* p, Input*) {
    if (p->mouse_inside && !p->chosen) choose(p, 1);
    return false;
}
bool on_mouse_double_click(ProfilePage* p, Input*) {
    if (p->mouse_inside) control::focus(the_menu()->name_edit.get());
    return false;
}
bool do_mouse_down(ProfilePage* p, Input* input) {
    if (!p->chosen) {
        if (p->press_sound) platform::play_sound(platform::load_sound(p->press_sound.get()), 1);
        the_engine()->timer();
    }
    return control::do_mouse_down(p, input);
}
void choose(ProfilePage* p, uint32_t) {
    for_each_line<ProfilePage>(p->list.get(), release);
    highlight_all(p, true);
    p->chosen = true;
    profile_list::show(static_cast<ProfileList*>(static_cast<XIIIList*>(p->list.get())), p->profile.get());
}
void release(ProfilePage* p) {
    p->chosen = false;
    highlight_all(p, false);
}
} // namespace profile_page

// ---- saved games ------------------------------------------------------------------------------------------
namespace save_list {
namespace {
SaveNode* construct_save(SaveNode* n) {
    construct_node(kProgram, n);
    use_table(n, tables::kSaveNode);
    n->file.value = n->path.value = n->name.value = 0;
    return n;
}
SavePage* construct_save_page(SavePage* p) {
    construct_line(p, tables::kSavePage);
    p->chosen = p->hovered = false;
    return p;
}
char* copy_in_capitals(const char* text) { return make_upper(copy_text(text)); }
struct Buffers {
    files::Path name, path, folder, level, title, unused;
    int32_t number, at;
    uint32_t bytes, done;
    files::Clock clock;
};
void read_file(SaveList* l, Buffers& b) {
    files::get_folder_name(files::kGame, b.folder.data());
    files::append_to_path(b.folder.data(), GuestText("save"), b.path.data());
    files::append_to_path(b.path.data(), b.name.data(), b.path.data());
    const addr archive = files::open_compound(b.path.data(), false);
    if (!archive) return;
    if (XIIIFileStream* const stream = create<XIIIFileStream, construct_file_stream>()) {
        if (files::lookup_compound(archive, GuestText("save"), &b.at, &b.bytes)) {
            stream->open_compound(archive);
            read_line(stream, b.level);
            stream->read_integer(&b.number);
            read_line(stream, b.title);
            read_line(stream, b.unused);
            stream->read_some(&b.clock, sizeof b.clock, &b.done);
            if (b.done != sizeof b.clock) files::get_local_clock(&b.clock); // files of older versions
            SaveNode* const save = create<SaveNode, construct_save>();
            save->file.value = guest::to_guest(copy_in_capitals(b.name.data()));
            save->path.value = guest::to_guest(copy_in_capitals(b.path.data()));
            save->name.value = guest::to_guest(copy_in_capitals(b.title.data()));
            save->level.value = guest::to_guest(copy_in_capitals(b.level.data()));
            save->clock = b.clock;
            save->number = b.number;
            l->saves.append(save);
        }
        destroy_object(stream);
    }
    files::close_compound(archive);
}
void scroll(SaveList* l, int32_t lines) {
    l->first_shown = std::max(std::min(l->first_shown + lines, l->saves.count - SaveList::kShown), 0);
    call(l, XIIICell::kScrollTo, int32_t(l->offset_x), l->offset_y + lines * SaveList::kLineHeight);
    menu_scroll_bar::show_location(l->bar.get(), float(double(l->offset_y) / (l->virtual_height - l->height)));
    l->prevent_animation();
    l->force_animation();
}
} // namespace
SaveList* construct(SaveList* l) {
    construct_cell(kProgram, l);
    use_table(l, tables::kScrollCell);
    construct_list(kProgram, &l->saves);
    l->unknown_90 = l->unknown_94 = l->first_shown = 0;
    use_table(l, tables::kSaveList);
    return l;
}
void destruct(SaveList* l) {
    destruct_object(kProgram, &l->saves);
    port::Original<void(XIIICell*)>{"hooligans", 0x45b350, port::Convention::Thiscall}(l);
}
void on_populate(SaveList*) {}
void on_prevent(SaveList* l) {                    // the lines are not destroyed, as in the original
    for (XIIINode *n = l->first.get(), *next; n; n = next) {
        next = n->next.get();
        l->remove(n);
    }
}
void on_force(SaveList* l) {
    read_files(l);
    sort(l);
    scroll_cell::set_size(l, l->width, l->saves.count, SaveList::kLineHeight, 4);
    auto* save = static_cast<SaveNode*>(l->saves.at(l->first_shown));
    for (int32_t i = 0; i < SaveList::kShown && save; ++i, save = static_cast<SaveNode*>(save->next.get())) add_line(l, l->first_shown + i, save);
}
void scroll_lines(SaveList* l, int32_t lines) { scroll(l, lines); }
void scroll_pages(SaveList* l, int32_t pages) { scroll(l, pages * SaveList::kShown); }
void read_files(SaveList* l) {
    l->saves.clear();
    port::Temporary<Buffers> b;
    const addr folder = files::open_folder(files::kGame, GuestText("Save"), b->name.data());
    if (!folder) return;
    do {
        const char* const digits = b->name.data() + 4; // "SAVE", number of the player, number of the file, three digits each
        const int32_t player = (digits[0] * 10 + digits[1]) * 10 + digits[2] - '0' * 111;
        if (player == profile_list::index(the_menu()->profiles.get())) read_file(l, *b);
    } while (files::read_folder(folder, b->name.data()));
}
void sort(SaveList* l) {
    struct Stamp { int32_t date, milliseconds; auto operator<=>(const Stamp&) const = default; };
    port::Temporary<Stamp> raw;
    const auto stamp = [&](Node* n) {
        files::clock_to_stamp(&static_cast<SaveNode*>(n)->clock, &raw->milliseconds, &raw->date);
        return *raw;
    };
    for (int32_t count = l->saves.count; count >= 0; --count)
        for (int32_t i = 1; i < count; ++i) {
            Node* const before = l->saves.at(i - 1);
            Node* const after = l->saves.at(i);
            const Stamp first = stamp(before), second = stamp(after);
            if (first < second) l->saves.move_after(after, before);
        }
}
SavePage* add_line(SaveList* l, int32_t index, SaveNode* save) {
    SavePage* const p = create<SavePage, construct_save_page>();
    p->save.value = guest::to_guest(save);
    l->append(p);
    port::Temporary<Color> color;
    *color = kTransparent;
    p->create(1, index * SaveList::kLineHeight + 2, 210, 13, &*color, the_menu()->font.get(), true);
    p->force_animation();
    print_centered(p, save->name.get());
    return p;
}
SavePage* chosen_page(SaveList* l) { return chosen_line<SavePage>(l); }
SaveNode* chosen_save(SaveList* l) { SavePage* const p = chosen_page(l); return p ? p->save.get() : nullptr; }
int32_t chosen_index(SaveList* l) {
    int32_t i = 0;
    for (XIIINode* n = l->first.get(); n; n = n->next.get())
        if (auto* const p = object_cast<SavePage>(n)) {
            if (p->chosen) return i;
            ++i;
        }
    return -1;
}
char* chosen_file(SaveList* l) { SaveNode* const s = chosen_save(l); return s ? s->file.get() : nullptr; }
char* chosen_path(SaveList* l) { SaveNode* const s = chosen_save(l); return s ? s->path.get() : nullptr; }
void rename_chosen(SaveList* l, const char* name) {
    SavePage* const p = chosen_page(l);
    if (!p) return;
    SaveNode* const save = chosen_save(l);
    if (name) base::set_text(&save->name, name);  // the original copies it into the block of the old name, which may be too small
    print_centered(p, name ? name : save->name.get());
}
namespace {
void release(SavePage* p) {
    p->chosen = false;
    call(p, XIIIPage::kClearPaper);
    print_centered(p, p->save->name.get());
    highlight(p, p->paper.get(), false);
}
} // namespace
void release_all(SaveList* l) { for_each_line<SavePage>(l, release); }
} // namespace save_list

namespace save_page {
void on_populate(SavePage* p) {
    leave_out_transparent(p);
    call(p, XIIISprite::kSetTransparencyCheck, false);
}
bool on_mouse_enter(SavePage* p, Input*) {
    if (!p->chosen && !p->hovered) {
        p->hovered = true;
        highlight(p, p->paper.get(), true);
    }
    return true;
}
bool on_mouse_click(SavePage* p, Input*) {
    if (!p->mouse_inside) return false;
    choose(p, 0);
    return true;
}
void choose(SavePage* p, uint32_t) {
    highlight(p, p->paper.get(), true);
    if (p->chosen) return;
    for_each_line<SavePage>(p->list.get(), save_list::release);
    p->chosen = true;
    if (chosen_line<SavePage>(p->list.get())) menu::show_chosen_save(true);
}
} // namespace save_page

// ---- matches in the network -------------------------------------------------------------------------------
namespace server_list {
namespace {
constexpr int32_t kLineHeight = 11;
ServerPage* construct_server_page(ServerPage* p) {
    construct_line(p, tables::kServerPage);
    p->chosen = p->hovered = false;
    return p;
}
} // namespace
void show(ServerList* l, List* hosts) {
    scroll_cell::set_size(l, l->width, hosts->count, kLineHeight, -2);
    l->lines = 0;
    for (Node* n = hosts->first.get(); n; n = n->next.get()) if (const addr host = static_cast<DataNode*>(n)->data) add_line(l, guest::ptr<match::FoundHost>(host));
    call(l, XIIICell::kScrollTo, int32_t(l->offset_x), 0);
    call(l, ScrollCell::kScrollLines, -1);
}
void add_line(ServerList* l, match::FoundHost* host) {
    if (!host || !*host->game || *host->game == '0' || *host->game == ' ') return;
    ServerPage* const p = create<ServerPage, construct_server_page>();
    p->host.value = guest::to_guest(host);
    l->append(p);
    port::Temporary<Color> color;
    *color = kTransparent;
    p->create(11, l->lines * kLineHeight + 5, 284, kLineHeight, &*color, the_menu()->small_font.get(), true);
    ++l->lines;
}
match::FoundHost* chosen(ServerList* l) { ServerPage* const p = chosen_line<ServerPage>(l); return p ? p->host.get() : nullptr; }
} // namespace server_list

namespace server_page {
namespace {
bool silent(const ServerPage* p) { return p->host->typed && !p->host->answered; } // only the address is known
void highlight_all(ServerPage* p, bool on) {
    for (XIIIPage* const part : {p->name.get(), p->level.get(), p->kind.get(), p->ping.get(), p->players.get()}) highlight(part, p->paper.get(), on);
}
std::array<XIIIPage*, 4> details(const ServerPage* p) { return {p->level.get(), p->kind.get(), p->ping.get(), p->players.get()}; }
char* next_part(char* text = nullptr) { return base::next_part(text, "~"); }
} // namespace
void on_populate(ServerPage* p) {
    leave_out_transparent(p);
    call(p, XIIISprite::kSetTransparencyCheck, false);
    char *number = nullptr, *level = nullptr, *players = nullptr;
    int32_t kind = 0;
    if (!silent(p)) {
        char* const line = copy_text(p->host->game);
        number = copy_text(next_part(line));
        level = copy_text(next_part());
        if (const char* const part = next_part()) std::sscanf(part, "%d", &kind);
        players = copy_text(next_part());
        guest::free(guest::to_guest(line));
    }
    XIIIFontNode* const font = the_menu()->small_font.get();
    XIIIList* const cell = p->list.get();
    const int32_t x = p->left, y = p->top;
    p->name.value = guest::to_guest(add_text_page(cell, x, y, 99, 11, font));
    p->state.value = guest::to_guest(add_picture(cell, x - 11, y - 2, GuestText(!p->host->typed ? "mnmbtLAN" : p->host->answered ? "mnmbtavail" : "mnmbtnotavial")));
    p->level.value = guest::to_guest(add_text_page(cell, x + 101, y, 100, 11, font));
    p->kind.value = guest::to_guest(add_picture(cell, x + 217 + (kind == 1) - (kind == 2), y - 2, guest::ptr<const char>(match::kinds_of_game()[size_t(kind)].texts[2])));
    p->ping.value = guest::to_guest(add_text_page(cell, x + 229, y - 2, 27, 11, font));
    p->players.value = guest::to_guest(add_text_page(cell, x + 260, y, 25, 11, font));
    if (silent(p)) {
        print(p->name.get(), p->host->address);
        for (XIIIPage* const part : details(p)) part->prevent_animation();
    } else {
        print(p->name.get(), p->host->player);
        print(p->level.get(), level ? level : static_cast<const char*>(GuestText("(null)")));
        const auto ping = guest::ptr<char>(kProgram.at(0x52e968));
        std::snprintf(ping, 8, "%3d", p->host->ping);
        print_centered(p->ping.get(), ping);
        print(p->players.get(), GuestText(std::string(players ? players : "(null)") + "/4"));
    }
    for (char* const text : {number, level, players}) if (text) guest::free(guest::to_guest(text));
}
void on_prevent(ServerPage* p) { for (XIIIPage* const part : {p->name.get(), p->state.get(), p->level.get(), p->kind.get(), p->ping.get(), p->players.get()}) part->prevent_animation(); }
void on_force(ServerPage* p) {
    for (XIIIPage* const part : details(p)) silent(p) ? part->prevent_animation() : part->force_animation();
    p->name->force_animation();
    p->state->force_animation();
}
bool on_mouse_enter(ServerPage* p, Input*) {
    if (!p->chosen && !p->hovered) {
        p->hovered = true;
        highlight_all(p, true);
    }
    return true;
}
bool on_mouse_leave(ServerPage* p, Input*) {
    if (!p->chosen && p->hovered) {
        p->hovered = false;
        highlight_all(p, false);
    }
    return true;
}
bool on_mouse_click(ServerPage* p, Input*) {
    if (!p->mouse_inside) return false;
    if (!p->chosen) {
        for_each_line<ServerPage>(p->list.get(), release);
        highlight_all(p, true);
        p->chosen = true;
        menu::go_to_page(HGMenuLevel::kBrowseReady);
    }
    return true;
}
void release(ServerPage* p) {
    p->chosen = false;
    highlight_all(p, false);
}
} // namespace server_page
} // namespace hgn::screens
