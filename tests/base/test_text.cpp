#include "base/text.h"
#include <gtest/gtest.h>
using hgn::base::next_part;

TEST(Text, PartsBetweenSeparators) {
    char text[] = "~7~~a name~2~~";
    EXPECT_STREQ(next_part(text, "~"), "7");
    EXPECT_STREQ(next_part(nullptr, "~"), "a name");
    EXPECT_STREQ(next_part(nullptr, "~"), "2");
    EXPECT_EQ(next_part(nullptr, "~"), nullptr);
    EXPECT_EQ(next_part(nullptr, "~"), nullptr);
    char none[] = "";
    EXPECT_EQ(next_part(none, "~"), nullptr);
}
