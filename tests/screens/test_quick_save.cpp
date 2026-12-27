#include "screens/quick_save.h"
#include <gtest/gtest.h>

using hgn::screens::quick_save::autosave_is_due;

TEST(QuickSave, AnAutosaveNeedsAStepThatHasPassed) {
    constexpr int32_t kEvery = 720;
    EXPECT_FALSE(autosave_is_due(0, 0, kEvery));
    EXPECT_FALSE(autosave_is_due(0, 1000, kEvery)); // a restarted mission that still waits for the tutorial
    EXPECT_FALSE(autosave_is_due(719, 718, kEvery));
    EXPECT_TRUE(autosave_is_due(720, 719, kEvery));
    EXPECT_FALSE(autosave_is_due(720, 720, kEvery)); // it waits
    EXPECT_FALSE(autosave_is_due(720, 719, 0));   // switched off
}
