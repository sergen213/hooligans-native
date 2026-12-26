#pragma once
// The lesson in the first mission. HGTutorial shows a text and plays a voice for each step. It hears about everything the player does,
// says whether he may do that yet, and goes on when a condition of the step is fulfilled.
#include "base/media.h"
#include "play/world.h"
#include "ui/calls.h"

namespace hgn::screens::tutorial {
using namespace hgn::ui;
using play::Thing;

// What the tutorial hears about. Each has a virtual function of the conditions, which take notice, and one of the steps, which say whether it is allowed.
enum Event : uint32_t {
    kBegin, kFrame, kEnterOrLeave, kArrive, kStartMove, kScroll, kEvent6, kEvent7, kKey, kOrder, kWalk, kEvent11, kSelect, kSelectBox, kEvent14, kBuy, kEvent16, kRecruit, kClickHouse, kLeaveHouse, kEvent20, kEvent21,
    kEvents
};
// Permissions, one for each event, and more for some kinds of order. kFrame is that of the warnings.
enum Permission : uint32_t { kPlainOrder = kOrder, kFirstOrder = kEvents, kBreakOrder = kFirstOrder, kThrowOrder, kLootOrder, kChantOrder, kEnterOrder, kAssignOrder, kTurretOrder, kPermissions };

#pragma pack(push, 1)
struct Condition : XIIINode {                     // HGTCondition
    enum Slot : uint32_t { kTell = kXIIINodeSlots };
    bool fulfilled;
};
static_assert(sizeof(Condition) == 0x29);
struct UnitsSelected : Condition { bool selected; };
struct QueueLooted : Condition { int32_t shops; };
struct Wait : Condition { int32_t start, frames; };         // start -1: not yet known
struct Idle : Condition { int32_t start, frames; bool active; }; // active: the player did something
static_assert(sizeof(UnitsSelected) == 0x2a && sizeof(QueueLooted) == 0x2d && sizeof(Wait) == 0x31 && sizeof(Idle) == 0x32);

struct Step : XIIIList {                          // HGTStep; a list of conditions
    enum Slot : uint32_t { kNextStep = kXIIIListSlots, kEndsText, kEndsVoice, kIsWarning, kMay };
    Ptr<Condition> current;
    Ptr<const char> text, voice;                  // voice: a file; null: none
    uint8_t unused;
};
static_assert(sizeof(Step) == 0x41);
struct CheckObey : Step {                         // HGT1SCheckObey: warns a player who does something else
    bool begins;                                  // the original never sets it to true
    int32_t start, now;                           // in frames
    int32_t warnings;
};
static_assert(sizeof(CheckObey) == 0x4e);

struct Tutorial : XIIISprite {                    // HGTutorial
    Ptr<XIIIList> steps;                          // null: over
    int32_t level;
    Ptr<Step> first, idle;
    Ptr<Step> current, next;
    Ptr<Step> created;
    Ptr<Step> shown, warning, voice_only;         // that have put the present text or voice there
    addr text_box;
    Ptr<XIIIMediaNode> voice;
    bool allowed;
};
static_assert(offsetof(Tutorial, shown) == 0xd8 && offsetof(Tutorial, voice) == 0xe8 && sizeof(Tutorial) == 0xed);
#pragma pack(pop)

inline bool shows_hint = false;                   // ours: with a warning, that F8 ends the tutorial
inline bool& may(uint32_t permission) { return guest::ref<bool>(kProgram.at(0x530dfc) + permission * 4); }

// ---- conditions
template <uint32_t E, class... A> void on_wrong_input(Condition* c, A...) { c->fulfilled = !may(E); }
void on_wrong_order(Condition*, int32_t kind, Thing* target, int32_t, bool run);
void on_select_units(UnitsSelected*, Thing*, uint32_t buttons);
void check_selection(UnitsSelected*, int32_t frame);
void on_units_walk(Condition*, int32_t x, int32_t y, uint32_t flags);
void on_object_falls(Condition*, Thing*, const logic::MoveStep*);
void on_loot_shop(Condition*, Thing*, const logic::MoveStep*);
void on_loot_shops(QueueLooted*, Thing*, const logic::MoveStep*);
void check_shops(QueueLooted*, int32_t frame);
void on_enter_pub(Condition*, Thing*, Thing* building, bool entered);
void on_leave_pub(Condition*, Thing*, Thing* building, bool entered);
void on_click_pub(Condition*, Thing* building);
void on_buy(Condition*, Thing*, int32_t);
void on_recruit(Condition*, Thing* building, int32_t);
void on_assign(Condition*, int32_t kind, Thing* target, int32_t, bool run);
void on_assign_to_second(Condition*, int32_t kind, Thing* target, int32_t, bool run);
template <int32_t Kind> void on_order(Condition* c, int32_t kind, Thing*, int32_t, bool) { if (kind == Kind) c->fulfilled = true; }
void on_leader_arrives(Condition*, Thing*);
void check_second_leader(Condition*, int32_t frame);
void on_run(Condition*, int32_t x, int32_t y, uint32_t flags);
void on_run_order(Condition*, int32_t kind, Thing* target, int32_t, bool run);
void check_wait(Wait*, int32_t frame);
void check_idle(Idle*, int32_t frame);
template <class... A> void on_activity(Idle* c, A...) { c->active = true; }

// ---- steps
Step* construct_step(Step*, const char* text, const char* voice);
void add_condition(Step*, Condition*);
bool is_fulfilled(Step*);
bool has_conditions(Step*);
const char* text(Step*);
XIIIMediaNode* load_voice(Step*);
template <uint32_t P, class... A> bool may_do(Step*, A...) { return may(P); }
bool may_order(Step*, int32_t kind, Thing* target, int32_t, bool run);
bool on_obey_frame(CheckObey*, int32_t frame);
template <uint32_t E, class... A> bool tell_step(Step* s, A... arguments) {
    for (s->current.value = s->first.value; s->current; s->current.value = s->current->next.value) call(s->current.get(), Condition::kTell + E, arguments...);
    return call<bool>(s, Step::kMay + E, arguments...);
}
// What comes after each step
Step* construct_select_unit(Step*);
Step* after_welcome(Step*);
template <int32_t N> Step* next(Step*);           // number of the text of the new one
template <int32_t N> Step* obey_again(Step*);     // after the warning with this number
Step* warn(CheckObey*);
Step* finish(Step*);
Step* complain(Step*);                            // the player does nothing
Step* wait_again(Step*);

// ---- the tutorial
void load_texts();
void free_texts();
Tutorial* construct(Tutorial*, int32_t level);
void destruct(Tutorial*);
void on_populate(Tutorial*);
void on_free(Tutorial*);
void start(Tutorial*);
void stop(Tutorial*);
void check_steps(Tutorial*);
void show(Tutorial*, Step*);
void on_stop_sound(Tutorial*, XIIIMediaNode*);
template <uint32_t E, class... A> bool tell(Tutorial* t, A... arguments) { // true: the player may do it
    if (!t->steps) return true;
    if constexpr (E == kKey) {
        constexpr uint32_t kF8 = 0x77, kEscape = 0x1b;
        const uint32_t key = [](uint32_t k, auto...) { return k; }(arguments...);
        if (key == kF8 || key == kEscape) return true;
    }
    t->current.value = t->steps->first.value;
    t->allowed = E == kScroll && !t->current;
    for (; t->current; t->current.value = t->current->next.value) t->allowed |= tell_step<E>(t->current.get(), arguments...);
    if constexpr (E == kFrame) check_steps(t);
    return t->allowed;
}
} // namespace hgn::screens::tutorial
