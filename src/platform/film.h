#pragma once
// Films. The program gives each one a graphic; BeginScreenUpdate puts the picture of the moment into it. Times are in milliseconds.
#include "platform/graphic.h"

namespace hgn::platform {
#pragma pack(push, 1)
struct Film {
    addr unused1[4];                              // the original kept its films in a list
    Ptr<char> name;                               // of the file, complete
    uint32_t player;                              // number of the object that plays it
    uint32_t unused2[3];
    Ptr<Graphic> display;
    uint32_t unused3[3];
    int32_t loops;                                // as told to PlayMovie; a film never starts again by itself
    bool playing;
};
#pragma pack(pop)
static_assert(sizeof(Film) == 0x39);

Film* open_movie(const char* name, int32_t* width, int32_t* height, uint32_t* step); // in the folder for films; step: from one picture to the next
void close_movie(Film*);
bool set_movie_display(Film*, Graphic*);          // of the size of the film
int32_t get_movie_position(Film*);                // -1: error
int32_t set_movie_position(Film*, int32_t);
int32_t get_movie_duration(Film*);
bool playing_movie(Film*);
bool play_movie(Film*, int32_t loops);
bool stop_movie(Film*);                           // and back to the start
bool pause_movie(Film*);
bool resume_movie(Film*);
void update_films();
void close_films();
void forget_movie_display(const Graphic*);        // before it is destroyed; the film runs on
} // namespace hgn::platform
