#pragma once
// The triggers of the level files: when all conditions hold, all actions happen.
#include "triggers/victory.h"

namespace hgn::triggers {
struct CustomTrigger;

#pragma pack(push, 1)
struct Editable : Object {                        // HLEditableObject
    static constexpr addr kTable = 0x1008f8a4;
    void construct() { begin(this, kTable); }
    void describe(char* text) const { std::strcpy(text, "editable"); }

    // What the class of the object does.
    void list(PropertyList l) { port::virtual_call<void>(this, slot::ListProperties, l.names(), l.values()); }
    int32_t set(int32_t place, const char* text) { return port::virtual_call<int32_t>(this, slot::SetProperty, place, text); }
    void describe_to(char* text) { port::virtual_call<void>(this, slot::Describe, text); }
};
struct Condition : Editable {                     // HLTriggerCondition
    static constexpr addr kTable = 0x1008eedc;
    void construct() { begin(this, kTable); }
    void describe(char* text) const { std::strcpy(text, "dummy condition"); }
    bool test(Logic* l) { return port::virtual_call<bool>(this, slot::Execute, l); }
};
struct Action : Editable {                        // HLTriggerAction
    static constexpr addr kTable = 0x1008daac;
    void construct() { begin(this, kTable); }
    void describe(char* text) const { std::strcpy(text, "dummy action"); }
    void run(Logic* l, CustomTrigger* t) { port::virtual_call<void>(this, slot::Execute, l, t); }
    void title_to(char* text) { port::virtual_call<void>(this, slot::Title, text); }
};

struct CustomTrigger : ConditionTrigger {         // HLCustomTrigger
    static constexpr addr kTable = 0x1008d9bc;
    static constexpr std::string_view kType = ".?AVHLCustomTrigger@@";
    int32_t id;
    uint32_t enabled;                             // bit 0: it works now; bit 1: it stays after it happened
    int32_t message;
    Ptr<ObjectList> conditions, actions;

    void construct();
    void on_free();
    void execute(Logic*);
    void describe(char* text) const;
    char* title(char* text) const;                // of the first action that has one
    int32_t number() const { return id; }
    void enable(bool on);
    void list_properties();
    int32_t set_property(int32_t place, const char* text);
};
static_assert(sizeof(CustomTrigger) == 0x28);
#pragma pack(pop)

Condition* make_condition(const char* name);      // by the first letters of the name; null when there is none
Action* make_action(const char* name);
} // namespace hgn::triggers
