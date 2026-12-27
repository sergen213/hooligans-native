#include "launcher/settings_store.h"

namespace hgn::launcher {
SettingsStore::SettingsStore(std::filesystem::path file, QObject* parent) : QObject(parent), file_(std::move(file)), settings_(Settings::load(file_)) {
    timer_.setSingleShot(true);
    timer_.setInterval(250);
    connect(&timer_, &QTimer::timeout, this, &SettingsStore::flush);
}
SettingsStore::~SettingsStore() { flush(); }

bool SettingsStore::flush() {
    timer_.stop();
    if (!dirty_) return true;
    dirty_ = !settings_.save(file_);
    if (dirty_) emit save_failed(QString::fromStdString(file_.native()));
    return !dirty_;
}

void SettingsStore::reload() {
    if (!flush()) return;
    settings_ = Settings::load(file_);
    emit changed();
}

Profile profile_of(const Settings& s) {
    const auto matches = [&](void (Settings::*apply)()) {
        Settings p = s;
        (p.*apply)();
        return p.aspect == s.aspect && p.game_height == s.game_height && p.filter == s.filter && p.repair_scenery == s.repair_scenery && p.cursor == s.cursor && p.edge_scroll == s.edge_scroll && p.smooth_scroll == s.smooth_scroll && p.cast_shadows == s.cast_shadows && p.tutorial_hint == s.tutorial_hint &&
            p.smooth_movement == s.smooth_movement && p.health_bars == s.health_bars && p.action_names == s.action_names && p.quick_save == s.quick_save && p.autosave_minutes == s.autosave_minutes &&
            p.speed_keys == s.speed_keys && p.wheel_zoom == s.wheel_zoom && p.easy_selection == s.easy_selection && p.scroll_speed == s.scroll_speed;
    };
    if (matches(&Settings::apply_classic)) return Profile::Classic;
    if (matches(&Settings::apply_enhanced)) return Profile::Enhanced;
    return Profile::Custom;
}
} // namespace hgn::launcher
