#include "match/incoming.h"
#include "core/log.h"
#include <mutex>
#include <set>

namespace hgn::match {
void complain(net::Connection& c, const char* about) {
    static std::mutex mutex;
    static std::set<std::weak_ptr<net::Connection>, std::owner_less<>> told;
    std::lock_guard lock(mutex);
    if (told.insert(c.weak_from_this()).second) log::warn(log::Cat::Network, "{} sent {} that no original game sends; such messages are left out", c.remote().text(), about);
}
} // namespace hgn::match
