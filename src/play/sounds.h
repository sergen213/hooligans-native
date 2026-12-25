#pragma once
// Sounds of a mission. They have a place on the map: what is far from the middle of the screen is quieter and comes from one side.
#include "base/list.h"
#include "ui/media.h"
#include "ui/sprite.h"

namespace hgn::base { struct ThingResource; }
namespace hgn::play {
using namespace hgn::ui;
struct Thing;
#pragma pack(push, 1)
struct Sound2D : XIIIMediaNode {                  // HG2DSoundNode
    static constexpr std::string_view kType = ".?AVHG2DSoundNode@@";
    int32_t x, y;                                 // pixels of the map
    float volume;
    int32_t copies;                               // that play at the same time
    Ptr<Sound2D> original;                        // of a copy

    void play_at(int32_t x, int32_t y, float volume, XIIINode* receiver);
    void move(int32_t x, int32_t y);
    void change_volume(float);
    void update(int32_t ear_x, int32_t ear_y);    // sets the loudness and the side
};
static_assert(sizeof(Sound2D) == 0x4c);
struct SoundController : XIIISortedList {         // HG2DSoundController
    int32_t ear_x, ear_y;                         // the middle of the screen
};
static_assert(sizeof(SoundController) == 0x40);

struct SpeechNode : Sequence {                    // HGSpeechNode: what a unit is saying
    int32_t group, owner;                         // its leader and player: only one man of a group speaks about the same thing
    Ptr<Thing> thing;
    int32_t what;
    Ptr<XIIIMediaNode> sound;
};
static_assert(sizeof(SpeechNode) == 0x54);
struct Speech : XIIISprite {                      // HGSpeechController
    static constexpr int32_t kRandoms = 101;
    int32_t next;
    float randoms[kRandoms];                      // 0 to 1; drawn at the start, because sounds must not change the random numbers of a mission
};
static_assert(sizeof(Speech) == 0x254);
struct ChantNode : Sequence {                     // HGChantNode: people of one kind and one player who sing together
    static constexpr std::string_view kType = ".?AVHGChantNode@@";
    Ptr<base::List> singers;                      // data nodes with things
    float x, y, volume;                           // the middle of them
    Ptr<ThingResource> kind;

    Sound2D* sound() const { return guest::ptr<Sound2D>(data); }
};
static_assert(sizeof(ChantNode) == 0x54);
struct Chants : XIIISprite {                      // HGChantController
    int32_t position;                             // where the sound of a new chant begins
    bool all_ended;                               // begin again with the next picture
};
static_assert(sizeof(Chants) == 0xc1);
struct FightCrowd : Sequence {                    // HGFightCrowd: people who fight at one place
    static constexpr int32_t kActions = 32;
    int32_t x, y;                                 // the middle, in cells
    Ptr<base::List> people;                       // data nodes with things
    int32_t noise;                                // gets less from one picture to the next; the sound ends at 0
    Ptr<Sound2D> sounds[kActions];                // the last one for each action

    Sound2D* loop() const { return guest::ptr<Sound2D>(data); }
};
static_assert(sizeof(FightCrowd) == 0xd0);
#pragma pack(pop)

namespace sounds {
SoundController* controller();
Speech* speech();
Chants* chants();
XIIISprite* crowds();

// ---- HG2DSoundNode and its list
Sound2D* create(XIIIList*);
void update_volume(Sound2D*, float of_level);     // after the player has changed the volume; the parameter is not used
bool do_play(Sound2D*);
void do_check(Sound2D*);
void on_stop(Sound2D*);
void set_ear(SoundController*, int32_t x, int32_t y);
XIIIMediaNode* add_copy(SoundController*, XIIIMediaNode*); // to play a sound that plays already
void check(SoundController*);                     // copies that have come to their end go away

// ---- speech
enum What : int32_t { kSelected = 1, kMoves, kFights, kThrows, kDies, kTakesDope, kSpecial, kEnters, kFlees, kLoots };
void on_populate_speech(Speech*);
void say(Speech*, Thing*, int32_t what);
bool speak(SpeechNode*);
void on_speech_ends(Speech*, XIIIMediaNode*);

// ---- chants
void on_populate_chants(Chants*);
void begin_chant(Chants*, Thing*);
void end_chant(Chants*, Thing*);
void on_chant_ends(Chants*, XIIIMediaNode*);
void on_select_frame_chants(Chants*);
void on_free_chant(ChantNode*);

// ---- fights
void on_populate_crowds(XIIISprite*);
FightCrowd* construct_crowd(FightCrowd*);
void on_free_crowd(FightCrowd*);
void join(FightCrowd*, Thing*);
bool step_crowd(FightCrowd*);                     // false: nobody fights any more
void move_crowd_sound(FightCrowd*);
void add_fight(XIIISprite* crowds, Thing*, int32_t action);
void on_select_frame_crowds(XIIISprite*);
} // namespace sounds
} // namespace hgn::play
