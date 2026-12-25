// The player of the menu: his names, colours and pictures, and his options.
#include "screens/level.h"
#include <algorithm>
#include <cstdio>
#include <format>

namespace hgn::screens::level {
namespace {
constexpr int32_t kColors = 9, kLastShirt = 23, kIconSize = 98;
const Color& line_color(int32_t number) { return guest::ptr<const Color>(kProgram.at(0x545fc8))[number]; }
const Color& paper_color(int32_t number) { return guest::ptr<const Color>(kProgram.at(0x545f98))[number]; }
ProfileData* current(HGMenuLevel* m) { return profile_list::current(m->profiles.get()); }
const char* save_file(int32_t player, int32_t number, files::Path& path) { // as the menu once named saved games
    char name[16];
    std::snprintf(name, sizeof name, "Save%02d%02d", player, number);
    const GuestText save("save"), file(name);
    files::get_folder_name(files::kGame, path.data());
    files::append_to_path(path.data(), save, path.data());
    files::append_to_path(path.data(), file, path.data());
    std::strcat(path.data(), ".x13");
    return path.data();
}
void make_icon(HGMenuLevel* m, Ptr<XIIIPage>& member, int32_t x, const char* file) {
    the_engine()->retire(member.get());
    XIIIPage* const p = create<XIIIPage, construct_icon_page>();
    member.value = guest::to_guest(p);
    m->cell->append(p);
    p->create_from_picture(menu_place().x + x, menu_place().y + 232, file, nullptr, true);
    leave_out_transparent(p);
}
} // namespace

void show_names(HGMenuLevel* m, const ProfileData* profile) {
    call(m->name_edit.get(), EditBox::kSetText, profile ? profile->player.get() : empty_text());
    call(m->team_edit.get(), EditBox::kSetText, profile ? profile->team.get() : empty_text());
}
void take_player_names(HGMenuLevel* m) {
    char* const team = copy_text(m->team_edit->text);
    char* const player = copy_text(m->name_edit->text);
    profile_list::rename(m->profiles.get(), player, team);
}
void remove_player(HGMenuLevel* m) {
    plate_button::choose(m->remove_player.get());
    int32_t index = profile_list::index(m->profiles.get());
    const int32_t count = m->profiles->profiles->count;
    profile_list::remove(m->profiles.get(), index);
    port::Temporary<files::Path> path;
    for (int32_t i = 0; i < 100; ++i) files::remove_file(save_file(index, i, *path));
    renumber_saves(m, ++index);
    plate_button::release(m->remove_player.get());
    call(m->profiles.get(), ScrollCell::kScrollLines, -1);
    m->profiles->prevent_animation();
    m->profiles->force_animation();
    if (count == 1) control::focus(m->name_edit.get());
}
// The files of all later players get the number of the player before.
void renumber_saves(HGMenuLevel*, int32_t player) {
    port::Temporary<std::array<files::Path, 2>> paths;
    for (; player < 100; ++player)
        for (int32_t i = 0; i < 100; ++i) {
            const char* const from = save_file(player, i, (*paths)[0]);
            files::rename_file(from, save_file(player - 1, i, (*paths)[1]));
        }
}
void use_player(HGMenuLevel* m) {
    m->level_number = m->last_level = current(m)->last_level;
    choose_level(m, m->level_number);
}

void next_icon(HGMenuLevel* m, int32_t what, int32_t by) {
    (what < 2 ? m->shirt : m->team_icon) += by;
    set_icons(m, m->shirt, m->team_icon);
    profile_list::set_icons(m->profiles.get(), m->shirt, m->team_icon);
}
void set_icons(HGMenuLevel* m, int32_t shirt, int32_t team) {
    int32_t& last_team = guest::ref<int32_t>(kProgram.at(0x52f158));
    struct Buffers { files::Path folder, found, name; };
    port::Temporary<Buffers> b;
    if (last_team == -1) {                        // looks for the highest one once
        files::get_folder_name(files::kArt, b->folder.data());
        files::set_folder_name(files::kArt, m->logo_folder);
        for (int32_t i = 99; i >= 0; --i) {
            if (std::snprintf(b->name.data(), b->name.size(), "%s\\Team%02d.bmp", m->logo_folder, i) >= int(b->name.size())) continue;
            if (!files::validate_file_name(-1, true, b->name.data(), b->found.data())) continue;
            last_team = i;
            break;
        }
        files::set_folder_name(files::kArt, b->folder.data());
    }
    m->shirt = std::clamp(shirt, 0, kLastShirt);
    m->team_icon = std::min(std::max(team, 0), last_team);
    make_icon(m, m->shirt_picture, 330, GuestText(std::format("mnshirt{:02}", int32_t(m->shirt))));
    files::get_folder_name(files::kArt, b->folder.data());
    files::set_folder_name(files::kArt, m->logo_folder);
    if (m->team_icon != -1) {
        make_icon(m, m->team_picture, 432, GuestText(std::format("team{:02}", int32_t(m->team_icon))));
        if (m->team_picture->text_width != kIconSize || m->team_picture->text_height != kIconSize) m->team_icon = -1;
    }
    files::set_folder_name(files::kArt, b->folder.data());
    if (m->team_icon == -1) make_icon(m, m->team_picture, 432, GuestText("dteam"));
    force(m->shirt_picture.get(), m->team_picture.get());

    if (m->team_edit && m->team_icon < 22 && m->team_icon != m->named_team) { // the team gets the name that belongs to its picture
        m->named_team = m->team_icon;
        call(m->team_edit.get(), XIIIPage::kClearPaper);
        if (m->team_icon < 0) current(m)->team.value = kProgram.at(0x53022c); // "HOOLIGANS INC."
        else {
            call(m->team_edit.get(), XIIIPage::kClearPaper);
            char* const name = copy_text(guest::ptr<const Ptr<const char>>(kProgram.at(0x52f100))[m->team_icon].get());
            current(m)->team.value = guest::to_guest(name);
            show_names(m, current(m));
        }
    }
    const auto& buttons = m->icon_buttons;
    if (!buttons[0] || !buttons[1] || !buttons[2] || !buttons[3]) return;
    m->shirt = shirt;                             // the number from before the check
    set_enabled(buttons[0].get(), shirt >= 1);
    set_enabled(buttons[1].get(), m->shirt < kLastShirt);
    set_enabled(buttons[2].get(), m->team_icon >= 1);
    set_enabled(buttons[3].get(), m->team_icon < last_team);
}

void set_colors(HGMenuLevel* m, int32_t color1, int32_t color2) {
    m->color2_number = color2;
    m->color1_number = color1;
    paint_colors(m, line_color(color1), paper_color(color2));
}
void next_color(HGMenuLevel* m, int32_t what, int32_t by) { // never the same number for both
    const bool first = what < 2;
    auto& number = first ? m->color1_number : m->color2_number;
    const int32_t other = first ? m->color2_number : m->color1_number;
    do {
        number += by;
        if (number < 0) number += kColors;
        if (number >= kColors) number -= kColors;
    } while (number == other);
    profile_list::set_colors(m->profiles.get(), m->color1_number, m->color2_number);
    paint_colors(m, line_color(m->color1_number), paper_color(m->color2_number));
}
void paint_colors(HGMenuLevel* m, Color color1, Color color2) {
    port::Temporary<std::array<Color, 4>> c;
    *c = {color1, color2, kBlack, kBlack};
    if (XIIIGraphicNode* const tint = m->tint.get()) tint->replace_ink_and_paper(0, 0, tint->width, tint->height, &m->color2, &(*c)[1], &m->color1, &(*c)[0]);
    if (XIIIPage* const cursor = m->level_cursor.get())
        cursor->paper->replace_ink_and_paper(0, 0, cursor->text_width, cursor->text_height, &m->color1, &(*c)[0], &(*c)[2], &(*c)[3]);
    m->color1 = color1;
    m->color2 = color2;
    if (m->wall_graphic) set_background(m, m->wall_graphic, false);
}

// The clothes of the hooligans: of the player and of the mission, or eight different ones in a match.
void choose_crowd_colors(HGMenuLevel* m) {
    struct Rgb { int32_t red, green, blue; };
    const auto pixel = [](int32_t number) {
        const Rgb& c = guest::ptr<const Rgb>(kProgram.at(0x52ef58))[number];
        return platform::get_color(uint32_t(c.red), uint32_t(c.green), uint32_t(c.blue));
    };
    if (!session::game()->alone) {
        for (int32_t i = 0; i < 8; ++i) m->crowd_colors[i] = pixel(i);
        return;
    }
    const int32_t kind = m->shirt / 4;
    m->crowd_colors[1] = pixel(guest::ptr<const int32_t>(kProgram.at(0x52f0c0))[kind]);
    const int32_t level = std::max(level_info(m->level_number).number - 1, 0);
    m->crowd_colors[2] = pixel(guest::ptr<const int32_t>(kProgram.at(0x52efb8))[level + kind * HGMenuLevel::kLevels]);
}

void set_slider(HGMenuLevel* m, int32_t slider, int32_t percent) {
    switch (slider) {
    case 0:
        files::get_master_volume();
        files::set_master_volume(percent - 100);
        current(m)->master_volume = percent;
        break;
    case 1:
        files::set_music_volume(percent - 100);
        current(m)->music_volume = percent;
        break;
    case 2: current(m)->effects_volume = percent; break;
    case 3: current(m)->game_speed = percent; break;
    case 4: current(m)->scroll_speed = percent; break;
    }
}
void set_option(HGMenuLevel* m, int32_t option, bool on) {
    constexpr int32_t kFirstConnection = 6;
    const auto put = [&](int32_t box, bool value) { option_box::set(m->option_boxes[box].get(), value); };
    switch (option) {
    case 0: current(m)->shadows = on; break;
    case 1: put(1, false); break;                 // these four cannot be changed
    case 2: current(m)->gore = on; break;
    case 3: put(3, true); break;
    case 4: put(4, false); break;
    case 5: put(5, true); break;
    case 6: case 7: case 8:                       // one of the three is always on
        if (!on) {
            put(option, true);
            break;
        }
        current(m)->connection = option - kFirstConnection;
        for (int32_t i = kFirstConnection; i < HGMenuLevel::kBoxes; ++i) if (i != option) put(i, false);
        break;
    }
}
bool shadows(HGMenuLevel* m) { return current(m)->shadows; }
bool gore(HGMenuLevel* m) { return current(m)->gore; }
double effects_volume(HGMenuLevel* m) { return double(0.8f) - current(m)->effects_volume * double(-0.002f); }
int32_t scroll_speed(HGMenuLevel* m) { return current(m)->scroll_speed; }
int32_t game_speed(HGMenuLevel* m) { return session::game()->alone ? int32_t(current(m)->game_speed) : 52; }
int32_t frames_between_orders(HGMenuLevel* m) {
    const int32_t connection = current(m)->connection;
    return connection == 0 ? 12 : connection == 1 ? 6 : 2;
}
} // namespace hgn::screens::level
