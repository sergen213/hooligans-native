#include "screens/tutorial.h"
#include "base/random.h"
#include "screens/files.h"
#include "screens/menu.h"
#include "ui/sprite.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace hgn::screens::tutorial {
namespace {
constexpr int32_t kTexts = 32, kWarnings = 26, kRudeWarnings = 30; // numbers of texts; the voices have the same ones
constexpr int32_t kShop = 2, kPub = 3, kLooting = 2, kPlayer = 1, kSecondLeader = 2;
constexpr int32_t kAssign = 21;                   // kind of order
constexpr port::Original<void()> plan_reinforcements{"hooligans", 0x433d4a, port::Convention::Cdecl}; // of the simulation: PlanLvl1TrainTriggersNow
constexpr port::Original<int32_t(logic::ThingInfo*)> content_count{"hooligans", 0x433e88, port::Convention::Thiscall}; // also there: ContainerInfo::GetContainedCount
constexpr port::Original<int32_t(const Thing*)> building_kind{"hooligans", 0x43abe0, port::Convention::Thiscall}; // Thing::building_kind
constexpr port::Original<addr(addr, const char*, int32_t)> show_text{"hooligans", 0x41a730, port::Convention::Thiscall};
constexpr port::Original<void(addr, addr)> hide_text{"hooligans", 0x41a9e0, port::Convention::Thiscall};

template <class T> T& variable(addr at) { return guest::ref<T>(kProgram.at(at)); }
Ptr<char>* texts() { return &variable<Ptr<char>>(0x545ff0); }
const char* text_of(int32_t n) { return texts()[n].get(); }
const char* voice_of(int32_t n) { return (&variable<Ptr<const char>>(0x530530))[n].get(); }
const XIIIList* selection() { return variable<Ptr<XIIIList>>(0x5451e4).get(); }
Thing* thing_of(const XIIINode* n) { return guest::ptr<Thing>(n->data); }
addr text_boxes() { return variable<addr>(0x5451ec); }
int32_t owner(const Thing* t) { return t->info->owner; }

// Virtual tables of the conditions and steps
constexpr addr kWrongInput = 0x4e79c4, kUnitsSelected = 0x4e7884, kWait = 0x4e862c, kQueueLooted = 0x4e918c, kIdle = 0x4ebe24;
constexpr addr kSteps = 0x4ec2c4, kWelcome = 0x4ec8ac, kSelectUnit = 0x4e7c9c, kCheckObey = 0x4e7b04, kWarning1 = 0x4e7e34, kFinished = 0x4e876c, kTimeOut = 0x4ebf64, kTimeOutMessage = 0x4ec0fc, kTutorial = 0x4ec474;
constexpr addr kLaterWarnings[] = {0x4e8494, 0x4e82fc, 0x4e8164, 0x4e7fcc};

template <class T, addr Table> XIIINode* construct_condition(XIIINode* n) {
    construct_xiii_node(kProgram, n);
    static_cast<Condition*>(n)->fulfilled = false;
    use_table(n, Table);
    return n;
}
template <class T, addr Table> T* new_condition() { return static_cast<T*>(create<XIIINode, construct_condition<T, Table>, T>()); }
template <class T = Step, class Whole = T> T* new_step(addr table, const char* text, const char* voice) {
    const addr block = allocate(sizeof(Whole));
    if (!block) return nullptr;
    T* const s = guest::ptr<T>(block);
    construct_step(s, text, voice);
    use_table(s, table);
    return s;
}
CheckObey* new_check(int32_t warnings) {
    CheckObey* const s = new_step<CheckObey>(kCheckObey, nullptr, nullptr);
    if (!s) return nullptr;
    add_condition(s, new_condition<Condition, kWrongInput>());
    s->warnings = warnings;
    return s;
}
void allow_all() { for (uint32_t p = 0; p < kPermissions; ++p) may(p) = true; }

// The steps with a text, in their order
struct Lesson {
    addr table;
    addr condition;                               // table; 0: goes on when the voice has ended
    uint32_t allows[4];                           // from then on; 0: no more
};
constexpr int32_t kFirstLesson = 2, kLastLesson = 21, kTwoShops = 5, kStatistics = 15;
constexpr Lesson kLessons[] = {
    {0x4e8a44, 0x4e8904, {kKey, kPlainOrder, kSelect, kWalk}}, // move a unit
    {0x4e8d1c, 0x4e8bdc, {kBreakOrder, kSelectBox, kSelect}},     // break something
    {0x4e8ff4, 0x4e8eb4, {kEvent11, kLootOrder}},             // loot a shop
    {0x4e92cc, kQueueLooted, {}},                              // loot two more
    {0x4e95a4, 0x4e9464, {kEnterOrder, kEnterOrLeave}},        // enter a pub
    {0x4e987c, 0x4e973c, {kClickHouse}},                       // look into it
    {0x4e9b54, 0x4e9a14, {kEvent14, kBuy}},                    // buy beer
    {0x4e9cec, 0, {}},                                         // the supporters there
    {0x4e9fc4, 0x4e9e84, {kEvent20, kEvent16, kRecruit}},      // recruit one
    {0x4ea29c, 0x4ea15c, {kLeaveHouse}},                       // leave the pub
    {0x4ea574, 0x4ea434, {kAssignOrder}},                      // assign men to a leader
    {0x4ea70c, 0, {}},                                         // other supporters
    {0x4ea9e4, 0x4ea8a4, {kChantOrder}},                       // sing
    {0x4eacbc, 0x4eab7c, {}},                                  // the statistics, until the train comes
    {0x4eaf94, 0x4eae54, {}},                                  // the second leader
    {0x4eb26c, 0x4eb12c, {}},                                  // assign the new men
    {0x4eb544, 0x4eb404, {}},                                  // run
    {0x4eb81c, 0x4eb6dc, {kThrowOrder}},                       // throw stones
    {0x4ebaf4, 0x4eb9b4, {kTurretOrder}},                      // defend a place
    {0x4ebc8c, 0, {}},                                         // good luck
};
static_assert(std::size(kLessons) == kLastLesson - kFirstLesson + 1);

void forget_text(Tutorial* t) {
    if (t->text_box) hide_text(text_boxes(), t->text_box);
    t->text_box = 0;
}
void forget_voice(Tutorial* t) {
    if (!t->voice) return;
    call(t->voice.get(), XIIIMediaNode::kSetReceiver, static_cast<XIIINode*>(nullptr));
    t->voice->stop();
    the_engine()->retire(t->voice.get());
    t->voice.value = 0;
}
void append_created(Tutorial* t) {
    t->steps->append(t->created.get());
    show(t, t->created.get());
}
void go_on(Tutorial* t) {                         // from the present step to the one after it
    t->created.value = guest::to_guest(call<Step*>(t->current.get(), Step::kNextStep));
    if (t->created) append_created(t);
    else stop(t);
    if (t->steps) t->steps->remove(t->current.get());
}
void replace(Ptr<Step>& member, Step* s) {
    if (member.get() != s) the_engine()->retire(member.get());
    member.value = guest::to_guest(s);
}
} // namespace

// ---- conditions
void on_wrong_order(Condition* c, int32_t kind, Thing* target, int32_t, bool) {
    const auto unless_pub = [&](Permission p) { c->fulfilled = building_kind(target) == kPub || !may(p); };
    switch (kind) {
    case 3: unless_pub(kBreakOrder); break;
    case 4: unless_pub(kThrowOrder); break;
    case 5: unless_pub(kLootOrder); break;
    case 8: c->fulfilled = !may(kChantOrder); break;
    case 19: c->fulfilled = !may(kEnterOrder); break;
    case 21: c->fulfilled = !may(kAssignOrder); break;
    case 23: c->fulfilled = !may(kTurretOrder); break;
    default: c->fulfilled = false;
    }
}
void on_select_units(UnitsSelected* c, Thing* t, uint32_t buttons) {
    if (t->is_unit() && owner(t) == kPlayer && buttons & 1) c->selected = true;
}
void check_selection(UnitsSelected* c, int32_t) {
    if (c->selected && selection()->count == 1) c->fulfilled = true;
    if (selection()->count > 1) c->selected = false;
}
void on_units_walk(Condition* c, int32_t, int32_t, uint32_t) { if (selection()->first) c->fulfilled = true; }
void on_object_falls(Condition* c, Thing* t, const logic::MoveStep* step) {
    constexpr int32_t kFall = 1;
    const bool object = !t->is_unit() && !building_kind(t) && !t->is_vehicle();
    if (object && step->move->number == kFall) c->fulfilled = true;
}
static bool loots_shop(const Thing* t) { return building_kind(t) && building_kind(t) == kShop && owner(t) == kPlayer && t->action == kLooting; }
void on_loot_shop(Condition* c, Thing* t, const logic::MoveStep*) { if (loots_shop(t)) c->fulfilled = true; }
void on_loot_shops(QueueLooted* c, Thing* t, const logic::MoveStep*) { if (loots_shop(t)) ++c->shops; }
void check_shops(QueueLooted* c, int32_t) { if (c->shops >= 2) c->fulfilled = true; }
void on_enter_pub(Condition* c, Thing* t, Thing* building, bool entered) { if (building_kind(building) == kPub && owner(t) == kPlayer && entered) c->fulfilled = true; }
void on_leave_pub(Condition* c, Thing*, Thing* building, bool) { // the last one of the player's men has left it
    logic::ThingInfo* const info = building_kind(building) == kPub && owner(building) == kPlayer ? building->info.get() : nullptr;
    constexpr uint32_t kIsContainer = 29;
    if (info && call<bool>(info, kIsContainer) && content_count(building->info.get()) == 0) c->fulfilled = true;
}
void on_click_pub(Condition* c, Thing* building) { if (building_kind(building) == kPub) c->fulfilled = true; }
void on_buy(Condition* c, Thing*, int32_t) { c->fulfilled = true; }
void on_recruit(Condition* c, Thing* building, int32_t) { if (building_kind(building) == kPub) c->fulfilled = true; }
void on_assign(Condition* c, int32_t kind, Thing* target, int32_t, bool) { if (kind == kAssign && target->is_leader()) c->fulfilled = true; }
void on_assign_to_second(Condition* c, int32_t kind, Thing* target, int32_t, bool) {
    if (kind == kAssign && target->is_leader() && target->leader_place == kSecondLeader) c->fulfilled = true;
}
void on_leader_arrives(Condition* c, Thing* t) { if (t->is_leader()) c->fulfilled = true; }
void check_second_leader(Condition* c, int32_t) {
    for (const XIIINode* n = selection()->first.get(); n; n = n->next.get()) {
        if (!thing_of(n)->is_leader() || thing_of(n)->leader_place != kSecondLeader) continue;
        c->fulfilled = true;
        return;
    }
}
void on_run(Condition* c, int32_t, int32_t, uint32_t flags) {
    constexpr uint32_t kRun = 16;
    if (selection()->first && flags & kRun) c->fulfilled = true;
}
void on_run_order(Condition* c, int32_t, Thing*, int32_t, bool run) { if (run) c->fulfilled = true; }
void check_wait(Wait* c, int32_t frame) {
    if (c->start == -1) c->start = frame;
    if (c->start + c->frames == frame) c->fulfilled = true;
}
void check_idle(Idle* c, int32_t frame) {
    if (c->active) c->start = frame;
    c->active = false;
    if (frame >= c->start + c->frames) c->fulfilled = true;
}

// ---- steps
Step* construct_step(Step* s, const char* text, const char* voice) {
    construct_xiii_list(kProgram, s);
    s->text.value = text ? guest::to_guest(text) : 0;
    s->voice.value = voice ? guest::to_guest(voice) : 0;
    use_table(s, kSteps);
    return s;
}
void add_condition(Step* s, Condition* c) { s->append(c); }
bool is_fulfilled(Step* s) {
    bool fulfilled = false;
    for (s->current.value = s->first.value; s->current; s->current.value = s->current->next.value) fulfilled |= s->current->fulfilled;
    return fulfilled;
}
bool has_conditions(Step* s) { return s->count != 0; }
const char* text(Step* s) { return s->text.get(); }
XIIIMediaNode* load_voice(Step* s) { return static_cast<XIIIMediaNode*>(variable<Ptr<XIIILevel>>(0x5460a8)->sounds->add_loaded(s->voice.get())); }
bool may_order(Step*, int32_t kind, Thing* target, int32_t, bool) {
    const auto not_at_pub = [&](Permission p) { return building_kind(target) != kPub && may(p); };
    switch (kind) {
    case 3: return not_at_pub(kBreakOrder);
    case 4: return not_at_pub(kThrowOrder);
    case 5: return not_at_pub(kLootOrder);
    case 8: return may(kChantOrder);
    case 19: return may(kEnterOrder);
    case 21: return may(kAssignOrder);
    case 23: return may(kTurretOrder);
    default: return may(kPlainOrder);
    }
}
bool on_obey_frame(CheckObey* s, int32_t frame) {
    if (s->begins) {
        s->begins = false;
        s->start = frame;
    }
    s->now = frame;
    return may(kFrame);
}

Step* construct_select_unit(Step* s) {
    construct_step(s, text_of(1), voice_of(1));
    use_table(s, kSelectUnit);
    variable<Ptr<Tutorial>>(0x5451e8)->steps->append(new_check(0));
    may(kScroll) = may(kSelect) = true;
    auto* const c = new_condition<UnitsSelected, kUnitsSelected>();
    if (c) c->selected = false;
    add_condition(s, c);
    return s;
}
Step* after_welcome(Step*) {
    const addr block = allocate(sizeof(Step));
    return block ? construct_select_unit(guest::ptr<Step>(block)) : nullptr;
}
template <int32_t N> Step* next(Step*) {
    static_assert(N >= kFirstLesson && N <= kLastLesson);
    constexpr const Lesson& l = kLessons[N - kFirstLesson];
    Step* const s = new_step(l.table, text_of(N), voice_of(N));
    if (!s) return nullptr;
    for (const uint32_t p : l.allows) if (p) may(p) = true;
    if constexpr (N == kStatistics) plan_reinforcements();
    if constexpr (N == kTwoShops) {
        auto* const c = new_condition<QueueLooted, l.condition>();
        if (c) c->shops = 0;
        add_condition(s, c);
    } else if constexpr (l.condition != 0) add_condition(s, new_condition<Condition, l.condition>());
    return s;
}
template Step* next<2>(Step*);
template Step* next<3>(Step*);
template Step* next<4>(Step*);
template Step* next<5>(Step*);
template Step* next<6>(Step*);
template Step* next<7>(Step*);
template Step* next<8>(Step*);
template Step* next<9>(Step*);
template Step* next<10>(Step*);
template Step* next<11>(Step*);
template Step* next<12>(Step*);
template Step* next<13>(Step*);
template Step* next<14>(Step*);
template Step* next<15>(Step*);
template Step* next<16>(Step*);
template Step* next<17>(Step*);
template Step* next<18>(Step*);
template Step* next<19>(Step*);
template Step* next<20>(Step*);
template Step* next<21>(Step*);
template <int32_t N> Step* obey_again(Step*) { return new_check(N); }
template Step* obey_again<1>(Step*);
template Step* obey_again<2>(Step*);
template Step* obey_again<3>(Step*);
template Step* obey_again<4>(Step*);
Step* warn(CheckObey* s) {
    constexpr int32_t kForgotten = 120;           // frames until the first warning is given again
    struct WarningStep : Step { uint8_t more[9]; }; // the original takes memory for more than it uses
    static_assert(sizeof(WarningStep) == 0x4a);
    if (s->now - s->start >= kForgotten) s->warnings = 0;
    const int32_t n = s->warnings;
    if (n < 1 || n > 4) return new_step(kWarning1, text_of(kWarnings), voice_of(kWarnings));
    if (n < 4) return new_step<Step, WarningStep>(kLaterWarnings[n - 1], text_of(kWarnings + n), voice_of(kWarnings + n));
    const addr block = allocate(sizeof(WarningStep));
    if (!block) return nullptr;
    const char* const voice = voice_of(kRudeWarnings + Random(kProgram).up_to(1));
    Step* const rude = construct_step(guest::ptr<Step>(block), text_of(kRudeWarnings + Random(kProgram).up_to(1)), voice);
    use_table(rude, kLaterWarnings[3]);
    return rude;
}
Step* finish(Step*) {
    Step* const s = new_step(kFinished, nullptr, nullptr);
    if (!s) return nullptr;
    auto* const c = new_condition<Wait, kWait>();
    if (c) {
        c->start = -1;
        c->frames = 12;
    }
    add_condition(s, c);
    allow_all();
    return s;
}
Step* complain(Step*) {
    constexpr int32_t kFirstVoice = 22, kVoices = 4;
    const addr block = allocate(sizeof(Step));
    if (!block) return nullptr;
    Step* const s = construct_step(guest::ptr<Step>(block), nullptr, voice_of(kFirstVoice + Random(kProgram).up_to(kVoices - 1)));
    use_table(s, kTimeOutMessage);
    return s;
}
Step* wait_again(Step*) {
    constexpr int32_t kPatience = 90 * 24;        // frames
    Step* const s = new_step(kTimeOut, nullptr, nullptr);
    if (!s) return nullptr;
    auto* const c = new_condition<Idle, kIdle>();
    if (c) {
        c->active = true;
        c->frames = kPatience;
    }
    add_condition(s, c);
    return s;
}

// ---- the tutorial
void free_texts() {
    for (int32_t i = 0; i < kTexts; ++i) base::release(&texts()[i]);
}
void load_texts() {                               // one in each line of a file; lines that begin with // are comments
    free_texts();
    const addr archive = platform::get_compound();
    XIIIFileStream* const stream = create<XIIIFileStream, construct_file_stream>(); // the original never destroys it
    stream->open_compound(archive);
    struct Buffers { int32_t at; uint32_t bytes; char line[1024]; };
    port::Temporary<Buffers> b;
    if (!platform::lookup_compound(archive, GuestText("tutorial.txt"), &b->at, &b->bytes)) return;
    for (int32_t i = 0; i < kTexts;) {
        stream->read_line(b->line);
        if (b->line[0] == '/' && b->line[1] == '/') continue;
        texts()[i++].value = b->line[0] ? guest::to_guest(copy_text(b->line)) : 0;
    }
}
Tutorial* construct(Tutorial* t, int32_t level) {
    sprite::construct(t);
    use_table(t, kTutorial);
    load_texts();
    t->level = level;
    t->steps.value = 0;
    t->first.value = 0;
    t->text_box = 0;
    t->voice.value = 0;
    t->shown.value = t->warning.value = t->voice_only.value = 0;
    allow_all();
    return t;
}
void destruct(Tutorial* t) {
    use_table(t, kTutorial);
    free_texts();
    port::Original<void(XIIISprite*)>{"hooligans", 0x461130, port::Convention::Thiscall}(t);
}
static XIIIList* construct_steps(XIIIList* l) { return construct_xiii_list(kProgram, l); }
void on_populate(Tutorial* t) {
    XIIIList* const steps = create<XIIIList, construct_steps>();
    t->steps.value = guest::to_guest(steps);
    steps->populate();
    for (uint32_t p = 0; p < kPermissions; ++p) may(p) = p < kKey;
}
void on_free(Tutorial* t) { the_engine()->retire(t->steps.get()); } // play::mission::on_free has already silenced the voice; the text belongs to its window
void start(Tutorial* t) {
    if (t->level != 1) return;
    Step* const welcome = new_step(kWelcome, text_of(0), variable<Ptr<const char>>(0x530e70).get());
    if (welcome) may(kScroll) = true;
    t->first.value = guest::to_guest(welcome);
    t->steps->append(welcome);
    Step* const idle = wait_again(nullptr);
    t->idle.value = guest::to_guest(idle);
    t->steps->append(idle);
    show(t, t->first.get());
}
void stop(Tutorial* t) {
    forget_text(t);
    forget_voice(t);
    plan_reinforcements();
    the_engine()->retire(t->steps.get());
    t->steps.value = 0;
}
void check_steps(Tutorial* t) {
    if (!t->first) {
        start(t);
        return;
    }
    for (t->current.value = t->steps->first.value; t->current; t->current.value = t->next.value) {
        t->next.value = t->current->next.value;
        if (is_fulfilled(t->current.get())) go_on(t);
    }
}
void show(Tutorial* t, Step* s) {
    if (t->warning && load_voice(t->warning.get()) == t->voice.get()) {
        t->steps->append(call<Step*>(t->warning.get(), Step::kNextStep));
        t->steps->remove(t->warning.get());
    }
    const bool is_new = t->shown.get() != s;
    if (t->text_box && call<bool>(s, Step::kEndsText)) forget_text(t);
    if (t->voice && call<bool>(s, Step::kEndsVoice)) forget_voice(t);
    if (text(s)) {
        struct Text { char text[4096]; };         // as large as that of the window
        const port::Temporary<Text> shown;
        const bool hints = shows_hint && call<bool>(s, Step::kIsWarning);
        std::snprintf(shown->text, sizeof shown->text, "%s%s", text(s), hints ? "  (Press F8 to end the tutorial.)" : "");
        t->text_box = show_text(text_boxes(), shown->text, -1);
    }
    if (is_new && load_voice(s)) {
        XIIIMediaNode* const voice = load_voice(s);
        t->voice.value = guest::to_guest(voice);
        voice->play(t);
    }
    if (call<bool>(s, Step::kIsWarning)) {
        the_engine()->retire(t->warning.get());
        t->warning.value = guest::to_guest(s);
    } else replace(text(s) ? t->shown : t->voice_only, s);
}
void on_stop_sound(Tutorial* t, XIIIMediaNode* voice) {
    if (!t->steps) return;
    for (t->current.value = t->steps->first.value; t->current; t->current.value = t->next.value) {
        t->next.value = t->current->next.value;
        if (load_voice(t->current.get()) != voice) continue;
        if (call<bool>(t->current.get(), Step::kIsWarning) && t->shown) { // back to the step before the warning
            t->steps->remove(t->warning.get());
            if (t->shown->count) {
                show(t, t->shown.get());
                return;
            }
            t->created.value = guest::to_guest(call<Step*>(t->shown.get(), Step::kNextStep));
            append_created(t);
        } else if (!has_conditions(t->current.get())) {
            the_engine()->retire(t->voice.get());
            t->voice.value = 0;
            go_on(t);
        }
        return;
    }
}
} // namespace hgn::screens::tutorial
