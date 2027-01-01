// HGLevel: reads the file of a mission, with a picture and a gauge meanwhile, and starts the level that shows the mission.
#include "base/debug.h"
#include "play/arrays.h"
#include "play/loading.h"
#include "play/resources.h"
#include "play/sounds.h"
#include "play/tiles.h"
#include "ui/cells.h"
#include "ui/media.h"
#include <cstdio>
#include <cstring>
#include <strings.h>

namespace hgn::play::loading {
namespace {
constexpr auto kC = port::Convention::Cdecl;
constexpr port::Original<bool(int32_t, int32_t)> play_cd_audio{"xiiigame", 0x10018bb0, kC};
constexpr port::Original<addr(addr)> get_compound_file{"xiiigame", 0x1001c790, kC};
constexpr port::Original<int32_t(addr, int32_t, int32_t)> seek_file{"xiiigame", 0x1001cb20, kC};
constexpr port::Original<int32_t(addr)> get_compound_count{"xiiigame", 0x1001b6b0, kC};
constexpr port::Original<uint32_t(addr, int32_t, char*)> get_compound_info{"xiiigame", 0x1001b720, kC};
constexpr port::Original<addr(const char*, int32_t)> open_archive{"xiiigame", 0x1001a5e0, kC};
constexpr port::Original<addr(addr)> set_archive{"xiiigame", 0x1001a590, kC};
constexpr port::Original<bool(logic::KnowledgeMap*, uint32_t, uint32_t)> is_blocked{"hooligans", 0x4789d0};
constexpr port::Original<XIIIObject*(XIIIObject*)> construct_mastermind{"hooligans", 0x4794b0};
constexpr uint32_t kGraphicFile = 6, kSoundFile = 7, kPictureFile = 16; // types of files; the last one is a XIIIGraphicNode with its pixels

XIIIEngine* game() { return variable<XIIIEngine>(0x545210).get(); }
struct Name { char text[260]; };
template <class T, class Construct> T* make(addr table, Construct construct) {
    auto* const object = guest::ptr<T>(allocate(sizeof(T)));
    if (!object) return nullptr;
    construct(object);
    if (table) use_table(object, table);
    return object;
}
XIIIObjects* make_objects(uint32_t size, addr table) {
    auto* const o = guest::ptr<XIIIObjects>(allocate(size));
    if (!o) return nullptr;
    construct_objects(kProgram, o, true);
    use_table(o, table);
    return o;
}
void allow_whole_nodes(XIIIGraphicList* list, bool on) { call(list, 75, on); } // files that hold a XIIIGraphicNode
bool begins_with(const char* name, const char* start) { return !strncasecmp(name, start, std::strlen(start)); }

struct Bot : XIIINode {                           // HBBot
    Ptr<XIIIList> tasks;
    uint32_t unused[4];
};
static_assert(sizeof(Bot) == 0x3c);
} // namespace

// ---- the screen ------------------------------------------------------------------------------------------
void on_populate(MissionFiles* f) {
    const char* const title = f->title.get();
    allow_whole_nodes(f->graphics.get(), true);
    const auto show = [f](const char* picture) { call(f, XIIILevel::kPreLoadWithPicture, 0, picture, 0, 0, program_text(0x53149c), 1, 0); };
    if ((title[0] | 32) != 'l' || (title[1] | 32) != 'e' || (title[2] | 32) != 'v') return show(program_text(0x531490));
    const size_t length = std::strlen(title);     // "LEV01" to "LEV19" have pictures of their own
    const port::Temporary<Name> picture;
    std::snprintf(picture->text, sizeof(Name), "mnldscrn%02d", title[length - 1] - '0' + (title[length - 2] == '1' ? 10 : 0));
    show(picture->text);
}
void on_populate_loader(MissionFiles* f) {        // the picture is made for 640x480 and in the middle
    allow_whole_nodes(f->graphics.get(), false);
    static_cast<XIIICell*>(static_cast<XIIIObject*>(f->loader_gauge.get()))->move_to((game()->screen_width - 640) / 2 + 99, (game()->screen_height - 480) / 2 + 418);
}
bool on_pre_load_source(MissionFiles* f) { return load(f, f->file); }
void on_post_populate(MissionFiles* f) {
    auto* const circles = static_cast<SelectionResource*>(make_objects(sizeof(SelectionResource), tables::kSelectionResource));
    f->circles.value = guest::to_guest(circles);
    circles->load(2, 1, 10);
    auto* const cache = guest::ptr<SequenceCache>(allocate(sizeof(SequenceCache)));
    if (cache) {
        construct_xiii_list(kProgram, cache);
        use_table(cache, tables::kSequenceCache);
        cache->first_used.value = 0;
        cache->graphics.value = guest::to_guest(make<XIIIGraphicList>(0, [](XIIIGraphicList* l) { construct_graphic_list(kProgram, l); }));
        cache->node_bytes = cache->pixel_bytes = 0;
    }
    variable<SequenceCache>(0x546608).value = guest::to_guest(cache);
    auto* const gore = static_cast<GoreResourceSet*>(make_objects(sizeof(GoreResourceSet), tables::kGoreResources));
    if (gore) gore->sorts = 2;
    f->gore.value = guest::to_guest(gore);
    f->gore->load();
    variable<GoreResourceSet>(0x546590) = f->gore;
    call(f, XIIILevel::kSetLeaveMode, XIIILevel::kPause);
    call(f, XIIINode::kMoveBefore, the_mission());
    call(game(), XIIIEngine::kSelectLevel, the_mission());
}
XIIISortedList* create_sound_source(MissionFiles*) {
    auto* const list = make<SoundController>(tables::kSounds, [](SoundController* c) { sound_list::construct(c); });
    if (list) list->ear_x = list->ear_y = 0;
    variable<SoundController>(0x5460cc).value = guest::to_guest(list);
    return list;
}
void do_deactivate(MissionFiles* f) {
    MediaList::stop(f->sounds.get());
    f->XIIIList::clear();
}
void on_free(MissionFiles* f) {
    destroy(f->bots);
    destroy(f->mastermind);
    destroy(variable<SequenceCache>(0x546608));
    destroy(variable<ResourceSet>(0x5460d8));
    destroy(f->gore);
    destroy(f->map);
    destroy(f->tiles);
    destroy(f->circles);
    destroy(f->all_graphics);
    destroy(f->all_sounds);
    if (f->logic_data) guest::free(f->logic_data);
    f->logic_data = 0;
    if (f->mastermind_data) guest::free(f->mastermind_data);
    f->mastermind_data = 0;
}

// ---- the map ---------------------------------------------------------------------------------------------
void set_cells(MissionFiles* f, logic::KnowledgeMap* cells) { f->cells.value = guest::to_guest(cells); }
int32_t width(const MissionFiles* f) { return f->map->width; }
int32_t height(const MissionFiles* f) { return f->map->height; }
bool is_free(const MissionFiles* f, uint32_t x, uint32_t y) { return f->cells && !is_blocked(f->cells.get(), x & 0xffff, y & 0xffff); }
void start_place(const MissionFiles* f, int32_t player, int32_t* x, int32_t* y) {
    const bool good = player >= 0 && player < f->player_count;
    *x = good ? int32_t(f->start_x[player]) : -1;
    *y = good ? int32_t(f->start_y[player]) : -1;
}

// ---- computer players ------------------------------------------------------------------------------------
void load_opponents(MissionFiles* f, addr data, uint32_t size) { // no data: as they are at the start of the mission
    if (!data) {
        data = f->mastermind_data;
        size = f->mastermind_size;
    }
    destroy(f->bots);
    destroy(f->mastermind);
    f->bots.value = guest::to_guest(make<XIIIList>(tables::kBots, [](XIIIList* l) { construct_xiii_list(kProgram, l); }));
    if (!size) return;
    auto* const stream = make<XIIIMemoryStream>(0, [](XIIIMemoryStream* s) { construct_memory_stream(s); });
    const auto load = [stream](addr from, uint32_t bytes) {
        stream->open(guest::ptr<void>(from), bytes, 1, 0);
        XIIIObject* const object = load_object(kProgram, stream, nullptr);
        stream->close();
        return object;
    };
    for (int32_t i = 0; i < f->player_count; ++i) {
        auto* bot = f->bot_data[i] ? static_cast<XIIINode*>(load(f->bot_data[i], f->bot_sizes[i])) : nullptr;
        if (!bot) {
            debug("(INT) No bot data for player {}\n", i);
            bot = make<Bot>(tables::kBot, [](Bot* b) {
                construct_xiii_node(kProgram, b);
                std::memset(b->unused, 0, sizeof b->unused);
                b->tasks.value = guest::to_guest(make<XIIIList>(0, [](XIIIList* l) { construct_xiii_list(kProgram, l); }));
            });
        }
        if (!bot) continue;
        f->bots->append(bot);
        bot->set_id(i);
    }
    f->mastermind.value = guest::to_guest(load(data, size));
    if (!f->mastermind) {
        debug("(INT) No data for the master mind\n");
        constexpr uint32_t kSize = 0x64;
        auto* const m = guest::ptr<XIIIObject>(allocate(kSize));
        f->mastermind.value = guest::to_guest(m ? construct_mastermind(m) : nullptr);
    }
    guest::ref<Ptr<XIIIList>>(f->mastermind.value + 0x2c) = f->bots;
    destroy_object(stream);
}

// ---- the file ---------------------------------------------------------------------------------------------
namespace {
class Loader {
public:
    Loader(MissionFiles* files, const char* name) : f(files), graphics(files->graphics.get()), bar(static_cast<Gauge*>(static_cast<XIIIObject*>(files->loader_gauge.get()))), file(name) {}
    void load() {
        start();
        load_map();
        show(0x53180c);
        load_resources();
        load_tiles();
        load_minimap();
        show(0x53176c);
        load_players();
        load_mastermind();
        load_interface();
        load_logic();
        show(0x53169c);
        the_engine()->timer();
        destroy_object(stream);
    }

private:
    MissionFiles* const f;
    XIIIGraphicList* const graphics;
    Gauge* const bar;
    const char* const file;
    XIIIPage* page = nullptr;
    addr before = 0, level = 0;                   // archives
    XIIIFileStream* stream = nullptr;
    uint16_t tile_count = 0;
    const port::Temporary<int32_t> at;
    const port::Temporary<uint32_t> size;

    void show(addr text) {
        call(page, XIIIPage::kClearPaper);
        call(page, XIIIPage::kPrintCentered, program_text(text));
        the_engine()->timer();
    }
    void add_to_maximum(int32_t more) { gauge::set_maximum(bar, bar->maximum + more); }
    bool look_up(addr name) { return platform::lookup_compound(level, program_text(name), &*at, &*size); }
    template <class... A> void fail(std::format_string<A...> format, A&&... args) { write_error_text(std::format(format, std::forward<A>(args)...)); }

    void start() {
        auto& track = guest::ref<int32_t>(kProgram.at(0x546128)); // each mission has the next music
        track = track + 1 > 4 ? 1 : track + 1;
        play_cd_audio(track, track);
        page = make<XIIIPage>(0, [](XIIIPage* p) { construct_page(kProgram, p); });
        auto* const cell = static_cast<XIIICell*>(static_cast<XIIIObject*>(f->loader_cell.get()));
        cell->append(page);
        const port::Temporary<Color> white;
        *white = {255, 255, 255};
        page->create(0, 0, cell->width, 20, &*white, nullptr, true);
        show(0x5318ec);
        page->stop_animation();
        before = platform::get_compound();
        const addr resource = open_archive(program_text(0x5318e0), 0);
        if (!resource) fail("Couldn't open resource.x13. Your installation may be wrong.");
        set_archive(resource);
        level = open_archive(file, 0);
        if (!level) fail("Couldn't open level compound {}.x13", file);
        stream = make<XIIIFileStream>(0, [](XIIIFileStream* s) { construct_file_stream(s); });
        stream->open_compound(level);
        gauge::set_maximum(bar, kExpected);
    }
    static constexpr int32_t kExpected = 0x2b46c52; // bytes of the interface; the maximum before the size of the level is known
    void load_map() {
        show(0x531878);
        if (!look_up(0x531874)) fail("Level file {} is corrupt. It contains no map file", file);
        const port::Temporary<uint16_t> width, height, tiles;
        if (!stream->read_short(&*width) || !stream->read_short(&*height) || !stream->read_short(&*tiles)) fail("Header of map in level {} is corrupt.", file);
        const int32_t cells = *width * *height;
        const addr data = allocate(uint32_t(cells) * 2);
        for (int32_t i = 0; i < cells; ++i) stream->read_short(guest::ptr<uint16_t>(data) + i);
        f->map.value = guest::to_guest(make<TileMap>(tables::kTileMap, [&](TileMap* m) {
            construct_xiii_object(kProgram, m);
            m->width = *width;
            m->height = *height;
            m->tiles.value = data;
        }));
        tile_count = *tiles;
        add_to_maximum(cells * 2);
        gauge::set_value(bar, cells * 2);
        add_to_maximum(tile_count * kBytesOfTile);
        add_to_maximum(100000);
    }
    static constexpr int32_t kBytesOfTile = 3350;
    void load_resources() {
        allow_whole_nodes(graphics, true);
        if (!look_up(0x531800)) fail("Level file {} is corrupt. It contains no resource file", file);
        XIIIObject* const set = load_object(kProgram, stream, nullptr);
        variable<XIIIObject>(0x5460d8).value = guest::to_guest(set);
        if (!set) fail("Resource in level {} is corrupt.", file);
        set_archive(level);
        allow_whole_nodes(graphics, true);
    }
    void load_tiles() {
        show(0x531798);
        char* const name = guest::ptr<char>(kProgram.at(0x53178c)); // "TILE0000"
        for (int32_t i = 0; i < tile_count; ++i) {
            for (int32_t digit = 7, rest = i; digit >= 4; --digit, rest /= 10) name[digit] = char('0' + rest % 10);
            graphics->add_file(name);
            gauge::set_value(bar, bar->value + kBytesOfTile);
            if (i % 100 == 0) the_engine()->timer();
        }
        auto* const set = static_cast<TileSet*>(make_objects(sizeof(TileSet), tables::kTileSet));
        f->tiles.value = guest::to_guest(set);
        call(set, kXIIIObjectsLoadSlot, int32_t(tile_count));
        allow_whole_nodes(graphics, false);
    }
    static constexpr uint32_t kXIIIObjectsLoadSlot = 31;
    void load_minimap() {
        show(0x531780);
        const char* const name = program_text(0x531778);
        f->minimap.value = guest::to_guest(graphics->add_file(name));
        if (f->minimap->data) return;
        destroy_object(f->minimap.get());
        allow_whole_nodes(graphics, true);
        f->minimap.value = guest::to_guest(graphics->add_file(name));
    }
    void load_players() {
        if (!look_up(0x53027c)) return;
        stream->open_compound(level);
        const port::Temporary<Name> line, name;
        for (int32_t i = 0; i < 3; ++i) stream->read_line(line->text);
        int32_t red, green, blue;
        const bool has_color = std::sscanf(line->text, "%d %d %d", &red, &green, &blue) == 3;
        f->water_color = has_color ? platform::get_color(red, green, blue) : platform::get_color(128, 128, 128);
        f->player_count = 0;
        // Each player has a title, a name and a start line. Missing numbers keep their previous values.
        int32_t x = 0, y = 0, start_parameter = 1000;
        while (stream->read_line(line->text)) {
            const int32_t n = f->player_count;
            name->text[0] = 0;
            stream->read_line(name->text);
            stream->read_line(line->text);
            std::sscanf(line->text, "%d %d %d", &x, &y, &start_parameter);
            f->start_x[n] = x;
            f->start_y[n] = y;
            f->start_parameter[n] = start_parameter;
            load_player(n, name->text);
            f->player_count = n + 1;
            if (f->player_count >= MissionFiles::kPlayers) break;
        }
    }
    void load_player(int32_t n, const char* name) {
        if (!*name) {
            f->bot_data[n] = 0;
        } else if (begins_with(name, "Player")) {
            files()->player = n;
            f->bot_data[n] = 0;
        } else if (!begins_with(name, "Bot") && !begins_with(name, "Police")) {
            f->bot_data[n] = 0;
            debug("(INT) Unknown player type {}\n", name);
        } else {
            const int32_t place = seek_file(get_compound_file(level), 0, 1);
            const port::Temporary<Name> data;
            const bool fits = std::snprintf(data->text, sizeof(Name), "%s%d", name, n) < int(sizeof(Name));
            if (fits && platform::lookup_compound(level, data->text, &*at, &*size)) {
                f->bot_sizes[n] = *size;
                f->bot_data[n] = allocate(*size);
                stream->read(guest::ptr<void>(f->bot_data[n]), f->bot_sizes[n]);
            }
            seek_file(get_compound_file(level), place, 0);
        }
    }
    void load_mastermind() {
        if (f->has_mastermind && look_up(0x5293b0)) {
            f->mastermind_size = *size;
            f->mastermind_data = allocate(*size);
            stream->read(guest::ptr<void>(f->mastermind_data), f->mastermind_size);
        } else {
            f->mastermind_data = 0;
        }
    }
    void load_interface() {                       // all pictures and sounds of the archive that was open before, except those of the menu and the tutorial
        set_archive(before);
        show(0x531754);
        auto* const pictures = make<XIIIGraphicList>(0, [](XIIIGraphicList* l) { construct_graphic_list(kProgram, l); });
        f->all_graphics.value = guest::to_guest(pictures);
        auto* const all_sounds = make<XIIISortedList>(0, [](XIIISortedList* l) { sound_list::construct(l); });
        f->all_sounds.value = guest::to_guest(all_sounds);
        const uint32_t step = uint32_t(bar->maximum / 400);
        first = value = bar->value;
        int32_t shown = value;
        const port::Temporary<Name> name, next;
        const auto bytes_of = [](const XIIIGraphicNode* g) { return g->width * g->height * 2; };
        for (int32_t i = 0; i < get_compound_count(before); ++i) {
            const uint32_t type = get_compound_info(before, i, name->text);
            if (!begins_with(name->text, "mn") && !begins_with(name->text, "tut")) {
                if (type == kGraphicFile) {
                    const bool is_node = get_compound_info(before, i + 1, next->text) == kPictureFile
                        && !std::strncmp(next->text, name->text, size_t(std::max<ptrdiff_t>(std::strstr(next->text, ".g13") - next->text, 0)));
                    if (!is_node) {
                        allow_whole_nodes(pictures, false);
                        value += bytes_of(pictures->add_file(name->text)) + 150;
                    }
                } else if (type == kSoundFile) {
                    if (auto* const s = static_cast<XIIIMediaNode*>(all_sounds->add_loaded(name->text))) value += s->size() * 2 + 100;
                } else if (type == kPictureFile) {
                    allow_whole_nodes(pictures, true);
                    XIIIGraphicNode* const g = pictures->add_file(name->text);
                    value += bytes_of(g) + 350;
                    if (g->blit.keys.source.mode == decltype(g->blit.keys.source.mode)(1)) call(g, XIIIGraphicNode::kSetDefaultSourceKey);
                }
            }
            if (uint32_t(value - shown) > step) {
                shown = value;
                gauge::set_value(bar, value);
                the_engine()->timer();
            }
        }
    }
    int32_t first = 0, value = 0;                 // of the gauge
    void load_logic() {
        if (!platform::lookup_compound(level, program_text(0x529408), &*at, &f->logic_size)) debug("(INT) Level {} has no logix file\n", file);
        if (f->logic_data) guest::free(f->logic_data);
        f->logic_data = allocate(f->logic_size);
        if (!stream->read(guest::ptr<void>(f->logic_data), f->logic_size)) debug("(INT) Couldn't read logix file of level {}\n", file);
        debug("(INT) Interface has {} bytes, expected {}\n", value - first, int32_t(kExpected));
    }
};
} // namespace
bool load(MissionFiles* f, const char* file) {
    Loader(f, file).load();
    return true;
}
} // namespace hgn::play::loading
