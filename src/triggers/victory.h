#pragma once
// Tests that are repeated all the time, and those of them that decide a mission.
#include "triggers/plan.h"

namespace hgn::triggers {
#pragma pack(push, 1)
struct ConditionTrigger : Event {
    static constexpr addr kTable = 0x1009062c;
    uint32_t frequency;                           // steps between two tests; 0 ends it
    void construct() { construct_every(10); }
    void construct_every(uint32_t steps);
    uint32_t repeat_after() const { return frequency; }
    void stop() { frequency = 0; }
    void describe(char* text) const;
    void print() const;
    void list_properties();
    int32_t set_property(int32_t place, const char* text);
    bool read_frequency(Stream* s);
    bool write_frequency(Stream* s) const;
};
static_assert(sizeof(ConditionTrigger) == 0x14);

struct GameOverTrigger : ConditionTrigger {       // lost when no hard-core man is left
    static constexpr addr kTable = 0x1008f93c;
    static constexpr std::string_view kType = ".?AVGameOverTrigger@@";
    int32_t lost_message, goal, player;           // goal: ticked off with the victory
    void construct() { construct_for(0); }
    void construct_for(int32_t player);
    void execute(Logic*);
    void describe(char* text) const;
    void print() const;
    void list_properties();
    int32_t set_property(int32_t place, const char* text);
    bool read_player(Stream* s) { return read_named(s, "PID:", player); }
    bool write_player(Stream* s) const { return write_named(s, "PID:", player); }
    bool read_lost_message(Stream* s) { return read_named(s, "lmsg:", lost_message); }
    bool write_lost_message(Stream* s) const { return write_named(s, "lmsg:", lost_message); }
    bool read_goal(Stream* s) { return read_named(s, "vnkj:", goal); }
    bool write_goal(Stream* s) const { return write_named(s, "vnkj:", goal); }
protected:
    void win(Logic*, int32_t message);
    void lose(Logic*, int32_t message);
};
static_assert(sizeof(GameOverTrigger) == 0x20);

struct BusLeavesTrigger : GameOverTrigger {       // GameOverLevel2Trigger: the bus of the men has to get away
    static constexpr addr kTable = 0x1008fa54;
    Ptr<Car> bus;                                 // while loading: its number
    void construct();
    void construct_for_bus(Car*);
    void execute(Logic*);
    void describe(char* text) const;
    void print() const;
    void after_load();
    bool read_bus(Stream*);
    bool write_bus(Stream*) const;
};
static_assert(sizeof(BusLeavesTrigger) == 0x24);

struct OpponentsBeatenTrigger : GameOverTrigger { // GameOverLevel8Trigger: all of them, but the police must not get a leader
    static constexpr addr kTable = 0x1008fb44;
    void construct();
    void execute(Logic*);
    void describe(char* text) const;
};
static_assert(sizeof(OpponentsBeatenTrigger) == 0x20);

struct SurviveTrigger : GameOverTrigger {         // GameOverTriggerSurvive
    static constexpr addr kTable = 0x1009011c;
    int32_t until, men, leaders, won_message;     // until: step
    void construct();
    void execute(Logic*);
    void describe(char* text) const;
    char* title(char* text) const;
    int32_t shown_time() const { return until; }
    void print() const;
    void list_properties();
    int32_t set_property(int32_t place, const char* text);
    bool read_won_message(Stream* s) { return read_named(s, "wmsg:", won_message); }
    bool write_won_message(Stream* s) const { return write_named(s, "wmsg:", won_message); }
};
static_assert(sizeof(SurviveTrigger) == 0x30);

struct MenInsideTrigger : GameOverTrigger {       // GameOverTriggerUnitsInContainer
    static constexpr addr kTable = 0x10090264;
    int32_t container, men, leaders, won_message;
    void construct();
    void execute(Logic*);
    void describe(char* text) const;
    void print() const;
    void list_properties();
    int32_t set_property(int32_t place, const char* text);
    bool write_won_message(Stream* s) const { return write_named(s, "wmsg:", won_message); }
};
static_assert(sizeof(MenInsideTrigger) == 0x30);

struct TimeLimitTrigger : ConditionTrigger {      // GameOverTimeLimit: the highest score wins
    static constexpr addr kTable = 0x1008fc2c;
    void construct();
    void execute(Logic*);
    void describe(char* text) const;
    char* title(char* text) const;
};
static_assert(sizeof(TimeLimitTrigger) == 0x14);
struct ScoreLimitTrigger : ConditionTrigger {     // GameOverScoreLimit
    static constexpr addr kTable = 0x1008fcec;
    int32_t limit;
    void construct() { construct_for(0); }
    void construct_for(int32_t limit);
    void execute(Logic*);
    void describe(char* text) const;
    void list_properties();
    int32_t set_property(int32_t place, const char* text);
};
static_assert(sizeof(ScoreLimitTrigger) == 0x18);
#pragma pack(pop)
} // namespace hgn::triggers
