#include "platform/film.h"
#include "audio/mixer.h"
#include "core/log.h"
#include "platform/drive.h"
#include "platform/names.h"
#include "platform/report.h"
#include "platform/sound.h"
#include "platform/table.h"
#include "platform/text.h"
#include "video/movie.h"
#include <algorithm>
#include <chrono>

namespace hgn::platform {
namespace {
class Player {
public:
    explicit Player(std::unique_ptr<video::Movie> m) : movie_(std::move(m)) {
        const video::Audio& a = movie_->audio();
        if (a.pcm.empty() || !mixer()) return;
        voice_.data = reinterpret_cast<const uint8_t*>(a.pcm.data());
        voice_.bytes = uint32_t(a.pcm.size() * sizeof(int16_t));
        voice_.format = {a.rate, a.channels, 16};
        voice_.rate = a.rate;
        voice_.group = audio::Group::Music;
        mixer()->add(&voice_);
        has_voice_ = true;
    }
    ~Player() { if (has_voice_) mixer()->remove(&voice_); }
    Player(const Player&) = delete;
    Player& operator=(const Player&) = delete;

    int32_t width() const { return movie_->width(); }
    int32_t height() const { return movie_->height(); }
    double duration() const { return movie_->duration(); }
    double fps() const { return movie_->fps(); }
    double time() const { return std::min(running_ ? base_ + seconds() - started_ : base_, duration()); }
    bool running() const { return running_; }

    void seek(double t) {
        base_ = t;
        started_ = seconds();
        if (!has_voice_) return;
        const auto lock = mixer()->lock();
        voice_.position = std::min(t * voice_.format.rate, double(voice_.bytes) / (voice_.format.channels * voice_.format.bits / 8));
    }
    void run(bool on) {
        if (on == running_) return;
        if (on && base_ >= duration()) seek(0);
        base_ = time();
        started_ = seconds();
        running_ = on;
        if (!has_voice_) return;
        const auto lock = mixer()->lock();
        voice_.playing = on;
    }
    void set_target(Graphic* g) { target_ = g; shown_ = -1; }
    const Graphic* target() const { return target_; }
    bool update() {                               // false: the film is over
        const double t = time();
        if (t >= duration()) { run(false); base_ = duration(); return false; }
        const int number = int(t * movie_->fps());
        if (number == shown_ || !target_) return true;
        const video::Picture* const picture = movie_->frame(number);
        if (!picture) return true;
        std::ranges::transform(picture->rgb, target_->pixels.get(), [](uint32_t v) { return Pixel(get_color(v >> 16, v >> 8, v)); });
        shown_ = number;
        return true;
    }

private:
    static double seconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
    std::unique_ptr<video::Movie> movie_;
    audio::Voice voice_;
    bool has_voice_ = false, running_ = false;
    double base_ = 0, started_ = 0;               // seconds of the film, at this moment
    Graphic* target_ = nullptr;
    int shown_ = -1;
};
Table<Player> g_players;
std::vector<Film*> g_films;                       // in the order in which they were opened

int32_t milliseconds(double t) { return int32_t(int64_t(t * 1e7) / 10000); }
Player* player(const Film* f, const char* function) {
    if (!f) report("{}: no film", function);
    return f ? g_players.get(f->player) : nullptr;
}
void close(Film* f) {
    g_players.remove(f->player);
    std::erase(g_films, f);
    release(f->name);
    addr block = guest::to_guest(f);
    release(block);
}
std::unique_ptr<Player> open_player(const std::string& name) {
    const auto path = host_path(name, false);
    std::string error = "the file does not exist";
    auto movie = path.empty() ? nullptr : video::Movie::open(path, error);
    if (!movie) { log::error(log::Cat::Video, "{}: {}", to_utf8(name), error); return nullptr; }
    log::info(log::Cat::Video, "movie {} {}x{}, {:.1f} s", path.filename().string(), movie->width(), movie->height(), movie->duration());
    return std::make_unique<Player>(std::move(movie));
}
} // namespace

Film* open_movie(const char* name, int32_t* width, int32_t* height, uint32_t* step) {
    *width = *height = 0;
    *step = 0;
    Film* const f = make<Film>();
    if (!f) return nullptr;
    g_films.push_back(f);
    if (!name) { report("OpenMovie: no name"); close(f); return nullptr; }
    const std::string path = with_ending(in_folder(FolderType::Movie, name), name, (std::string(".") + g_movie_ending.data()).c_str());
    f->name.value = copy_of(path);
    f->player = g_players.add(open_player(path));
    const Player* const p = g_players.get(f->player);
    if (!p) { close(f); return nullptr; }
    *width = p->width();
    *height = p->height();
    *step = uint32_t(milliseconds(1 / p->fps()));
    return f;
}
void close_movie(Film* f) {
    if (f) close(f);
    else report("CloseMovie: no film");
}
bool set_movie_display(Film* f, Graphic* g) {
    Player* const p = player(f, "SetMovieDisplay");
    if (!p) return false;
    if (!g || g->width != p->width() || g->height != p->height()) { report("SetMovieDisplay: the graphic does not have the size of the film"); return false; }
    p->set_target(g);
    f->display.value = guest::to_guest(g);
    return true;
}
void forget_movie_display(const Graphic* g) {
    for (const Film* const f : g_films)
        if (Player* const p = g_players.get(f->player); p && p->target() == g) p->set_target(nullptr);
}
int32_t get_movie_position(Film* f) {
    if (!f) { report("GetMoviePosition: no film"); return 0; }
    const Player* const p = g_players.get(f->player);
    return p ? milliseconds(p->time()) : -1;
}
int32_t set_movie_position(Film* f, int32_t position) {
    if (!f) { report("SetMoviePosition: no film"); return 0; }
    Player* const p = g_players.get(f->player);
    if (!p) return -1;
    p->seek(position / 1000.0);
    return position;
}
int32_t get_movie_duration(Film* f) {
    const Player* const p = player(f, "GetMovieDuration");
    return p ? milliseconds(p->duration()) : 0;
}
bool playing_movie(Film* f) {
    const Player* const p = player(f, "PlayingMovie");
    if (!p) return false;
    if (!f->playing) f->playing = p->running() && uint32_t(get_movie_position(f)) < uint32_t(get_movie_duration(f));
    return f->playing;
}
bool play_movie(Film* f, int32_t loops) {
    if (!player(f, "PlayMovie")) return false;
    f->loops = loops;
    return resume_movie(f);
}
bool resume_movie(Film* f) {
    Player* const p = player(f, "ResumeMovie");
    if (!p) return false;
    if (!f->display) { report("ResumeMovie: the film has no graphic"); return f->playing = false; }
    if (playing_movie(f)) return true;
    f->playing = f->loops != 0;
    if (f->playing) p->run(true);
    return f->playing;
}
bool pause_movie(Film* f) {
    Player* const p = player(f, "PauseMovie");
    if (!p) return false;
    f->playing = false;
    if (!f->display) { report("PauseMovie: the film has no graphic"); return false; }
    p->run(false);
    return true;
}
bool stop_movie(Film* f) {
    if (!pause_movie(f)) return false;
    set_movie_position(f, 0);
    return true;
}
void close_films() { while (!g_films.empty()) close(g_films.back()); }
void update_films() {
    for (Film* const f : g_films) if (playing_movie(f)) f->playing = f->display && g_players.get(f->player)->update();
}
} // namespace hgn::platform
