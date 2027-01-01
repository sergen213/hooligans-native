#include "screens/splash.h"
#include <gtest/gtest.h>
#include <string_view>
#include <vector>

using namespace hgn::screens;

TEST(Cutscenes, MissingPictureFinishesOnceWithoutStartingSubtitles) {
    for (const auto purpose : {FilmSprite::kIntroduction, FilmSprite::kBriefing, FilmSprite::kMission, FilmSprite::kEnd, FilmSprite::kCredits}) {
        SCOPED_TRACE(purpose);
        std::vector<FilmSprite::Purpose> finished;
        const auto unavailable = [](const char* file, XIIIMediaNode* clock) -> XIIIMediaNode* {
            EXPECT_STREQ(file, "missing");
            EXPECT_EQ(clock, nullptr);
            return nullptr;
        };
        EXPECT_FALSE(film_sprite::start_scene(purpose, "missing", "titles", unavailable, [&](auto p) { finished.push_back(p); }));
        EXPECT_EQ(finished, std::vector{purpose});
    }
}

TEST(Cutscenes, MissingBriefingCanStartTheMissionFilmImmediately) {
    XIIIMediaNode picture{};
    std::vector<FilmSprite::Purpose> finished;
    const auto play = [&](const char* file, XIIIMediaNode* clock) {
        EXPECT_STREQ(file, "mission");
        EXPECT_EQ(clock, nullptr);
        return &picture;
    };
    const auto after_briefing = [&](FilmSprite::Purpose purpose) {
        finished.push_back(purpose);
        EXPECT_TRUE(film_sprite::start_scene(FilmSprite::kMission, "mission", nullptr, play, [&](auto p) { finished.push_back(p); }));
    };
    EXPECT_FALSE(film_sprite::start_scene(FilmSprite::kBriefing, nullptr, nullptr, play, after_briefing));
    EXPECT_EQ(finished, std::vector{FilmSprite::kBriefing});
}

TEST(Cutscenes, UndecodableSubtitlesLeaveThePicturePlaying) {
    XIIIMediaNode picture{};
    std::vector<XIIIMediaNode*> clocks;
    const auto play = [&](const char* file, XIIIMediaNode* clock) -> XIIIMediaNode* {
        clocks.push_back(clock);
        return std::string_view(file) == "mission" ? &picture : nullptr;
    };
    const auto finish = [](auto) { ADD_FAILURE() << "the mission must wait for the picture"; };
    EXPECT_TRUE(film_sprite::start_scene(FilmSprite::kMission, "mission", "undecodable", play, finish));
    EXPECT_EQ(clocks, (std::vector<XIIIMediaNode*>{nullptr, &picture}));
}

TEST(Cutscenes, LateInputAndStopCannotEndTheNextFilm) {
    FilmSprite sprite{};
    XIIIMediaNode previous{};
    EXPECT_TRUE(film_sprite::on_mouse_down(&sprite, nullptr));
    EXPECT_TRUE(film_sprite::on_key_down(&sprite, nullptr));
    ASSERT_TRUE(hgn::guest::init_memory());
    const auto current = hgn::guest::alloc(sizeof(XIIIMediaNode));
    ASSERT_NE(current, 0u);
    sprite.movie.value = current;
    sprite.purpose = FilmSprite::kCredits;
    film_sprite::on_stop_movie(&sprite, &previous);
    EXPECT_EQ(sprite.purpose, FilmSprite::kCredits);
    EXPECT_EQ(sprite.movie.value, current);
    hgn::guest::free(current);
}
