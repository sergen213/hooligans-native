#pragma once
// The map as the opponents know it: which cells are free, and sectors with borders between them. The classes are the ones of the
// simulation (src/logic); here is what only the program does with them: making, loading and saving.
#include "logic/ways.h"
#include "opponents/tools.h"

namespace hgn::opponents {
using logic::KnowledgeMap;
using logic::Sector;
using logic::SectorBorder;
using logic::Sectors;
using logic::Vertex;

constexpr uint32_t kNoSector = 0xff;
inline Sectors* sectors_of(const KnowledgeMap* m) { return static_cast<Sectors*>(m->sectors.get()); }
inline bool is_free(const KnowledgeMap* m, int32_t x, int32_t y) { return m->contains(x, y) && !(m->cell(x, y) & 0x330000); }
int32_t number_of(SectorBorder*);                 // place in the list of borders, looked up once
SectorBorder* border_between(Sector*, const Sector* other);
void middle_of(const Sector*, int32_t* x, int32_t* y, const Sectors*); // of the vertices of its borders

#pragma pack(push, 1)
struct SectorPath : Object {                      // HLSectorPath, only in older levels
    Ptr<int32_t> steps;
    int32_t count;
};
static_assert(sizeof(SectorPath) == 0x10);
#pragma pack(pop)

Vertex* create_vertex();
SectorBorder* create_border();
Sector* create_sector();
Sectors* create_sectors();
SectorPath* create_sector_path();
KnowledgeMap* construct_map(KnowledgeMap*);

// ---- functions of the virtual tables ---------------------------------------------------------------------
void end_sector(Sector*);
void free_sector(Sector*);
void free_sectors(Sectors*);
void free_map(KnowledgeMap*);
bool connect_sectors(Sectors*, Stream*);          // after loading

bool read_left(SectorBorder*, Stream*);
bool write_left(const SectorBorder*, Stream*);
bool read_right(SectorBorder*, Stream*);
bool write_right(const SectorBorder*, Stream*);
bool read_open(SectorBorder*, Stream*);
bool write_open(const SectorBorder*, Stream*);
bool read_border_id(SectorBorder*, Stream*);
bool write_border_id(SectorBorder*, Stream*);
bool read_sector_borders(Sector*, Stream*);
bool write_sector_borders(const Sector*, Stream*);
bool skip_sector_paths(Sector*, Stream*);         // of older levels
bool read_path(SectorPath*, Stream*);
bool write_path(const SectorPath*, Stream*);
bool read_cells(KnowledgeMap*, Stream*);
bool write_cells(const KnowledgeMap*, Stream*);
} // namespace hgn::opponents
