#pragma once
// Triggers that act on the town every few steps.
#include "triggers/victory.h"

namespace hgn::triggers {
#pragma pack(push, 1)
struct PubMoneyTrigger : ConditionTrigger {       // TriggerMoneyMakinPub: every pub earns money for its owner
    static constexpr addr kTable = 0x100906fc;
    void construct();
    void execute(Logic*);
    void describe(char* text) const;
};
static_assert(sizeof(PubMoneyTrigger) == 0x14);
struct NoRepairTrigger : ConditionTrigger {       // TriggerDontRepair: these buildings stay destroyed
    static constexpr addr kTable = 0x100907bc;
    Numbers buildings;
    void construct();
    void on_delete();
    void execute(Logic*);
    void describe(char* text) const;
    void list_properties();
    int32_t set_property(int32_t place, const char* text);
};
static_assert(sizeof(NoRepairTrigger) == 0x30);
struct ShoppingEndsTrigger : ConditionTrigger {   // TriggerShoppingInnocents: passers-by do not go into shops any more
    static constexpr addr kTable = 0x10090894;
    bool shopping;                                // not used
    void construct();
    void execute(Logic*);
    void describe(char* text) const;
};
static_assert(sizeof(ShoppingEndsTrigger) == 0x15);
#pragma pack(pop)
} // namespace hgn::triggers
