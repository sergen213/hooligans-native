#pragma once
// The window: presents the newest guest picture, translates input, and runs requests from guest threads that need
// the main thread. Presentation never blocks the guest.
#include <atomic>
#include <chrono>
#include <filesystem>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "app/frame_store.h"
#include "app/overlay.h"
#include "core/config.h"
#include "core/paths.h"
#include "game/cursor.h"
#include "renderer/canvas.h"
#include "renderer/presentation.h"
#include "platform/events.h"
#include "platform/host.h"

union SDL_Event;
struct SDL_Cursor;
struct SDL_Gamepad;

#include "app/city_view.h"
#include "app/layout.h"
namespace hgn::app {
struct FrameStats { // milliseconds between presents
    std::vector<float> intervals;
    uint64_t presents = 0, content = 0;
    double seconds = 0;
};

class Display final : public platform::Host {
public:
    Display(const Settings&, const Paths&);
    ~Display() override;
    bool open(std::string& error);
    void close();                                     // main thread: window and GPU objects; other threads may still call in
    // Returns when the game has exited. While `uncapped` is set every iteration presents, for benchmarks.
    void run(const std::function<bool()>& keep_going, bool uncapped = false);
    bool save_window(const std::filesystem::path&);   // any thread; waits for the main thread
    void wake();                                      // any thread; a new picture is ready
    void on_main(std::function<void()>);              // any thread; runs soon, does not wait
    int window_width() const { return win_w_; }
    int window_height() const { return win_h_; }
    FrameStore& frames() { return frames_; }
    FrameStats take_stats();
    std::string renderer_name() const;
    Canvas* canvas() { return canvas_.get(); }

    // platform::Host, on guest threads
    void present(const platform::Frame&) override;
    bool wait_until_taken(std::chrono::microseconds t) override { frames_.wait_taken(t); return true; }
    void set_cursor(uint32_t) override;
    void warp_mouse(int x, int y) override;
    int message_box(std::string_view text, std::string_view caption, uint32_t flags) override;

private:
    friend class DisplayInput;
    // What the mouse points at: a pixel of the picture, and whether it belongs to the enlarged city or to a panel over it.
    struct Aim { double x, y; platform::MousePlace place; };
    Layout layout() const;                            // of the whole picture, and of the panels while the city is enlarged
    Layout city_layout() const { return city_.layout(layout()); }
    bool enlarged() const { return city_.zoom() > 1 && picture_.layers.valid && !picture_.scene.page; }
    bool has_zoom() const { return settings_.wheel_zoom && settings_.cursor == Cursor::Native; }
    void zoom(int notches);                           // of the wheel; 0: between 1 and 2
    bool on_panel(double whole_x, double whole_y) const; // pixel of the picture at zoom 1
    Aim aim() const;                                  // of the pointer
    void step_city(double ms);                        // glides, and goes on where the map ends
    void place_menu();                                // the command menu stays inside of the window
    bool still_at_press() const;
    bool box_shown() const;                           // the player is drawing a rectangle around people
    bool draw();
    void upload_cutouts();
    void draw_box(const Layout&, std::vector<PresentQuad>&);
    void draw_city(const Layout& whole, std::vector<PresentQuad>&);
    void draw_cutout(size_t number, double x, double y, double scale, std::vector<PresentQuad>&); // left upper corner in the window
    void update_cursor();
    bool create_canvas(Backend, std::string& error);
    bool restart_canvas();
    void release_canvas();                            // everything that lives on the GPU
    void handle(const SDL_Event&);
    void pointer(double window_x, double window_y);   // physical pixels
    void set_pointer(double window_x, double window_y); // kept on the picture
    void tell_pointer();                              // the game, where it is now
    void button(platform::Button, bool down);
    void send_alt();
    void leave_edges();                               // takes the game's pointer off the strips that scroll the map
    void pad_update(double dt);
    void pad_button(int button, bool down);
    void pad_hold(uint32_t input, bool down);         // one of PadInput; repeated calls change nothing
    void pad_release();
    void set_fullscreen(bool);

    Settings settings_;
    Paths paths_;
    SDL_Window* window_ = nullptr;
    std::unique_ptr<Canvas> canvas_;
    render::Presentation presentation_;
    LayerId layer_ = 0;
    TextureId white_ = 0;                             // one pixel for the lines of the rectangle
    int layer_w_ = 0, layer_h_ = 0;
    Picture picture_;
    FrameStore frames_;
    Overlay overlay_;
    FrameStats stats_;
    int win_w_ = 0, win_h_ = 0;
    bool focused_ = true, visible_ = true, dirty_ = true, overlay_on_ = false;
    double guest_x_ = 400, guest_y_ = 300;            // what the game was told last, between two pixels
    double pointer_px_ = 0, pointer_py_ = 0;          // physical pixels, fractional: a stick moves it by less than a pixel at a time
    bool pointer_inside_ = false;
    bool left_held_ = false, right_held_ = false;
    bool grips_panel_ = false;                        // where the button that is held went down: all belongs to that until it goes up
    CityView city_;
    bool layer_is_city_ = false;                      // the layer has no panels
    struct CutoutTexture { TextureId id = 0; int width = 0, height = 0; };
    std::vector<CutoutTexture> cutouts_;              // by their place in the list of the picture
    const game::Cutout* menu_ = nullptr;              // in picture_, while the city is enlarged
    double menu_x_ = 0, menu_y_ = 0;                  // how far the command menu is away from its place in the city, window pixels
    // The menu had to make room. Until the pointer moves it counts as the middle, so that a release does not choose an icon that slid below it.
    bool on_menu_middle_ = false;
    double pressed_px_ = 0, pressed_py_ = 0;          // where the right button went down
    std::chrono::steady_clock::time_point drawn_{};   // the last picture
    uint32_t old_box_ = 0;                            // rectangle that was there when the left button went down; it is over
    int shortcut_ = 0;                                // scancode of our own shortcut being held; the game never hears of it
    bool alt_waits_ = false;                          // Alt is held, but the game has not been told
    game::Pointer pointer_image_;                     // native pointer in the game's pixels; empty = the game draws its own
    uint64_t pointer_serial_ = 0;
    double cursor_scale_ = 0;
    SDL_Cursor* native_cursor_ = nullptr;
    SDL_Gamepad* pad_ = nullptr;
    uint32_t pad_held_ = 0;                           // PadInput bits that the game sees as pressed
    std::chrono::steady_clock::time_point pad_moved_{}; // last time the stick moved the pointer
    uint32_t wake_event_ = 0;
    std::atomic<bool> wake_pending_{false};
    std::mutex tasks_mutex_;
    std::vector<std::function<void()>> tasks_;
};
} // namespace hgn::app
