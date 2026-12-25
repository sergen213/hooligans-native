#pragma once
#include "play/world.h"

namespace hgn::play::loading {
void on_populate(MissionFiles*);
void on_populate_loader(MissionFiles*);
bool on_pre_load_source(MissionFiles*);
void on_post_populate(MissionFiles*);
XIIISortedList* create_sound_source(MissionFiles*);
void do_deactivate(MissionFiles*);
void on_free(MissionFiles*);
bool load(MissionFiles*, const char* file);
void load_opponents(MissionFiles*, addr data, uint32_t size);

void set_cells(MissionFiles*, logic::KnowledgeMap*);
int32_t width(const MissionFiles*);               // in tiles
int32_t height(const MissionFiles*);
bool is_free(const MissionFiles*, uint32_t x, uint32_t y); // a cell where a man can stand
void start_place(const MissionFiles*, int32_t player, int32_t* x, int32_t* y);
} // namespace hgn::play::loading
