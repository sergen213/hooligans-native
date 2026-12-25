#pragma once
// Tasks: what a crew does in the running game. Each step looks at the crew's commands and gives new orders.
#include "opponents/command.h"
#include "opponents/crew.h"
#include <functional>
#include <string>

namespace hgn::opponents {
struct MasterMind;
struct sRGB { uint8_t blue, green, red; };
enum class TaskKind : int32_t {
    Dummy, Wait, Move, Drive, Attack, Destroy, Bomb, Loot, GuardBorder, PushObstacle, Enter, Hide, Chant, Brick, Turret, Beer, Check, Gas, Rout, Guard, Arrest, CordonBorder, Advance, Patrol,
    Regroup, SelfDefence, Program
};
// What happens to a unit, as the simulation tells it.
enum class Event : int32_t { Attacked = 5, Crime = 7, Burglary = 8, Attack = 13, Damage = 14 };

#pragma pack(push, 1)
struct Bot : Node {                               // HBBot: gives the orders of one player, whose number is the id
    static constexpr addr kTable = 0x4ef0bc;
    Ptr<NodeList> tasks;
    Ptr<MasterMind> mind;
    int32_t money;
    int32_t reserved_34;
    addr accept;                                  // of the program: void (OrderPackage*)

    void construct();
    void on_free() { base::destroy_object(tasks.get()); }
    void order(const OrderPackage*);
    void order_and_delete(OrderPackage*);
    Task* add(Task*);
    void remove(Task*);
    bool step();
    void draw(XIIIGraphicNode* picture, int32_t left, int32_t top, int32_t scale); // for the debug mode
    KnowledgeMap* map() const;
    bool read_tasks(Stream*);
    bool write_tasks(Stream* s) const { return base::save_object(base::kProgram, tasks.get(), s, 0); }
};
static_assert(sizeof(Bot) == 0x3c);

struct Task : Node {                              // HBTask
    static constexpr addr kTable = 0x4fe3dc;
    static constexpr int32_t kNextGroup = -1;     // set_property used the value
    static constexpr uint32_t kOrdered = 1u << 30; // flag: by the level or the program; nobody ends it early
    Ptr<Bot> bot;
    Ptr<Numbers> assignment;                      // units; null: the opponents choose them
    Ptr<Objects<Command>> commands;

    // What the class of the task does.
    bool is_done() { return port::virtual_call<bool>(this, 58); }
    TaskKind kind() { return port::virtual_call<TaskKind>(this, 59); }
    void name(char* text) { port::virtual_call<void>(this, 60, text); }
    void list_properties(Texts* names, Texts* values) { port::virtual_call<void>(this, 61, names, values); }
    int32_t set_property(int32_t place, const char* text) { return port::virtual_call<int32_t>(this, 62, place, text); }
    bool start() { return port::virtual_call<bool>(this, 63); }
    bool stop() { return port::virtual_call<bool>(this, 64); }
    bool step() { return port::virtual_call<bool>(this, 65); }
    void notice(KnownUnit* u, Event e, int32_t who) { port::virtual_call<void>(this, 66, u, e, who); }

    bool leaves_stragglers() { return port::virtual_call<bool>(this, 68); } // people who are too far away leave the crew

    void construct() { construct_as(kTable); }
    void construct_as(addr table);
    int32_t team() const { return bot->id; }
    bool is_ordered() const { return flags & kOrdered; }
    void assign(CrewAssignment*);                 // its people; null: nobody
    void dismiss(KnownUnit*);
    bool is_over();                               // done, or nobody is left
    void add(Command* c) { list_of(commands.get()).append(c); }
    template <auto Construct, class... A> auto* command(A... args); // makes a command and adds it, see CommandOf
    template <class Do> void for_each_person(Do act) { // the original crashes when somebody is not known any more
        for (int32_t i = 0; i < people(); ++i) if (KnownUnit* const u = person(i)) act(u);
    }
    // A fault of the original: it searches with a function that calls all commands equal, so this is the first one.
    void remove_first_command() { if (commands->size()) list_of(commands.get()).erase(0); }
    void remove(const Command* c) { list_of(commands.get()).erase_all(c); }
    bool follow_first_command();                  // a step of tasks in which all people do the same
    int32_t people() const { return assignment->count; }
    KnownUnit* person(int32_t i) const;           // null when it is not known any more
    void describe(char* text);                    // name and values

    struct Own {
        static void on_free(Task*);
        static void name(Task*, char* text);
        static void list_properties(Task*, Texts* names, Texts* values);
        static int32_t set_property(Task*, int32_t place, const char* text);
        static bool start(Task*);
        static bool stop(Task*);
        static bool step(Task*);
        static void notice(Task*, KnownUnit*, Event, int32_t who);
        static void color(Task*, sRGB* c) { *c = {0x20, 0x20, 0x20}; }
    };
};
static_assert(sizeof(Task) == 0x34);

struct SelfDefenceTask : Task {                   // HBTaskSelfdefence: of the police
    static constexpr addr kTable = 0x4fe69c;
    Ptr<Numbers> attackers;
    Ptr<Command> gas;                             // the last order to throw it
    int32_t idle;                                 // steps without a new order

    void construct();
    void construct_against(const Numbers*);
    void on_free() { Own::on_free(this); }        // a fault of the original: the attackers are forgotten, not given back
    void list_properties(Texts* names, Texts* values);
    bool start();
    bool step();
    void notice(KnownUnit*, Event, int32_t who);
    bool is_done() const { return idle > attackers->count * 5; }
private:
    void add_commands_against(KnownUnit*);
    void forget_beaten();
    void throw_gas(int32_t x, int32_t y);
    Command* choose_command(KnownUnit*) const;    // the best attacker for it
};
static_assert(sizeof(SelfDefenceTask) == 0x40);
#pragma pack(pop)

template <auto Construct, class... A> auto* Task::command(A... args) {
    auto* const c = CommandOf<Construct>::make(bot.get(), this, args...);
    add(c);
    return c;
}

const char* task_name(TaskKind);
Task* task_from_text(const char* text);           // "Name value value ..."; null for an unknown name
bool is_out_of_fight(const KnownThing*);          // it has given up and can be arrested
std::string values_as_text(const std::function<void(Texts* names, Texts* values)>& list); // with a space in front of each
} // namespace hgn::opponents
