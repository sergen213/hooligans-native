// Matches in the network: their kind and settings, the players, and the list of games that were found.
#include "base/array.h"
#include "screens/level.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <format>
#include <string_view>

namespace hgn::screens::level {
namespace {
constexpr int32_t kLastKind = HGMenuLevel::kKinds - 1, kMission = 1; // GameKind::number of a match against the police
constexpr uint32_t kSetData = 8; // of a DataNode
constexpr addr kCompareNumbers = 0x42a720;

int32_t place_of(int32_t number) { return number == 1 || number == 2 ? number - 1 : number == 4 || number == 5 ? number - 2 : 0; }
GameSetting& setting_of(HGMenuLevel* m, int32_t i) { return game_kind(m->kind_of_game).settings[i]; }
void hide(XIIIControl* c) {
    control::disable(c);
    c->prevent_animation();
}
void hide_change(HGMenuLevel* m, int32_t i) { hide(m->setting_edits[i].get()), hide(m->setting_ups[i].get()), hide(m->setting_downs[i].get()); }
void show_value(HGMenuLevel* m, int32_t i) { call(m->setting_edits[i].get(), EditBox::kAssignInteger, int32_t(setting_of(m, i).value)); }
void set_value(GameSetting& s, int32_t value) {
    if (value < s.smallest) value = s.smallest;
    if (s.largest && value > s.largest) value = s.largest;
    s.value = value;
}
void destroy_kind_name(HGMenuLevel* m) {
    if (!m->kind_name) return;
    m->kind_name->prevent_animation();
    destroy(m->kind_name);
}
void start_search(HGMenuLevel* m, bool typed) {
    m->typed_search = typed;
    m->searching = true;
    plate_button::choose(m->scan_button.get());
    m->scan_button->force_animation();
}
void end_search(HGMenuLevel* m) {
    m->servers->force_animation();
    for (int32_t i = 0; i < 4; ++i) m->server_titles[i]->force_animation();
}
void list_hosts(HGMenuLevel* m) {
    server_list::show(m->servers.get(), m->hosts.get());
    m->servers->force_animation();
    plate_button::release(m->scan_button.get());
    m->scan_button->force_animation();
    m->searching = false;
}
match::FoundHost* host_of(const Node* n) { return guest::ptr<match::FoundHost>(static_cast<const DataNode*>(n)->data); }
DataNode* new_host_node() {
    const addr block = allocate(sizeof(DataNode));
    return block ? construct_data_node(kProgram, guest::ptr<DataNode>(block)) : nullptr;
}
void put_host(DataNode* n, match::FoundHost* host) { port::virtual_call<void>(n, kSetData, host); }
match::FoundHost* new_host() { return guest::ptr<match::FoundHost>(allocate(sizeof(match::FoundHost))); }
void remove_lines(HGMenuLevel* m) {
    for (XIIINode *n = m->servers->first.get(), *next; n; n = next) {
        next = n->next.get();
        if (object_cast<XIIISprite>(n)) the_engine()->retire(n);
    }
}
void remove_host(HGMenuLevel* m, Node* n) {       // the node itself stays on the heap, as in the original
    addr host = static_cast<DataNode*>(n)->data;
    base::release(&host);
    m->hosts->remove(n);
}
void append_number(Array* a, int32_t value) {
    if (a->resize(a->count + 1, 4)) reinterpret_cast<int32_t*>(a->data.get())[a->count - 1] = value;
}
Array make_numbers() {
    Array a{};
    a.compare = kProgram.at(kCompareNumbers);
    a.step = 16;
    a.reserve(0, 4);
    return a;
}
} // namespace

void show_kind(HGMenuLevel* m, bool can_change) {
    const int32_t kind = m->kind_of_game;
    if (can_change) {
        prevent(m->previous_kind.get(), m->next_kind.get());
        destroy_kind_name(m);
        prevent_all(m->kind_icons);
    }
    kind != 0 && can_change ? m->previous_kind->force_animation() : m->previous_kind->prevent_animation();
    kind != kLastKind && can_change ? m->next_kind->force_animation() : m->next_kind->prevent_animation();
    control::enable(m->kind_icons[kind].get());
    m->kind_icons[kind]->force_animation();
    destroy_kind_name(m);
    XIIIGraphicNode* const panel = picture_of(m->riot_panel.get());
    PanelPage* const name = create<PanelPage, construct_panel_page>();
    m->kind_name.value = guest::to_guest(name);
    m->cell->append(name);
    panel_page::set_panel(name, panel, game_kind(kind).title.get());
    name->create_black(menu_place().x + 362, menu_place().y + 107, 96, 13);
    name->force_animation();
}
void next_kind(HGMenuLevel* m, int32_t by) {
    m->kind_of_game = std::clamp(m->kind_of_game + by, 0, kLastKind);
    show_kind(m, true);
    show_settings(m, true);
}
void show_settings(HGMenuLevel* m, bool can_change) {
    for (int32_t i = 0; i < HGMenuLevel::kSettings; ++i) {
        GameSetting& s = setting_of(m, i);
        SettingPage* const name = m->setting_names[i].get();
        SettingBox* const box = m->setting_boxes[i].get();
        if (!s.label) {
            hide(name);
            hide(box);
            hide_change(m, i);
            continue;
        }
        panel_page::set_panel(name, picture_of(m->riot_panel.get()), s.label.get());
        name->force_animation();
        set_enabled(name, can_change);
        bool has_value = true;
        if (s.has_box) {
            box->force_animation();
            box->on = s.chosen;
            box->on ? plate_button::choose(box) : plate_button::release(box);
            if (m->kind_of_game == 0) {
                game_kind(0).settings[i].chosen = false;
                box->on = false;
                plate_button::release(box);
            }
            box->force_animation();
            has_value = s.chosen;
            set_enabled(box, can_change);
        } else box->prevent_animation();
        if (!has_value) {
            hide_change(m, i);
            continue;
        }
        m->setting_edits[i]->force_animation();
        show_value(m, i);
        force(m->setting_ups[i].get(), m->setting_downs[i].get());
        set_enabled(m->setting_edits[i].get(), can_change);
        set_enabled(m->setting_ups[i].get(), can_change);
        set_enabled(m->setting_downs[i].get(), can_change);
    }
}
void hide_settings(HGMenuLevel* m) {
    for (int32_t i = 0; i < HGMenuLevel::kSettings; ++i) {
        hide(m->setting_names[i].get());
        hide(m->setting_boxes[i].get());
        hide_change(m, i);
    }
}
void change_setting(HGMenuLevel* m, int32_t i, int32_t by) {
    GameSetting& s = setting_of(m, i);
    if (by != 0) {
        set_value(s, call<int32_t>(m->setting_edits[i].get(), EditBox::kGetInteger) + by);
        show_value(m, i);
    } else if (s.has_box) {
        SettingBox* const box = m->setting_boxes[i].get();
        box->on = !box->on;
        box->on ? plate_button::choose(box) : plate_button::release(box);
        s.chosen = m->setting_boxes[i]->on;
        show_settings(m, true);
    }
}
void enter_setting(HGMenuLevel* m, int32_t i, int32_t value) {
    if (value >= 0) set_value(setting_of(m, i), value);
    show_value(m, i);
    m->setting_edits[i]->force_animation();
}
GameSetting* settings(HGMenuLevel* m) { return game_kind(m->kind_of_game).settings; }
int32_t settings_size(HGMenuLevel*) { return sizeof(GameKind::settings); }
void take_settings(HGMenuLevel* m, const GameSetting* from) {
    std::memmove(settings(m), from, sizeof(GameKind::settings));
    show_settings(m, false);
}

// Tells the simulation the kind of the match, its settings, and the sizes of the fields where the players begin.
void set_up_match(HGMenuLevel* m) {
    constexpr int32_t kPolice = 3, kWidthUnit = 20, kHeightUnit = 10;
    if (session::game()->alone) return;
    int32_t players = 0;
    for (int32_t i = 0; i < HGMenuLevel::kNames; ++i) {
        const char* const name = m->names[i]->name.get();
        if (name && *name) ++players;
        m->player_names[i].value = name ? guest::to_guest(copy_text(name)) : 0;
    }
    port::Temporary<std::array<Array, 2>> arrays;
    auto& [values, sizes] = *arrays;
    values = make_numbers();
    const GameKind& kind = game_kind(m->kind_of_game);
    for (const GameSetting& s : kind.settings) append_number(&values, s.has_box && !s.chosen ? -1 : int32_t(s.value));
    sizes = make_numbers();
    const auto add_size = [&](int32_t number) {
        const auto* const field = guest::ptr<const int32_t>(session::rules().value + 0x229) + number;
        append_number(&sizes, field[0] / kWidthUnit);
        append_number(&sizes, field[8] / kHeightUnit);
    };
    for (int32_t i = 0; i < players; ++i) add_size(session::number_of_place(i));
    if (kind.number == kMission) add_size(kPolice);
    session::set_up_match(kind.number, players, &values, &sizes);
    clear_numbers(&sizes);
    clear_numbers(&values);
}
int32_t compare_numbers(const int32_t* a, const int32_t* b) { return int32_t(uint32_t(*a) - uint32_t(*b)); }
void clear_numbers(Array* a) { a->reserve(0, 4); }

// ---- players
void write_name(NamePage* p, const char* name) {
    p->name.value = name ? guest::to_guest(name) : 0;
    call(p, XIIIPage::kClearPaper);
    p->force_animation();
    if (name) print_centered(p, name);
}
void clear_guests(HGMenuLevel* m) {
    for (int32_t i = 1; i < HGMenuLevel::kNames; ++i) write_name(m->names[i].get(), nullptr);
}
void player_clicked(HGMenuLevel* m) {             // only one can be marked, to be sent away
    if (session::game()->finished) return;
    for (int32_t i = 1; i < HGMenuLevel::kNames; ++i) {
        NamePage* const p = m->names[i].get();
        p->marked = p->clicked;
        p->clicked = false;
        panel_page::show_chosen(p, p->marked);
        if (!p->marked) continue;
        m->marked_player = i;
        control::enable(m->kick_button.get());
        m->kick_button->force_animation();
    }
}
void show_player(HGMenuLevel* m, int32_t number, const char* name) { write_name(m->names[place_of(number)].get(), *name ? name : nullptr); }
const char* player_name(HGMenuLevel* m, int32_t number) { return m->names[place_of(number)]->name.get(); }
std::string match_line(char level, const char* title, int32_t kind, int32_t players) {
    constexpr size_t kTitle = sizeof(match::FoundHost::game) - sizeof("0~~0~0");
    return std::format("{}~{}~{}~{}", level, std::string_view(title ? title : "(null)").substr(0, kTitle), kind, char('0' + players)); // bytes, not letters
}
std::string match_line(const HGMenuLevel* m, char level, int32_t players) { return match_line(level, file_list::chosen_text(m->files.get()), m->kind_of_game, players); }
char chosen_level_digit(const HGMenuLevel* m) { return char('0' + file_list::chosen_index(m->files.get())); }
void announce_match(HGMenuLevel* m) {
    int32_t players = 0;
    for (int32_t i = 0; i < HGMenuLevel::kNames; ++i) {
        const char* const name = m->names[i]->name.get();
        session::announce_name(session::number_of_place(i), name);
        if (name && *name) ++players;
    }
    session::rename(GuestText(match_line(m, chosen_level_digit(m), players)));
}
void add_computer_player(HGMenuLevel* m) {
    const char* const kName = guest::ptr<const char>(kProgram.at(0x5302cc));
    const int32_t number = session::take_place(2);
    if (!number) return;
    show_player(m, number, kName);
    session::announce_name(number, kName);
}
void kick(HGMenuLevel* m) {
    for (int32_t i = 1; i < HGMenuLevel::kNames; ++i) {
        NamePage* const p = m->names[i].get();
        if (!p->marked) continue;
        const int32_t number = session::free_place(i);
        write_name(p, nullptr);
        p->marked = false;
        session::announce_name(number, empty_text());
    }
    control::disable(m->kick_button.get());
    m->kick_button->force_animation();
}

// ---- games that were found
void join_address(HGMenuLevel* m) {
    start_search(m, true);
    const char* const address = m->address->text;
    bool known = false;
    for (const Node* n = m->hosts->first.get(); n && !known; n = n->next.get()) known = std::strcmp(host_of(n)->address, address) == 0;
    if (!known) {
        match::FoundHost* const host = new_host();
        std::strcpy(host->address, address);
        host->typed = true;
        host->answered = false;
        DataNode* const node = new_host_node();
        put_host(node, host);
        m->hosts->insert_before(m->hosts->first.get(), node);
    }
    session::search_address(address);
}
void scan(HGMenuLevel* m) {
    clear_hosts(m);
    start_search(m, false);
    port::Temporary<std::array<char, sizeof(match::FoundHost::address) + 1>> address;
    for (const Node* n = m->hosts->first.get(); n; n = n->next.get()) {
        match::FoundHost* const host = host_of(n);
        if (!host->typed) continue;
        host->answered = false;
        std::snprintf(address->data(), address->size(), "%.15s", host->address);
        session::ask_address(address->data());
    }
    session::search();
}
void show_hosts(HGMenuLevel* m, bool finished) {
    end_search(m);
    if (finished) list_hosts(m);
}
void remove_address(HGMenuLevel* m) {
    auto& box = reinterpret_cast<Ptr<XIIIObject>&>(session::game()->waiting_box);
    if (box) destroy_object(box.get());
    box.value = 0;
    const match::FoundHost* const host = server_list::chosen(m->servers.get());
    remove_lines(m);
    for (Node *n = m->hosts->first.get(), *next; n; n = next) {
        next = n->next.get();
        if (std::strcmp(host->address, host_of(n)->address) == 0) remove_host(m, n);
    }
    end_search(m);
    list_hosts(m);
    for (PlateButton* const b : {m->remove_button.get(), m->connect_button.get()}) {
        control::disable(b);
        b->force_animation();
    }
}
void clear_hosts(HGMenuLevel* m) {
    remove_lines(m);
    for (Node *n = m->hosts->first.get(), *next; n; n = next) {
        next = n->next.get();
        if (!host_of(n)->typed) remove_host(m, n);
    }
}
void add_host(HGMenuLevel* m, const match::FoundHost* found) {
    for (const Node* n = m->hosts->first.get(); n; n = n->next.get()) {
        match::FoundHost* const host = host_of(n);
        if (!host->typed || std::strcmp(host->address, found->address) != 0) continue;
        *host = *found;
        host->typed = host->answered = true;
        return;
    }
    DataNode* const node = new_host_node();
    match::FoundHost* const host = new_host();
    *host = *found;
    host->typed = m->typed_search;
    if (m->typed_search) host->answered = true;
    put_host(node, host);
    m->hosts->append(node);
}
int32_t copy_addresses(HGMenuLevel* m, Ptr<Address>* to) {
    int32_t count = 0;
    for (const Node* n = m->hosts->first.get(); n; n = n->next.get()) count += host_of(n)->typed;
    to->value = 0;
    if (!count) return 0;
    to->value = allocate(uint32_t(count) * sizeof(Address));
    Address* address = to->get();
    for (const Node* n = m->hosts->first.get(); n; n = n->next.get()) {
        if (!host_of(n)->typed) continue;
        int32_t parts[4]{};
        std::sscanf(host_of(n)->address, "%d.%d.%d.%d", &parts[0], &parts[1], &parts[2], &parts[3]);
        for (int32_t i = 0; i < 4; ++i) (*address)[i] = uint8_t(parts[i]);
        ++address;
    }
    return count;
}
void set_addresses(HGMenuLevel* m, int32_t count, const Address* addresses) {
    m->hosts->clear();
    for (; count > 0; --count, ++addresses) {
        const Address a = *addresses;
        match::FoundHost* const host = new_host();
        char text[16];
        std::snprintf(text, sizeof text, "%d.%d.%d.%d", a[0], a[1], a[2], a[3]);
        auto* const bytes = reinterpret_cast<char*>(host);
        std::memcpy(bytes + (host->address - bytes), text, std::strlen(text) + 1); // the end of 15 characters lies in the next member, as in the original
        host->typed = true;
        host->answered = false;
        DataNode* const node = new_host_node();
        put_host(node, host);
        m->hosts->append(node);
    }
}
match::FoundHost* can_join(HGMenuLevel* m) { return server_list::chosen(m->servers.get()); }
char* can_host(HGMenuLevel* m) {
    return m->page == HGMenuLevel::kCreateReady || m->page == HGMenuLevel::kHosting ? file_list::chosen_file(m->files.get()) : save_list::chosen_file(m->saves.get());
}
} // namespace hgn::screens::level
