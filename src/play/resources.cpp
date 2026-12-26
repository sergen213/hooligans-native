#include "play/resources.h"
#include "base/debug.h"
#include "play/world.h"
#include "ui/cells.h"
#include "ui/sequence.h"
#include <cstring>

namespace hgn::play::resources {
namespace {
constexpr port::Original<bool(int32_t, char*)> get_folder_name{"xiiigame", 0x10016db0, port::Convention::Cdecl};
constexpr port::Original<bool(char*, const char*, const char*)> append_to_path{"xiiigame", 0x10018450, port::Convention::Cdecl};
constexpr port::Original<void(addr, int32_t)> select_pixel_x{"xiiigame", 0x100107e0, port::Convention::Cdecl}, select_pixel_y{"xiiigame", 0x10010850, port::Convention::Cdecl};
SequenceCache* cache() { return variable<SequenceCache>(0x546608).get(); }
ResourceMove* move_at(const ThingResource* r, int32_t i) { return static_cast<ResourceMove*>(r->at(i)); }
template <class T> T* create_with(addr table, T* (*construct)(const Library&, T*)) {
    auto* const object = guest::ptr<T>(allocate(sizeof(T)));
    if (!object) return nullptr;
    construct(kProgram, object);
    use_table(object, table);
    return object;
}
Gauge* gauge() { return static_cast<Gauge*>(static_cast<XIIIObject*>(the_engine()->level->loader_gauge.get())); }
bool load_owned(XIIIStream* stream, XIIIObject* owner, auto& member) {
    member.value = guest::to_guest(load_object(kProgram, stream, owner));
    return true;
}
} // namespace
ResourceSet* of_mission() { return variable<ResourceSet>(0x5460d8).get(); }

// ---- the set ---------------------------------------------------------------------------------------------
ResourceSet* create_set() {
    auto* const s = guest::ptr<ResourceSet>(allocate(sizeof(ResourceSet)));
    if (!s) return nullptr;
    construct_xiii_object(kProgram, s);
    use_table(s, tables::kResourceSet);
    s->graphics.value = s->sounds.value = s->things.value = 0;
    return s;
}
bool load_bytes(ResourceSet*, XIIIStream* stream) {
    const port::Temporary<int32_t> bytes;
    stream->read_integer(&*bytes);
    if (gauge()) {
        gauge::set_minimum(gauge(), 0);
        gauge::set_maximum(gauge(), gauge()->maximum + *bytes);
    }
    return true;
}
bool save_bytes(ResourceSet* s, XIIIStream* stream) {
    int32_t bytes = (s->graphics->size + s->sounds->size) * 2;
    for (const XIIINode* node = s->things->first.get(); node; node = node->next.get())
        if (const auto* const r = guest::ptr<ThingResource>(node->data))
            for (int32_t i = 0; i < r->array.count; ++i) if (const ResourceMove* const m = move_at(r, i)) bytes += m->bytes;
    return stream->write_integer(uint32_t(bytes));
}
bool load_things(ResourceSet* s, XIIIStream* stream) {
    load_owned(stream, s, s->things);
    if (!s->things) return false;
    s->things->set.value = guest::to_guest(s);
    return true;
}
bool save_things(ResourceSet* s, XIIIStream* stream) { return save_object(kProgram, s->things.get(), stream, false); }
bool on_register_object(ResourceSet* s, XIIIObject* object, bool) {
    if (auto* const list = object_cast<ResourceList>(object)) list->set.value = guest::to_guest(s);
    return true;
}
void on_free(ResourceSet* s) {
    destroy_object(s->graphics.get());
    destroy_object(s->sounds.get());
    destroy_object(s->things.get());
}
ThingResource* use(ResourceSet* s, const char* name) {
    if (!s->things) return nullptr;
    auto* const node = call<ResourceNode*>(s->things.get(), XIIIList::kFindName, name);
    if (!node) return nullptr;
    add_user(node);
    return guest::ptr<ThingResource>(node->data);
}
void stop_using(ResourceSet* s, ThingResource* r) {
    if (!s->things) return;
    for (XIIINode* node = s->things->first.get(); node; node = node->next.get())
        if (node->data == guest::to_guest(r)) return stop_using_node(s, static_cast<ResourceNode*>(node));
}
void stop_using_node(ResourceSet* s, ResourceNode* node) { // and the node with the name that this one begins with, whose sequences it shares
    while (remove_user(node) && node->own > 0) {
        ResourceNode* other = nullptr;
        for (XIIINode* n = s->things->first.get(); n && !other; n = n->next.get()) {
            auto* const candidate = static_cast<ResourceNode*>(n);
            if (candidate->own < 1 && !std::strncmp(candidate->name.get(), node->name.get(), std::strlen(candidate->name.get()))) other = candidate;
        }
        if (!other) return;
        node = other;
    }
}
XIIIObject* load_file(ResourceSet*, const char* name) {
    const addr archive = platform::get_compound();
    struct Name { char text[260]; };
    const port::Temporary<Name> file;
    std::strcpy(file->text, name);
    std::strcat(file->text, ".hgt");
    auto* const stream = guest::ptr<XIIIFileStream>(allocate(sizeof(XIIIFileStream)));
    if (stream) construct_file_stream(stream);
    const port::Temporary<int32_t> kind;
    const port::Temporary<uint32_t> size;
    if (platform::lookup_compound(archive, file->text, &*kind, &*size)) {
        stream->open_compound(archive);
    } else {
        const port::Temporary<Name> path;
        get_folder_name(-1, path->text);
        append_to_path(path->text, file->text, path->text);
        if (!stream->open(path->text, 0, 0, 0, 1, 0)) {
            debug("(RES)Couldn't find Resource file {} in compound {} or file {}\n", name, file->text, path->text);
            destroy_object(stream);
            return nullptr;
        }
    }
    call(the_engine()->level->graphics.get(), 75, true) /* files with a XIIIGraphicNode are allowed */;
    XIIIObject* const object = load_object(kProgram, stream, nullptr);
    stream->close();
    destroy_object(stream);
    return object;
}

// ---- its lists -------------------------------------------------------------------------------------------
ResourceList* create_list() { return create_with<ResourceList>(tables::kResourceList, [](const Library& l, ResourceList* list) { return static_cast<ResourceList*>(construct_sorted_list(l, list)); }); }
ResourceNode* create_node_class() {
    auto* const n = guest::ptr<ResourceNode>(allocate(sizeof(ResourceNode)));
    if (!n) return nullptr;
    construct_xiii_node(kProgram, n);
    use_table(n, tables::kResourceNode);
    XIIINode::Own::set_id(n, 0);
    n->own = 0;
    return n;
}
ResourceNode* create_node(XIIIList*) { return create_node_class(); }
namespace {
template <addr Table> FileResource* create_file_node() {
    return create_with<FileResource>(Table, [](const Library& l, FileResource* n) { return static_cast<FileResource*>(construct_xiii_node(l, n)); });
}
} // namespace
FileResource* create_graphic_node(XIIIList*) { return create_file_node<tables::kGraphicFile>(); }
FileResource* create_sound_node(XIIIList*) { return create_file_node<tables::kSoundFile>(); }
void on_free_node(ResourceNode* n) { destroy_object(guest::ptr<XIIIObject>(n->data)); }
void set_own(ResourceNode* n, int32_t own) { n->own = own; }

bool load_data(ResourceNode* n, XIIIStream* stream) {
    const auto shown = [] { return int32_t(uint32_t(gauge()->value) * 1000) / gauge()->maximum; }; // wraps around in large files, as in the original
    const uint32_t before = gauge() ? uint32_t(shown()) : 0;
    XIIIObject* object;
    if (n->own > 0) {
        object = load_object(kProgram, stream, nullptr);
        if (!object) debug("(RES) Couldn't read duplicate {} from resource\n", n->name.get());
    } else {
        debug("Loading resource {}\n", n->name.get());
        object = load_file(static_cast<ResourceList*>(n->list.get())->set.get(), n->name.get());
    }
    call(n, XIIINode::kSetData, object);
    if (gauge() && uint32_t(shown()) > before) the_engine()->timer();
    return true;
}
bool save_data(ResourceNode* n, XIIIStream* stream) { return n->own <= 0 || (n->data && save_object(kProgram, guest::ptr<XIIIObject>(n->data), stream, false)); }
namespace {
// Tells the lists of files about everything that a thing uses.
template <class OnSound, class OnGraphic> void for_each_file(const ResourceNode* n, OnSound on_sound, OnGraphic on_graphic) {
    const auto* const r = guest::ptr<ThingResource>(n->data);
    if (!r) return;                               // its file could not be read
    const ResourceSet* const set = static_cast<ResourceList*>(n->list.get())->set.get();
    FileResources *const graphics = set->graphics.get(), *const sounds = set->sounds.get();
    for (int32_t i = 0; i < r->array.count; ++i) {
        const ResourceMove* const m = move_at(r, i);
        if (!m) continue;
        if (m->sound) on_sound(sounds, m->sound.get());
        for (int32_t color = 0; color < m->colors; ++color)
            for (int32_t row = 0; row < m->sequences; ++row) {
                const Sequence* const s = m->sequence(row, color);
                if (!s) continue;
                for (const XIIINode* f = s->first.get(); f; f = f->next.get()) if (auto* const g = guest::ptr<XIIIGraphicNode>(f->data); g && g->name) on_graphic(graphics, g);
            }
    }
}
} // namespace
bool add_user(ResourceNode* n) {
    n->set_id(n->id + 1);
    if (n->id != 1) return false;
    for_each_file(n, [](FileResources* f, XIIIMediaNode* s) { f->need_sound(s); }, [](FileResources* f, XIIIGraphicNode* g) { f->need_graphic(g); });
    return true;
}
bool remove_user(ResourceNode* n) {
    n->set_id(n->id - 1);
    if (n->id) return false;
    for_each_file(n, [](FileResources* f, XIIIMediaNode* s) { f->drop_sound(s); }, [](FileResources* f, XIIIGraphicNode* g) { f->drop_graphic(g); });
    return true;
}

// ---- moves -----------------------------------------------------------------------------------------------
ResourceMove* create_move() {
    auto* const m = guest::ptr<ResourceMove>(allocate(sizeof(ResourceMove)));
    if (!m) return nullptr;
    construct_objects(kProgram, m, true);
    use_table(m, tables::kResourceMove);
    m->sound.value = 0;
    m->sequences = m->colors = 0;
    m->repeats = 1;
    m->moves = false;
    m->has_masks = false;
    m->bytes = 60;
    m->number = 0;
    return m;
}
bool load_sound(ResourceMove* m, XIIIStream* stream) {
    const port::Temporary<Ptr<char>> name;
    name->value = 0;
    stream->read_text(&*name);
    if (!*name) {
        m->sound.value = 0;
        return true;
    }
    XIIISortedList* const all = the_engine()->level->sounds.get();
    XIIINode* sound = call<XIIINode*>(all, XIIIList::kFindName, name->get());
    if (!sound) sound = all->add_loaded(name->get());
    m->sound.value = guest::to_guest(sound);
    release(&*name);
    return true;
}
bool save_sound(ResourceMove* m, XIIIStream* stream) { return stream->write_text(m->sound ? m->sound->name.get() : nullptr); }
namespace {
XIIINode* first_frame(const ResourceMove* m, int32_t i) {
    const auto* const s = static_cast<const Sequence*>(static_cast<const XIIIObject*>(m->items()[i].get()));
    return s ? s->first.get() : nullptr;
}
} // namespace
bool load_masks(ResourceMove* m, XIIIStream* stream) {
    stream->read_bool(&m->has_masks);
    if (!m->has_masks) return true;
    for (int32_t i = 0; i < m->array.count; ++i)
        for (XIIINode* frame = first_frame(m, i); frame; frame = frame->next.get()) {
            XIIIObject* const mask = load_object(kProgram, stream, nullptr);
            if (!mask) return false;
            frame->set_id(int32_t(guest::to_guest(mask)));
        }
    return true;
}
bool save_masks(ResourceMove* m, XIIIStream* stream) {
    stream->write_byte(m->has_masks);
    if (!m->has_masks) return true;
    for (int32_t i = 0; i < m->array.count; ++i)
        for (const XIIINode* frame = first_frame(m, i); frame; frame = frame->next.get()) {
            auto* const mask = guest::ptr<XIIIObject>(uint32_t(frame->id));
            if (!mask || !save_object(kProgram, mask, stream, false)) return false;
        }
    return true;
}
bool on_load_from(ResourceMove* m, XIIIObject*) {
    if (gauge()) gauge::set_value(gauge(), gauge()->value + m->bytes);
    if (m->sound) call(m->sound.get(), XIIIMediaNode::kSetRepeats, m->repeats == -2 ? 1 : int32_t(m->repeats));
    constexpr int32_t kOldColors = 5, kColors = 8; // older files have fewer players
    if (m->colors != kOldColors) return true;
    m->colors = kColors;
    m->array.reserve(m->sequences * kColors, 4);
    const auto put = [m](int32_t i, addr value) { if (i >= 0 && i < m->array.count) m->items()[i].value = value; };
    for (int32_t row = m->sequences; row >= 0; --row) {
        for (int32_t c = 0; c < kOldColors; ++c) if (row * kColors + c < m->array.count) put(row * kColors + c, m->items()[row * kOldColors + c].value);
        for (int32_t c = kOldColors; c < kColors; ++c) put(row * kColors + c, 0);
    }
    return true;
}
void do_deactivate_move(ResourceMove* m) {
    for (int32_t row = 0; row < m->sequences; ++row) {
        const Sequence* const s = m->colors > 0 ? static_cast<Sequence*>(static_cast<XIIIObject*>(m->items()[row * m->colors].get())) : nullptr;
        if (!s) {
            if (row * 8 < m->array.count) m->items()[row * 8].value = 0;
            continue;
        }
        for (const XIIINode* frame = s->first.get(); frame; frame = frame->next.get()) destroy_object(object_cast<ColorMask>(guest::ptr<XIIIObject>(uint32_t(frame->id))));
    }
    XIIIObjects::Own::do_deactivate(m);
}
Sequence* sequence(ResourceMove* m, int32_t row, int32_t color) { return m->sequence(row, color); }
Sequence* animation(ResourceMove* m, int32_t direction, int32_t color) {
    return find(m, m->sequences == 8 ? direction : m->sequences == 4 ? direction / 2 : 0, color);
}
Sequence* part(ResourceMove* m, int32_t number, int32_t color) { return find(m, number, color); }
Sequence* find(ResourceMove* m, int32_t row, int32_t color) {
    if (row < 0 || row >= m->sequences) return nullptr;
    if (color < 0 || color >= m->colors) color = 0;
    Sequence* s = static_cast<Sequence*>(static_cast<XIIIObject*>(m->items()[row * m->colors + color].get()));
    if (!color) return s;
    if (s) {
        guest::ptr<CachedSequence>(uint32_t(s->id))->use();
        return s;
    }
    const Sequence* const first = m->sequence(row, 0);
    if (!first) return nullptr;
    s = m->has_masks ? copy_colored(m, first, guest::ref<uint32_t>(guest::ref<addr>(kProgram.at(0x546338)) + uint32_t(color) * 4)) : copy_transparent(m, first);
    store(m, row, color, s);
    CachedSequence* const cached = cache()->add(s);
    cached->owner.value = guest::to_guest(m);
    cached->owner_argument1 = row;
    cached->owner_argument2 = color;
    s->set_id(int32_t(guest::to_guest(cached)));
    cached->use();
    return s;
}
Sequence* store(ResourceMove* m, int32_t row, int32_t color, Sequence* s) {
    if (color < 0 || color >= m->colors || row < 0) return s;
    const auto bytes_of = [](const Sequence* q) { return q->count * int32_t(sizeof(Frame)) + int32_t(sizeof(Sequence)); };
    if (s) {
        if (row >= m->sequences) {
            m->sequences = row + 1;
            m->array.reserve((row + 1) * m->colors, 4);
        }
        const int32_t i = row * m->colors + color;
        if (auto* const old = static_cast<Sequence*>(static_cast<XIIIObject*>(m->items()[i].get()))) {
            m->bytes = m->bytes - bytes_of(old);
            destroy_object(old);
        }
        m->bytes = m->bytes + bytes_of(s);
        if (i >= 0 && i < m->array.count) m->items()[i].value = guest::to_guest(s);
        return s;
    }
    for (int32_t last = m->sequences - 1; row < last; --last) // moves them in the wrong direction, as the original does
        for (int32_t c = 0; c < m->colors; ++c)
            if (const int32_t i = last * m->colors + c; i >= 0 && i < m->array.count) m->items()[i].value = m->items()[i - m->colors].value;
    m->sequences = m->sequences - 1;
    m->array.reserve(m->sequences * m->colors, 4);
    return nullptr;
}
void drop(ResourceMove* m, int32_t row, int32_t color) {
    const int32_t i = row * m->colors + color;
    auto& item = m->items()[i];
    if (!item) return debug("(RES) Unhandled exception during HGResourceMove::ResetSequence({},{})\n", row, color);
    destroy_object(item.get());
    if (i < m->array.count) item.value = 0;
}
namespace {
// Copies all frames. `change` gets the frame and the copy of its picture, which it changes.
template <class Change> Sequence* copy(const Sequence* from, bool sources_first, Change change) {
    auto* const s = guest::ptr<Sequence>(allocate(sizeof(Sequence)));
    if (s) sequence::construct(s);
    call(s, XIIINode::kSetData, from->data);
    call(s, Sequence::kSetRepeats, from->repeats);
    call(s, Sequence::kSetFramesPerPulse, from->frames_per_pulse);
    for (const Frame* f = from->first_frame(); f; f = static_cast<const Frame*>(f->next.get())) {
        XIIIGraphicNode* const g = f->graphic();
        XIIIGraphicNode* const picture = cache()->add_graphic(g->width, g->height);
        if (!picture) continue;                   // out of memory
        picture->move_to(g->blit.left, g->blit.top);
        sequence::add_graphic(s, picture, f->left, f->top, f->duration);
        const int32_t left = g->blit.left, top = g->blit.top;
        call(g, XIIIGraphicNode::kClearSourceKey);
        g->move_to(0, 0);
        picture->copy(g, 0, 0);
        g->move_to(left, top);
        const auto set_keys = [&] {
            call(g, XIIIGraphicNode::kSetDefaultSourceKey);
            call(picture, XIIIGraphicNode::kSetDefaultSourceKey);
        };
        if (sources_first) set_keys();
        change(f, picture);
        if (!sources_first) set_keys();
    }
    return s;
}
} // namespace
Sequence* copy_colored(ResourceMove*, const Sequence* from, uint32_t color) {
    return copy(from, true, [color](const Frame* f, XIIIGraphicNode* picture) { guest::ptr<ColorMask>(uint32_t(f->id))->paint(color, picture); });
}
Sequence* copy_transparent(ResourceMove*, const Sequence* from) {
    return copy(from, false, [](const Frame* f, XIIIGraphicNode* picture) {
        picture->create_lock();
        picture->pen_color = platform::get_color(255, 0, 255);
        const int32_t left = f->left + picture->blit.left, top = f->top + picture->blit.top;
        for (int32_t y = 0; y < picture->height; ++y) {
            select_pixel_y(picture->canvas, y);
            for (int32_t x = 0; x < picture->width; ++x) {
                const int32_t map_x = left + x;
                if (((map_x >> 1) + top + y) & 1 || !(map_x & 1)) continue;
                select_pixel_x(picture->canvas, x);
                platform::set_pixel_color(picture->canvas, picture->pen_color);
            }
        }
        picture->release_lock();
    });
}
} // namespace hgn::play::resources
