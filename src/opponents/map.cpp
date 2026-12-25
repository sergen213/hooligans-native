#include "opponents/map.h"

namespace hgn::opponents {
namespace {
Sectors* loading() { return variable<Ptr<Sectors>>(original::kSectors).get(); }

// A value behind a name such as "pas:", which levels of early versions do not have.
template <class Read> bool read_after(Stream* s, const char* name, Read read) {
    constexpr uint32_t kLookedAt = 20, kNameEnd = 8; // a text begins with its length
    const port::Temporary<std::array<char, 272>> found;
    const int32_t before = s->tell();
    s->read_chars(found->data(), kLookedAt);
    const bool here = std::strncmp(found->data() + 4, name, 4) == 0;
    s->seek(here ? before + int32_t(kNameEnd) : before);
    if (here) read();
    return true;
}
void write_name(Stream* s, const char* name) {
    base::Text text;
    text.construct();
    text.assign(name);
    s->write_text(text);
    text.clear();
}
template <class T> T* create_object(addr table) {
    T* const o = allocate<T>();
    base::construct_xiii_object(base::kProgram, o);
    begin(o, table);
    return o;
}
bool read_sector(Stream* s, Ptr<Sector>& place) {
    if (!loading()) return false;
    const port::Temporary<int32_t> number;
    if (!s->read_integer(&*number)) return false;
    set(place, loading()->sector(*number));
    return true;
}
bool write_sector(Stream* s, const Sector* sector) { return loading() && s->write_integer(sector ? sector->id : uint32_t(-1)); }
} // namespace

Vertex* create_vertex() { return create_object<Vertex>(0x4fc5ec); }
SectorBorder* create_border() {
    auto* const b = create_object<SectorBorder>(0x4fc69c);
    b->a = b->b = -1;
    b->left = b->right = {};
    for (const uint8_t who : {SectorBorder::kDrive, SectorBorder::kWalk, SectorBorder::kThrow, SectorBorder::kShoot}) b->set_open(who, true);
    b->id = -1;
    return b;
}
int32_t number_of(SectorBorder* b) {
    if (b->id == -1) b->id = loading()->index_of(b);
    return b->id;
}
bool read_left(SectorBorder* b, Stream* s) { return read_sector(s, b->left); }
bool write_left(const SectorBorder* b, Stream* s) { return write_sector(s, b->left.get()); }
bool read_right(SectorBorder* b, Stream* s) { return read_sector(s, b->right); }
bool write_right(const SectorBorder* b, Stream* s) { return write_sector(s, b->right.get()); }
bool read_open(SectorBorder* b, Stream* s) { return loading() && read_after(s, "pas:", [&] { s->read_unsigned_byte(&b->open); }); }
bool write_open(const SectorBorder* b, Stream* s) {
    if (!loading()) return false;
    write_name(s, "pas:");
    s->write_byte(b->open);
    return true;
}
bool read_border_id(SectorBorder* b, Stream* s) { return loading() && read_after(s, "fid:", [&] { s->read_integer(&b->id); }); }
bool write_border_id(SectorBorder* b, Stream* s) {
    if (!loading()) return false;
    number_of(b);
    write_name(s, "fid:");
    s->write_integer(uint32_t(b->id));
    return true;
}

Sector* create_sector() {
    auto* const s = create_object<Sector>(0x4fc7ac);
    s->things.destroy = s->things.compare_key = 0;
    s->things.data = {};
    s->things.capacity = s->things.count = 0;
    s->things.compare = original::at(original::kCompareNumbers);
    s->things.step = 16;
    s->borders = {};
    s->id = 0xff;
    return s;
}
void end_sector(Sector* s) {
    s->things.clear();
    base::destruct_object(base::kProgram, s);
}
void free_sector(Sector* s) { s->borders->clear(); } // a fault of the original: the list itself is forgotten
SectorBorder* border_between(Sector* from, const Sector* other) {
    SectorBorder* b;
    for (int32_t i = 0; (b = from->border(i)); ++i) {
        const Sector* const neighbour = b->left.get() == from ? b->right.get() : b->left.get();
        if (neighbour && neighbour == other) return b;
    }
    return nullptr;
}
bool read_sector_borders(Sector* to, Stream* s) {
    const port::Temporary<int32_t> count, number;
    if (!s->read_integer(&*count)) return false;
    to->borders = {};
    if (*count == -1) return true;
    set(to->borders, base::construct_list(base::kProgram, allocate<base::List>()));
    for (int32_t i = 0; i < *count; ++i) {
        if (!s->read_integer(&*number)) return false;
        base::DataNode* const n = base::construct_data_node(base::kProgram, allocate<base::DataNode>());
        port::virtual_call<void>(n, 8, *number);
        to->borders->append(n);
    }
    return true;
}
bool write_sector_borders(const Sector* from, Stream* s) {
    if (!from->borders) return s->write_integer(uint32_t(-1));
    const int32_t count = from->borders->count;
    if (!s->write_integer(uint32_t(count))) return false;
    const base::Node* n = from->borders->first.get();
    for (int32_t i = 0; i < count; ++i, n = n->next.get()) {
        const auto* const b = guest::ptr<SectorBorder>(static_cast<const base::DataNode*>(n)->data);
        if (!s->write_integer(uint32_t(variable<Ptr<Sectors>>(original::kSectorsForPaths)->index_of(b)))) return false;
    }
    return true;
}
bool skip_sector_paths(Sector*, Stream* s) {
    const port::Temporary<Ptr<char>> name;
    const int32_t before = s->tell();
    const uint32_t version = s->version;
    s->read_header();
    s->read_text(&*name);
    s->set_version(version);
    s->seek(before);
    if (*name && std::strncmp(name->get(), "XIIIObjects", 11) == 0) base::destroy_object(base::load_object(base::kProgram, s, nullptr));
    return true;                                  // the original does not give the name back
}

Sectors* create_sectors() {
    auto* const m = create_object<Sectors>(0x4fc884);
    set(m->sectors, create_objects<Sector>(true));
    set(m->borders, create_objects<SectorBorder>(true));
    set(m->vertices, create_objects<Vertex>(true));
    set(variable<Ptr<Sectors>>(original::kSectors), m);
    set(variable<Ptr<Sectors>>(original::kSectorsForPaths), m);
    return m;
}
void free_sectors(Sectors* m) {
    base::destroy_object(m->sectors.get());
    base::destroy_object(m->borders.get());
    base::destroy_object(m->vertices.get());
}
bool connect_sectors(Sectors* m, Stream*) {
    for (int32_t i = 0; i < m->sectors->size(); ++i) {
        Sector* const s = (*m->sectors)[i];
        if (!s) continue;
        for (int32_t n = 0; n < m->borders->size(); ++n) if (SectorBorder* const b = (*m->borders)[n]) s->connect(n, b);
    }
    base::debug("\nHLSectors::OnLoadFrom -> {} sectors, {} borders, {} vertice", m->sectors->size(), m->borders->size(), m->vertices->size());
    return true;
}

SectorPath* create_sector_path() {
    auto* const p = create_object<SectorPath>(0x4fc944);
    p->steps = {};
    p->count = 0;
    return p;
}
bool read_path(SectorPath* p, Stream* s) {
    s->read_integer(&p->count);
    set(p->steps, allocate<int32_t>(uint32_t(p->count) * 4));
    for (int32_t i = 0; i < p->count; ++i) s->read_integer(p->steps.get() + i);
    return true;
}
bool write_path(const SectorPath* p, Stream* s) {
    s->write_integer(uint32_t(p->count));
    for (int32_t i = 0; i < p->count; ++i) s->write_integer(uint32_t(p->steps.get()[i]));
    return true;
}

KnowledgeMap* construct_map(KnowledgeMap* m) {
    base::construct_xiii_object(base::kProgram, m);
    begin(m, 0x4fc9d4);
    m->cells = {};
    m->width = m->height = 0;
    set<Object>(m->sectors, create_sectors());
    return m;
}
void free_map(KnowledgeMap* m) {
    if (m->cells) guest::free(m->cells.value);
    base::destroy_object(m->sectors.get());
}
bool read_cells(KnowledgeMap* m, Stream* s) {
    if (!s->read_integer(&m->width) || !s->read_integer(&m->height)) return false;
    const auto count = uint32_t(m->width * m->height);
    set(m->cells, allocate<uint32_t>(count * 4));
    if (!m->cells) return false;
    return int32_t(count) < 1 || s->read(m->cells.get(), count * 4);
}
bool write_cells(const KnowledgeMap* m, Stream* s) {
    if (!s->write_integer(uint32_t(m->width)) || !s->write_integer(uint32_t(m->height))) return false;
    const int32_t count = m->height * m->width;
    return count < 1 || s->write(m->cells.get(), uint32_t(count) * 4);
}

void middle_of(const Sector* sector, int32_t* x, int32_t* y, const Sectors* m) {
    *x = *y = 0;
    int32_t count = 0;
    const SectorBorder* b;
    for (int32_t i = 0; (b = sector->border(i)); ++i) {
        for (const int32_t end : {b->a, b->b}) {
            const Vertex* const v = m->vertex(end);
            *x += v->x;
            *y += v->y;
        }
        count += 2;
    }
    if (!count) return;                           // the original stops with a division by zero
    *x /= count;
    *y /= count;
}
} // namespace hgn::opponents
