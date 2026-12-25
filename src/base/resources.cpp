#include "base/resources.h"
#include "base/debug.h"
#include "base/engine.h"
#include "base/stream.h"
#include <algorithm>

namespace hgn::base {
namespace {
constexpr auto kThiscall = port::Convention::Thiscall;
// Variables of the program: the level that is played with its table, and names of files in which the digits change.
constexpr addr kMission = 0x5460ac, kMissionTable = 0x5460a8, kShadowPicture = 0x5467c8;
constexpr addr kCircleName = 0x533010, kGoreName = 0x5330fc, kGoreSorts = 0x5330f8, kShadowName = 0x533604;

// Classes that are not rewritten yet.
constexpr uint32_t kSequenceSize = 0x40, kFrameSetLeft = 65, kFrameSetTop = 66, kSequenceSetPulse = 81, kSpriteSetPart = 226;
constexpr port::Original<addr(addr)> kConstructSequence{"hooligans", 0x4661a0, kThiscall};
constexpr port::Original<XIIINode*(addr sequence, const char* file, int32_t repeats)> kAddFrameFile{"hooligans", 0x466a00, kThiscall};
constexpr port::Original<XIIINode*(addr sequence, const char* file, int32_t left, int32_t top, int32_t, int32_t)> kAddFrameFileAt{"hooligans", 0x466980, kThiscall};
constexpr port::Original<XIIINode*(addr sequence, int32_t w, int32_t h, int32_t)> kAddEmptyFrame{"hooligans", 0x4668a0, kThiscall};
constexpr port::Original<addr(const XIIIObject* sequences, int32_t direction, int32_t color)> kAnimation{"hooligans", 0x441160, kThiscall}, kAnimationPart{"hooligans", 0x4411b0, kThiscall};
constexpr port::Original<void(XIIIObject* owner, int32_t, int32_t)> kSequenceEnds{"hooligans", 0x4410a0, kThiscall};
constexpr port::Original<void(addr gauge, uint32_t value)> kSetGauge{"hooligans", 0x46d370, kThiscall};
struct Gauge { static constexpr uint32_t kMaximum = 0x78, kValue = 0x80; }; // members of XIIIGauge
struct Mission { static constexpr uint32_t kCircles = 0xa4; };              // of HGLevel

addr mission() { return guest::ref<addr>(kProgram.at(kMission)); }
const SelectionResource* circles() { return guest::ptr<SelectionResource>(guest::ref<addr>(mission() + Mission::kCircles)); }
char* name_at(addr at) { return guest::ptr<char>(kProgram.at(at)); }
char digit(int32_t n) { return char('0' + n % 10); }
void* memory(uint32_t size) { return guest::ptr(allocate(size)); }
template <class T> T* create_list(const Library& library, addr table) {
    auto* const list = static_cast<T*>(memory(sizeof(T)));
    if (!list) return nullptr;
    construct_sorted_list(library, list);
    list->table = library.at(table);
    list->size = 0;
    return list;
}
template <class T> T* create_objects(const Library& library, addr table) {
    auto* const objects = static_cast<T*>(memory(sizeof(T)));
    if (!objects) return nullptr;
    construct_objects(library, objects, true);
    objects->table = library.at(table);
    return objects;
}
FileResource* create_file_resource(const Library& library, addr table) {
    auto* const node = static_cast<FileResource*>(memory(sizeof(FileResource)));
    if (!node) return nullptr;
    construct_xiii_node(library, node);
    node->table = library.at(table);
    return node;
}
template <class T> T* create_plain(const Library& library, addr table) {
    auto* const object = static_cast<T*>(memory(sizeof(T)));
    if (!object) return nullptr;
    construct_xiii_object(library, object);
    object->table = library.at(table);
    return object;
}
void store(XIIIObjects* objects, int32_t index, addr object) { if (index >= 0 && index < objects->array.count) objects->items()[index].value = object; }
} // namespace

// ---- circles -------------------------------------------------------------------------------------------
void SelectionResource::load(int32_t color_count, int32_t size_count, int32_t step_count) {
    steps = step_count;
    colors = color_count;
    sizes = size_count;
    array.reserve(step_count * size_count * color_count, 4);
    char* const name = name_at(kCircleName);
    int32_t index = 0;
    for (int32_t size = 0; size < sizes; ++size) {
        name[7] = digit(size);
        for (int32_t color = 0; color < colors; ++color) {
            name[6] = digit(color);
            for (int32_t step = 0; step < steps; ++step) {
                name[5] = digit(step);
                name[4] = digit(step / 10);
                addr sequence = allocate(kSequenceSize);
                if (sequence) sequence = kConstructSequence(sequence);
                if (sequence) {
                    port::virtual_call<void>(guest::ptr(sequence), kSequenceSetPulse, 24);
                    XIIINode* const frame = kAddFrameFile(sequence, name, 1);
                    if (XIIIGraphicNode* const picture = frame ? guest::ptr<XIIIGraphicNode>(frame->data) : nullptr) {
                        port::virtual_call<void>(picture, XIIIGraphicNode::kSetDefaultSourceKey);
                        port::virtual_call<void>(frame, kFrameSetLeft, -(picture->width / 2));
                        port::virtual_call<void>(frame, kFrameSetTop, -(picture->height / 2));
                    }
                }
                store(this, index++, sequence);
            }
        }
    }
}
addr SelectionResource::circle(int32_t color, int32_t size, float health) const {
    const int32_t step = !(health < 1.0f) ? steps - 1 : health > 0.0f ? int32_t(steps * double(health)) : 0;
    return items()[(size * colors + color) * steps + step].value;
}
void SelectionMark::show() {
    port::virtual_call<void>(this, kSelectSequence, circles()->circle(1, 0, health));
    start_animation();
}
void SelectionMark::Own::do_populate(SelectionMark* mark) { mark->show(); }
namespace {
float health_of(const Thing* thing) { return guest::ref<float>(guest::ref<addr>(guest::to_guest(thing) + 0x36) + 0x19); } // the values of a thing lie in an object of their own
} // namespace
void SelectionMark::Own::on_select_frame(SelectionMark* mark) {
    const float now = health_of(mark->thing.get());
    if (!(now < mark->health) && !(now > mark->health)) return;
    mark->health = now;
    mark->show();
}

// ---- blood ---------------------------------------------------------------------------------------------
void GoreResourceSet::load() {
    XIIIGraphicList* const graphics = guest::ptr<XIIILevel>(mission())->graphics.get();
    array.reserve(sorts * 10, 4);
    char* const name = name_at(kGoreName);
    for (int32_t sort = 0; sort < sorts; ++sort) {
        name[6] = name_at(kGoreSorts)[sort];
        for (int32_t step = 0; step < 10; ++step) {
            name[4] = digit(step / 10);
            name[5] = digit(step);
            XIIIGraphicNode* const graphic = graphics->add_file(name);
            graphic->load_alpha();
            GoreResource* const stain = create_gore_resource(kProgram);
            if (stain) stain->graphic.value = guest::to_guest(graphic);
            store(this, sort * 10 + step, guest::to_guest(stain));
        }
    }
}
XIIIGraphicNode* GoreResourceSet::stain(int32_t sort, float part) const {
    if (sort < 1 || sort > sorts) return nullptr;
    part = part < 0.0f ? 0.0f : part > 1.0f ? 1.0f : part;
    return static_cast<GoreResource*>(items()[(sort - 1) * 10 + int32_t(part * 9.0)].get())->graphic.get();
}
// The original also ends the lock of each element, as if it were a picture and not a GoreResource: it reads behind the end of the object.
void GoreResourceSet::Own::do_deactivate(GoreResourceSet* set) { set->array.reserve(0, 4); }

// ---- things --------------------------------------------------------------------------------------------
addr ThingResource::animation(int32_t index, int32_t direction, int32_t color) const {
    const XIIIObject* const sequences = at(index);
    if (!sequences) return 0;
    if (!parts) return kAnimation(sequences, direction, color);
    const addr found = kAnimationPart(sequences, direction, color);
    return found ? found : kAnimationPart(items()[0].get(), direction, color);
}
int32_t ThingResource::frames_of(int32_t index) const {
    const XIIIObject* const sequences = at(index);
    return sequences ? guest::ref<int32_t>(guest::to_guest(sequences) + 0x24) : 0;
}
int32_t ThingResource::part_count() const {
    if (!parts) return 1;
    const XIIIObject* const sequences = items()[0].get();
    return sequences ? guest::ref<int32_t>(guest::to_guest(sequences) + 0x2a) : 0;
}

// ---- cache ---------------------------------------------------------------------------------------------
void CachedSequence::use() {
    users = users <= 0 ? 1 : users + 1;
    auto* const cache = static_cast<SequenceCache*>(list.get());
    if (cache->last.get() != this) {
        if (cache->first_used.get() == this) cache->first_used.value = next.value;
        port::virtual_call<void>(this, kMoveAfter, cache->last.get());
    }
    if (!cache->first_used) cache->first_used.value = guest::to_guest(this);
}
void CachedSequence::release() {
    if (users <= 0) return debug("(RES) Cached sequence dereferenced more than referenced\n");
    if (--users) return;
    users = -1234;
    auto* const cache = static_cast<SequenceCache*>(list.get());
    if (cache->first_used.get() == this) cache->first_used.value = next.value;
    else if (cache->first_used) port::virtual_call<void>(this, kMoveBefore, cache->first_used.get());
}
void CachedSequence::Own::do_deactivate(CachedSequence* sequence) { kSequenceEnds(sequence->owner.get(), sequence->owner_argument1, sequence->owner_argument2); }
CachedSequence* SequenceCache::add(XIIIList* source) {
    auto* const node = static_cast<CachedSequence*>(memory(sizeof(CachedSequence)));
    if (node) {
        construct_xiii_node(kProgram, node);
        node->table = kProgram.at(kProgram.cached_sequence);
        node->source.value = guest::to_guest(source);
        node->users = node->owner_argument1 = node->owner_argument2 = 0;
        node->owner.value = 0;
    }
    append(node);
    node_bytes += 64 + 56 * source->count;
    return node;
}
XIIIGraphicNode* SequenceCache::add_graphic(int32_t w, int32_t h) {
    XIIIGraphicNode* const node = graphics->add_empty(w, h);
    if (!node) return nullptr;
    if (!node->data) { destroy_object(node); return nullptr; }
    pixel_bytes += w * h * 2;
    return node;
}

// ---- files of a level ----------------------------------------------------------------------------------
namespace {
void add_size(XIIIList* list, int32_t size) { port::virtual_call<void>(list, FileResources::kXIIIListSlots, static_cast<FileResources*>(list)->size + size); }
int32_t per_cent(addr gauge) { return int32_t(guest::ref<uint32_t>(gauge + Gauge::kValue) * 100) / guest::ref<int32_t>(gauge + Gauge::kMaximum); }
} // namespace
bool FileResource::Own::load_graphic(FileResource* resource, XIIIStream*) {
    XIIILevel* const level = the_engine()->level.get();
    XIIIGraphicNode* const graphic = level->graphics->add_file(resource->name.get());
    const addr gauge = level->loader_gauge.value;
    resource->set_data(guest::to_guest(graphic));
    if (!graphic->blit.keys.source.mode) port::virtual_call<void>(graphic, XIIIGraphicNode::kSetDefaultSourceKey);
    if (gauge) {
        const int32_t before = per_cent(gauge);
        kSetGauge(gauge, guest::ref<uint32_t>(gauge + Gauge::kValue) + 2 * uint32_t(graphic->width * graphic->height));
        if (uint32_t(per_cent(gauge)) > uint32_t(before)) the_engine()->timer(); // shows it
    }
    if (resource->list) add_size(resource->list.get(), graphic->width * graphic->height);
    return true;
}
bool FileResource::Own::load_sound(FileResource* resource, XIIIStream*) {
    auto* const sound = static_cast<XIIIMediaNode*>(the_engine()->level->sounds->add_loaded(resource->name.get()));
    if (!sound) {
        debug("(RES)Couldn't load sound {} from resource\n", resource->name ? resource->name.get() : "(null)");
        return true;
    }
    resource->set_data(guest::to_guest(sound));
    if (const addr gauge = the_engine()->level->loader_gauge.value) {
        kSetGauge(gauge, guest::ref<uint32_t>(gauge + Gauge::kValue) + 2 * uint32_t(sound->size()));
        the_engine()->timer();
    }
    if (resource->list) add_size(resource->list.get(), sound->size());
    return true;
}
void FileResources::need(XIIINode* loaded, int32_t loaded_size) {
    XIIINode* const node = XIIISortedList::Own::add_named(this, loaded->name.get());
    node->set_data(guest::to_guest(loaded));
    size += loaded_size;
    node->set_id(node->id + 1);
}
void FileResources::need_graphic(XIIIGraphicNode* graphic) {
    if (XIIINode* const known = find_name(graphic->name.get())) known->set_id(known->id + 1);
    else need(graphic, graphic->width + graphic->height); // a mistake of the original: not the number of pixels
}
void FileResources::need_sound(XIIIMediaNode* sound) {
    if (XIIINode* const known = find_name(sound->name.get())) known->set_id(known->id + 1);
    else need(sound, sound->size());
}
XIIINode* FileResources::drop(const XIIINode* loaded) {
    XIIINode* const known = find_name(loaded->name.get());
    if (known && known->id) known->set_id(known->id - 1);
    return known;
}
void FileResources::drop_graphic(const XIIINode* graphic) { drop(graphic); }
void FileResources::drop_sound(const XIIINode* sound) { if (drop(sound)) debug("Sound {} dereferenced\n", sound->name.get()); }
bool FileResources::Own::load_size(FileResources*, XIIIStream* stream) {
    port::Temporary<int32_t> unused;
    return stream->read_integer(&*unused);
}
bool FileResources::Own::save_size(FileResources* resources, XIIIStream* stream) { return stream->write_integer(resources->size); }

// ---- sprites -------------------------------------------------------------------------------------------
bool ColorMask::Own::load(ColorMask* mask, XIIIStream* stream) {
    port::Temporary<int32_t> bytes;
    if (!stream->read_integer(&*bytes)) return false;
    mask->runs.value = allocate(uint32_t(*bytes));
    return stream->read(mask->runs.get(), uint32_t(*bytes));
}
bool ColorMask::Own::save(ColorMask* mask, XIIIStream* stream) {
    const uint8_t* const runs = mask->runs.get();
    int32_t bytes = 2;
    while (runs[bytes - 2] || runs[bytes - 1]) ++bytes;
    return stream->write_integer(bytes) && stream->write(runs, uint32_t(bytes));
}
void ColorMask::paint(uint32_t color, XIIIGraphicNode* graphic) const {
    const int32_t width = graphic->width;
    int32_t x = 0, y = 0;
    graphic->create_lock();
    const int32_t red = int32_t(platform::get_red(color)), green = int32_t(platform::get_green(color)), blue = int32_t(platform::get_blue(color));
    bool inside = false;
    for (const uint8_t* run = runs.get(); run[0] || run[1]; ++run, inside = !inside) {
        if (!inside) {
            x += *run % width;
            if (x >= width) { ++y; x -= width; }
            y += *run / width;
            continue;
        }
        platform::select_pixel_at(graphic->canvas, x, y);
        for (int32_t left = *run; left > 0; --left) {
            const uint32_t old = platform::get_pixel_color(graphic->canvas);
            const int32_t r = int32_t(platform::get_red(old)), g = int32_t(platform::get_green(old)), b = int32_t(platform::get_blue(old));
            const int32_t gray = (r + g + b) / 3;  // the picture keeps its light and shadow
            graphic->pen_color = platform::get_color(uint32_t(gray * red >> 8), uint32_t(gray * green >> 8), uint32_t(gray * blue >> 8));
            platform::set_pixel_color(graphic->canvas, graphic->pen_color);
            if (++x < width) platform::move_pixel_x(graphic->canvas, 1);
            else platform::select_pixel_at(graphic->canvas, x = 0, ++y);
        }
    }
    graphic->release_lock();
}
void Shadow::Own::do_populate(Shadow* shadow) {
    char* const name = name_at(kShadowName);
    name[7] = digit(shadow->number);
    name[6] = digit(shadow->number / 10);
    const addr sequence = shadow->add_sequence(24, -1);
    const addr picture = kAddFrameFileAt(sequence, name, 0, 0, -1, 0)->data;
    guest::ref<addr>(kProgram.at(kShadowPicture)) = picture;
    guest::ptr<XIIIGraphicNode>(picture)->load_alpha();
    guest::ptr<XIIIGraphicNode>(picture)->move_to(-10, -7);
    port::virtual_call<void>(shadow, kSelectSequence, sequence);
    port::virtual_call<void>(shadow, kSpriteSetPart, 1);
}
void ScrollField::Own::do_populate(ScrollField* field) {
    port::virtual_call<void>(field, kSpriteSetPart, 1);
    const addr sequence = field->add_sequence(24, -1);
    field->frame_without_picture.value = guest::to_guest(kAddEmptyFrame(sequence, 1, 1, 1));
    field->append(guest::ptr<XIIINode>(sequence));
    port::virtual_call<void>(field, kSelectSequence, sequence);
}
void ScrollField::set_size(int32_t w, int32_t h) { port::virtual_call<void>(guest::ptr(frame_without_picture->data), XIIIGraphicNode::kSetSize, w, h); }
namespace {
void tell_mission_table(uint32_t slot, int32_t direction) { port::virtual_call<void>(guest::ptr(guest::ref<addr>(kProgram.at(kMissionTable))), slot, direction); }
} // namespace
bool ScrollField::Own::on_mouse_enter(ScrollField* field, addr) {
    if (is_used) tell_mission_table(159, field->direction);
    return false;
}
bool ScrollField::Own::on_mouse_leave(ScrollField* field, addr) { tell_mission_table(160, field->direction); return false; }

// ---- making them ---------------------------------------------------------------------------------------
SelectionResource* create_selection_resource(const Library& library) { return create_objects<SelectionResource>(library, 0x4eef1c); }
GoreResourceSet* create_gore_resource_set(const Library& library) {
    auto* const set = create_objects<GoreResourceSet>(library, 0x4eed6c);
    if (set) set->sorts = 2;
    return set;
}
ThingResource* create_thing_resource(const Library& library) {
    auto* const r = create_objects<ThingResource>(library, 0x4f2644);
    if (!r) return nullptr;
    r->min_x = r->min_y = INT32_MAX;
    r->max_x = r->max_y = INT32_MIN;
    r->type = r->kind = r->color_mode = 0;
    r->name.value = 0;
    r->parts = false;
    return r;
}
GoreResource* create_gore_resource(const Library& library) {
    auto* const resource = create_plain<GoreResource>(library, 0x4f216c);
    if (resource) resource->graphic.value = 0;
    return resource;
}
ColorMask* create_color_mask(const Library& library) {
    auto* const mask = create_plain<ColorMask>(library, 0x4f283c);
    if (mask) mask->runs.value = 0;
    return mask;
}
FileResource* create_graphic_file_resource(const Library& library) { return create_file_resource(library, 0x4efde4); }
FileResource* create_sound_file_resource(const Library& library) { return create_file_resource(library, 0x4efecc); }
FileResources* create_graphic_file_resources(const Library& library) { return create_list<FileResources>(library, 0x4efca4); }
FileResources* create_sound_file_resources(const Library& library) { return create_list<FileResources>(library, 0x4efb64); }
namespace {
void construct_sprite(const Library& library, XIIISprite* sprite, addr table) {
    port::Original<void(XIIISprite*)>{library.module, 0x460fc0, kThiscall}(sprite);
    sprite->table = library.at(table);
}
} // namespace
SelectionMark* construct_selection_mark(const Library& library, SelectionMark* mark, Thing* thing) {
    construct_sprite(library, mark, 0x4f21fc);
    mark->thing.value = guest::to_guest(thing);
    mark->health = health_of(thing);
    return mark;
}
ScrollField* construct_scroll_field(const Library& library, ScrollField* field) {
    construct_sprite(library, field, 0x4f28e4);
    field->direction = -1;
    return field;
}
} // namespace hgn::base
