// Winsock 1.1 for XIIIConnection.dll, on Linux sockets. Asynchronous notifications are window messages, sent by one
// polling thread; the DLL subclasses the game's window to receive them.
#include "compare/win32/internal.h"
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <map>
#include <mutex>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/eventfd.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>
#include <vector>

namespace hgn::win32 {
namespace {
enum : uint32_t { FD_READ = 1, FD_WRITE = 2, FD_ACCEPT = 8, FD_CONNECT = 16, FD_CLOSE = 32 };
struct Socket { int fd = -1; bool listening = false, connecting = false, datagram = false; uint32_t hwnd = 0, message = 0, events = 0, disabled = 0; };
std::mutex g_mutex;
std::map<uint32_t, Socket> g_sockets;
uint32_t g_next = 0x101;
int g_wake = -1;
thread_local uint32_t t_error = 0;

uint32_t wsa_error(int e) {
    switch (e) {
    case 0: return 0; case EINTR: return 10004; case EBADF: return 10038; case EACCES: case EPERM: return 10013; case EFAULT: return 10014; case EINVAL: return 10022; case EMFILE: return 10024;
    case EAGAIN: return 10035; case EINPROGRESS: return 10035; case EALREADY: return 10037; case ENOTSOCK: return 10038; case EDESTADDRREQ: return 10039; case EMSGSIZE: return 10040;
    case EADDRINUSE: return 10048; case EADDRNOTAVAIL: return 10049; case ENETDOWN: return 10050; case ENETUNREACH: return 10051; case ECONNABORTED: return 10053; case ECONNRESET: case EPIPE: return 10054;
    case ENOBUFS: return 10055; case EISCONN: return 10056; case ENOTCONN: return 10057; case ETIMEDOUT: return 10060; case ECONNREFUSED: return 10061; case EHOSTUNREACH: return 10065; default: return 10022;
    }
}
int32_t fail(int e = errno) { t_error = wsa_error(e); return -1; }
int fd_of(uint32_t s) { std::lock_guard l(g_mutex); const auto it = g_sockets.find(s); return it == g_sockets.end() ? -1 : it->second.fd; }
// Windows re-enables a notification when the matching call is made.
bool is_stream(uint32_t s) { std::lock_guard l(g_mutex); const auto it = g_sockets.find(s); return it != g_sockets.end() && !it->second.datagram; }
// Waits in short steps, so that the game can always end; false at the time limit (ms, negative: none) or on exit.
bool wait_ready(uint32_t s, int fd, short events, int limit) {
    for (int waited = 0; !has_exited() && fd_of(s) == fd && (limit < 0 || waited < limit); waited += 200) {
        pollfd p{fd, events, 0};
        if (poll(&p, 1, 200) != 0) return true;
    }
    return false;
}
void enable(uint32_t s, uint32_t events) {
    { std::lock_guard l(g_mutex); if (const auto it = g_sockets.find(s); it != g_sockets.end()) it->second.disabled &= ~events; }
    if (g_wake >= 0) { const uint64_t one = 1; [[maybe_unused]] auto n = ::write(g_wake, &one, 8); }
}

void watch() {
    std::vector<pollfd> fds;
    std::vector<uint32_t> ids;
    while (!has_exited()) {
        fds.assign(1, {g_wake, POLLIN, 0});
        ids.assign(1, 0);
        {
            std::lock_guard l(g_mutex);
            for (const auto& [id, s] : g_sockets) {
                const uint32_t want = s.events & ~s.disabled;
                short e = 0;
                if (want & (FD_READ | FD_ACCEPT | FD_CLOSE)) e |= POLLIN;
                if ((want & FD_WRITE && !s.connecting) || (want & FD_CONNECT && s.connecting)) e |= POLLOUT;
                if (e) { fds.push_back({s.fd, e, 0}); ids.push_back(id); }
            }
        }
        if (poll(fds.data(), nfds_t(fds.size()), 500) <= 0) continue;
        if (fds[0].revents) { uint64_t n; [[maybe_unused]] auto r = ::read(g_wake, &n, 8); }
        for (size_t i = 1; i < fds.size(); ++i) {
            if (!fds[i].revents) continue;
            std::vector<uint32_t> posts;
            uint32_t hwnd, message;
            {
                std::lock_guard l(g_mutex);
                const auto it = g_sockets.find(ids[i]);
                if (it == g_sockets.end() || it->second.fd != fds[i].fd) continue;
                Socket& s = it->second;
                hwnd = s.hwnd; message = s.message;
                const auto raise = [&](uint32_t event, uint32_t error = 0) { if (s.events & event & ~s.disabled) { s.disabled |= event; posts.push_back(event | error << 16); } };
                const short r = fds[i].revents;
                if (s.connecting && r & (POLLOUT | POLLERR | POLLHUP)) {
                    int e = 0; socklen_t n = sizeof e;
                    getsockopt(s.fd, SOL_SOCKET, SO_ERROR, &e, &n);
                    s.connecting = false;
                    raise(FD_CONNECT, wsa_error(e));
                    if (!e) raise(FD_WRITE);
                } else if (s.listening) { if (r & POLLIN) raise(FD_ACCEPT); }
                else {
                    if (r & (POLLIN | POLLHUP | POLLERR)) {
                        char c;
                        const ssize_t n = s.datagram ? 1 : ::recv(s.fd, &c, 1, MSG_PEEK | MSG_DONTWAIT);
                        if (n > 0) raise(FD_READ);
                        else if (n == 0) raise(FD_CLOSE);
                        else if (errno != EAGAIN) raise(FD_CLOSE); // without the error: the DLL (0x10001020) only logs a failed close and never cleans up
                    }
                    if (r & POLLOUT) raise(FD_WRITE);
                }
            }
            for (const uint32_t l : posts) post_message(hwnd, message, ids[i], l);
        }
    }
}

uint32_t add(Socket s) { std::lock_guard l(g_mutex); const uint32_t id = g_next++; g_sockets[id] = s; return id; }

uint32_t ws_WSAStartup(uint32_t, uint8_t* data) { std::memset(data, 0, 398); data[0] = data[2] = 1; data[1] = data[3] = 1; return 0; }
uint32_t ws_WSACleanup() { return 0; }
uint32_t ws_WSAGetLastError() { return t_error; }
uint32_t ws_socket(uint32_t family, uint32_t type, uint32_t protocol) {
    const int fd = ::socket(int(family), int(type) | SOCK_CLOEXEC, int(protocol));
    if (fd < 0) return uint32_t(fail());
    if (type == SOCK_STREAM) { const int on = 1; setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &on, sizeof on); } // orders are small and wait for each other
    return add({.fd = fd, .datagram = type == SOCK_DGRAM});
}
uint32_t ws_closesocket(uint32_t s) {
    int fd;
    { std::lock_guard l(g_mutex); const auto it = g_sockets.find(s); if (it == g_sockets.end()) return uint32_t(fail(ENOTSOCK)); fd = it->second.fd; g_sockets.erase(it); }
    ::shutdown(fd, SHUT_RDWR); // wakes a guest thread that is blocked in recvfrom, as closing does on Windows
    ::close(fd);
    return 0;
}
int32_t ws_bind(uint32_t s, const sockaddr* a, int32_t n) { return ::bind(fd_of(s), a, socklen_t(n)) ? fail() : 0; }
int32_t ws_listen(uint32_t s, int32_t n) {
    if (::listen(fd_of(s), n)) return fail();
    { std::lock_guard l(g_mutex); g_sockets[s].listening = true; }
    enable(s, FD_ACCEPT);
    return 0;
}
uint32_t ws_accept(uint32_t s, sockaddr* a, int32_t* n) {
    socklen_t len = n ? socklen_t(*n) : 0;
    const int listener = fd_of(s);
    if (const int mode = fcntl(listener, F_GETFL); mode >= 0 && !(mode & O_NONBLOCK)) wait_ready(s, listener, POLLIN, -1);
    if (has_exited()) return uint32_t(fail(EINTR));
    const int fd = ::accept4(listener, a, n ? &len : nullptr, SOCK_CLOEXEC);
    if (fd < 0) { const auto r = uint32_t(fail()); enable(s, FD_ACCEPT); return r; }
    if (n) *n = int32_t(len);
    const int on = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &on, sizeof on);
    Socket child{.fd = fd};
    { std::lock_guard l(g_mutex); const Socket& p = g_sockets[s]; child.hwnd = p.hwnd; child.message = p.message; child.events = p.events; }
    if (child.events) { int non = 1; ioctl(fd, FIONBIO, &non); }
    const uint32_t id = add(child);
    enable(s, FD_ACCEPT);
    return id;
}
int32_t ws_connect(uint32_t s, const sockaddr* a, int32_t n) {
    const int r = ::connect(fd_of(s), a, socklen_t(n));
    const int e = errno;
    { std::lock_guard l(g_mutex); if (const auto it = g_sockets.find(s); it != g_sockets.end()) { it->second.connecting = r != 0 && e == EINPROGRESS; it->second.disabled = 0; if (r == 0) it->second.connecting = it->second.events & FD_CONNECT; } }
    enable(s, 0);
    return r ? fail(e) : 0;
}
int32_t ws_getsockname(uint32_t s, sockaddr* a, int32_t* n) { socklen_t len = socklen_t(*n); if (::getsockname(fd_of(s), a, &len)) return fail(); *n = int32_t(len); return 0; }
int32_t ws_ioctlsocket(uint32_t s, uint32_t command, uint32_t* value) {
    int v = int(*value);
    const unsigned long request = command == 0x8004667e ? FIONBIO : command == 0x4004667f ? FIONREAD : 0;
    if (!request) return fail(EINVAL);
    if (ioctl(fd_of(s), request, &v)) return fail();
    if (request == FIONREAD) *value = uint32_t(v);
    return 0;
}
// The DLL ignores how many bytes were moved (0x10001480, 0x100014b0) and takes everything but an error for a complete
// message. A short transfer would shift the stream for good, so finish what has begun.
int32_t ws_recv(uint32_t s, void* to, int32_t n, uint32_t flags) {
    const int fd = fd_of(s);
    ssize_t r = ::recv(fd, to, size_t(n), int(flags & 2));
    int e = errno;
    if (r > 0 && r < n && !(flags & 2) && is_stream(s)) {
        while (r < n) {
            if (!wait_ready(s, fd, POLLIN, 2000)) { r = -1; e = ETIMEDOUT; break; }
            const ssize_t more = ::recv(fd, static_cast<char*>(to) + r, size_t(n - r), MSG_DONTWAIT);
            if (more > 0) r += more;
            else if (more == 0) { r = -1; e = ECONNRESET; break; }
            else if (errno != EAGAIN && errno != EINTR) { r = -1; e = errno; break; }
        }
    }
    enable(s, FD_READ);
    return r < 0 ? fail(e) : int32_t(r);
}
int32_t ws_send(uint32_t s, const void* from, int32_t n, uint32_t) {
    const int fd = fd_of(s);
    int32_t done = 0;
    while (done < n) {
        const ssize_t r = ::send(fd, static_cast<const char*>(from) + done, size_t(n - done), MSG_NOSIGNAL);
        if (r >= 0) { done += int32_t(r); continue; }
        if (errno == EINTR) continue;
        if (errno != EAGAIN) return fail();
        if (!wait_ready(s, fd, POLLOUT, 2000)) return fail(ETIMEDOUT);
    }
    return done;
}
int32_t ws_recvfrom(uint32_t s, void* to, int32_t n, uint32_t flags, sockaddr* a, int32_t* len) {
    socklen_t k = len ? socklen_t(*len) : 0;
    const int fd = fd_of(s);
    ssize_t r;
    pollfd p{fd, POLLIN, 0};
    int blocking = fcntl(fd, F_GETFL);
    if (blocking >= 0 && !(blocking & O_NONBLOCK)) while (!has_exited() && fd_of(s) == fd && poll(&p, 1, 200) == 0) {} // interruptible when the game ends
    r = ::recvfrom(fd, to, size_t(n), int(flags & 2) | MSG_DONTWAIT, a, len ? &k : nullptr);
    const int e = errno;
    if (len && r >= 0) *len = int32_t(k);
    enable(s, FD_READ);
    return r < 0 ? fail(e) : int32_t(r);
}
int32_t ws_sendto(uint32_t s, const void* from, int32_t n, uint32_t, const sockaddr* a, int32_t len) {
    const int fd = fd_of(s);
    const ssize_t r = ::sendto(fd, from, size_t(n), MSG_NOSIGNAL, a, socklen_t(len));
    if (r >= 0) return int32_t(r);
    const int e = errno;
    sockaddr_in to{};
    if (len >= int32_t(sizeof to)) std::memcpy(&to, a, sizeof to);
    if (e != ENETUNREACH || to.sin_family != AF_INET || to.sin_addr.s_addr != INADDR_BROADCAST) return fail(e);
    // No default route, e.g. a cable between two computers: use each network's own broadcast address, and this computer.
    bool sent = false;
    const auto send_to = [&](in_addr address) { to.sin_addr = address; sent |= ::sendto(fd, from, size_t(n), MSG_NOSIGNAL, reinterpret_cast<sockaddr*>(&to), sizeof to) >= 0; };
    ifaddrs* list = nullptr;
    if (getifaddrs(&list) == 0) {
        for (const ifaddrs* i = list; i; i = i->ifa_next)
            if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET && i->ifa_flags & IFF_UP && i->ifa_flags & IFF_BROADCAST && i->ifa_broadaddr) send_to(reinterpret_cast<const sockaddr_in*>(i->ifa_broadaddr)->sin_addr);
        freeifaddrs(list);
    }
    send_to({htonl(INADDR_LOOPBACK)});
    return sent ? n : fail(e);
}
int32_t ws_setsockopt(uint32_t s, int32_t level, int32_t name, const void* value, int32_t n) {
    if (level != 0xffff) return 0;
    int option;
    switch (name) {
    case 4: option = SO_REUSEADDR; break; case 8: option = SO_KEEPALIVE; break; case 0x20: option = SO_BROADCAST; break; case 0x80: {
        linger l{};
        std::memcpy(&l.l_onoff, value, 2); // two 16-bit fields on Windows
        l.l_onoff &= 0xffff;
        if (n >= 4) l.l_linger = static_cast<const uint16_t*>(value)[1];
        return ::setsockopt(fd_of(s), SOL_SOCKET, SO_LINGER, &l, sizeof l) ? fail() : 0;
    }
    case 0x1001: option = SO_SNDBUF; break; case 0x1002: option = SO_RCVBUF; break;
    default: return 0;
    }
    int v = 0;
    std::memcpy(&v, value, size_t(std::min(n, 4)));
    return ::setsockopt(fd_of(s), SOL_SOCKET, option, &v, sizeof v) ? fail() : 0;
}
int32_t ws_shutdown(uint32_t s, int32_t how) { return ::shutdown(fd_of(s), how) ? fail() : 0; }
uint32_t ws_htons(uint32_t v) { return htons(uint16_t(v)); }
uint32_t ws_inet_addr(const char* s) { return ::inet_addr(s); }
addr ws_inet_ntoa(uint32_t a) {
    static const addr buffer = alloc(16);
    const in_addr in{a};
    inet_ntop(AF_INET, &in, ptr<char>(buffer), 16);
    return buffer;
}
int32_t ws_WSAAsyncSelect(uint32_t s, uint32_t hwnd, uint32_t message, uint32_t events) {
    {
        std::lock_guard l(g_mutex);
        const auto it = g_sockets.find(s);
        if (it == g_sockets.end()) return fail(ENOTSOCK);
        int on = 1;
        ioctl(it->second.fd, FIONBIO, &on);
        it->second.hwnd = hwnd; it->second.message = message; it->second.events = events; it->second.disabled = 0;
        if (g_wake < 0) { g_wake = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK); std::thread(watch).detach(); }
    }
    enable(s, 0);
    return 0;
}
// The DLL finds its own address and other hosts by name.
struct HostEnt { addr name, aliases; uint16_t type, length; addr list; };
addr ws_gethostbyname(const char* name) {
    static const addr block = alloc(512);
    in_addr in{};
    char own[256]{};
    gethostname(own, sizeof own - 1);
    if (!name || !*name || std::strcmp(name, own) == 0) { // the address other computers see: that of the default route
        const int fd = ::socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
        sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons(9); a.sin_addr.s_addr = htonl(0x0a000001);
        socklen_t n = sizeof a;
        if (::connect(fd, reinterpret_cast<sockaddr*>(&a), sizeof a) == 0 && ::getsockname(fd, reinterpret_cast<sockaddr*>(&a), &n) == 0) in = a.sin_addr;
        else in.s_addr = htonl(INADDR_LOOPBACK);
        ::close(fd);
    } else if (!inet_aton(name, &in)) { t_error = 11001; return 0; }
    const std::string shown = std::string(name ? name : own).substr(0, 255);
    std::memcpy(ptr<char>(block + 64), shown.c_str(), shown.size() + 1);
    ref<HostEnt>(block) = {block + 64, block + 48, 2, 4, block + 32};
    ref<addr>(block + 32) = block + 56; ref<addr>(block + 36) = 0; ref<addr>(block + 48) = 0;
    ref<uint32_t>(block + 56) = in.s_addr;
    return block;
}
int32_t ws_gethostname(char* out, int32_t n) { return ::gethostname(out, size_t(n)) ? fail() : 0; }
} // namespace

void register_winsock() {
#define O(n, fn) export_ordinal("wsock32", n, stdcall_thunk<ws_##fn>(#fn))
    O(1, accept); O(2, bind); O(3, closesocket); O(4, connect); O(6, getsockname); O(9, htons); O(10, inet_addr); O(11, inet_ntoa); O(12, ioctlsocket); O(13, listen); O(15, htons);
    O(16, recv); O(17, recvfrom); O(19, send); O(20, sendto); O(21, setsockopt); O(22, shutdown); O(23, socket); O(52, gethostbyname); O(57, gethostname); O(101, WSAAsyncSelect);
    O(111, WSAGetLastError); O(115, WSAStartup); O(116, WSACleanup);
#undef O
    export_symbol("wsock32", "gethostbyname", stdcall_thunk<ws_gethostbyname>("gethostbyname"));
    export_symbol("wsock32", "gethostname", stdcall_thunk<ws_gethostname>("gethostname"));
}
} // namespace hgn::win32
