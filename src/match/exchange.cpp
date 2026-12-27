// The original can also trace every step into Debug.txt. That is left out.
#include "match/exchange.h"
#include "base/memory.h"
#include "match/checks.h"
#include "match/incoming.h"
#include "net/program.h"

namespace hgn::match {
namespace {
constexpr uint32_t kFirstBuffer = 0x400;
constexpr char kOrders = 5, kDelay = 4;           // kinds of messages

template <class T> T* make() {
    T* const p = guest::ptr<T>(base::allocate(sizeof(T)));
    std::memset(static_cast<void*>(p), 0, sizeof(T));
    return p;
}
template <class T> void dispose(T* p) { guest::free(guest::to_guest(p)); }
Entry* entry(OrderPackage* order, bool own) {
    Entry* const e = make<Entry>();
    e->order = {guest::to_guest(order)};
    e->own = own;
    return e;
}
void append(Ptr<Entry>& first, Ptr<Entry>& last, Entry* e) {
    const Ptr<Entry> p{guest::to_guest(e)};
    if (!first) first = p;
    if (last) last->next = p;
    last = p;
}

// ---- messages -------------------------------------------------------------------------------------------
#pragma pack(push, 1)
struct Head { char kind; int32_t step, count; };
struct OrderHead { logic::OrderKind kind; int32_t size; };
struct DelayMessage { char kind; int32_t delay; };
#pragma pack(pop)
static_assert(sizeof(Head) == 9 && sizeof(OrderHead) == 6);

int32_t bytes_of(const OrderPackage* p) { return int32_t(sizeof(OrderHead)) + (p ? p->size : 0); }

class OrdersMessage {                             // written into a buffer that is kept for the next one
public:
    OrdersMessage(Ptr<uint8_t>& buffer, uint32_t& capacity, int32_t bytes, Head head) {
        const uint32_t needed = uint32_t(bytes) + sizeof(Head);
        // The original forgets the head when it looks whether the first buffer is large enough, and writes past its end.
        if (capacity < uint32_t(bytes) || !buffer || guest::alloc_size(buffer.value) < needed) {
            if (buffer) guest::free(buffer.value);
            buffer = {base::allocate(needed)};
            capacity = uint32_t(bytes);
        }
        start_ = at_ = buffer.get();
        put(&head, sizeof head);
    }
    void add(const OrderPackage* p) {
        const OrderHead head = p ? OrderHead{p->kind, p->size} : OrderHead{};
        put(&head, sizeof head);
        if (p) put(p->data.get(), size_t(p->size));
    }
    std::span<const char> bytes() const { return {reinterpret_cast<const char*>(start_), size_t(at_ - start_)}; }
private:
    void put(const void* from, size_t n) { if (n) std::memcpy(at_, from, n); at_ += n; }
    uint8_t *start_, *at_;
};

// The orders of a step behind the kind of the message. False: the connection has ended, or it had to.
bool take_orders(net::Connection& c, Steps& steps, int32_t& last_received) {
    int32_t number, count;
    if (!take(c, number)) return false;
    steps.select(number);
    last_received = number;
    if (!take(c, count)) return false;
    for (int32_t i = 0; i < count; ++i) {
        OrderHead head;
        if (!take(c, head)) return false;
        OrderPackage* order = nullptr;
        if (head.size) {
            if (head.size < 0 || head.size > kLongestOrder) {
                complain(c, "an order with a length");
                c.cut_off();                      // where the next message begins is not known any more
                return false;
            }
            std::string content(size_t(head.size), 0);
            if (!c.receive(content)) return false;
            if (acceptable_order(head.kind, content)) {
                order = make<OrderPackage>();
                order->create(head.kind, content.data(), head.size);
            } else complain(c, "an order");       // nothing in its place: every computer gets the same from the host
        }
        steps.add(entry(order, false));
    }
    return true;
}
} // namespace

// ---- steps ----------------------------------------------------------------------------------------------
Step* Steps::find_or_add(int32_t number) {
    Step* s = first.get();
    while (s && s->number != number) s = s->next.get();
    if (s) return s;
    s = make<Step>();
    s->number = number;
    const Ptr<Step> p{guest::to_guest(s)};
    if (first) last->next = p;
    else first = p;
    last = p;
    return s;
}
void Steps::add(Entry* e) {
    ++current->count;
    current->bytes += bytes_of(e->order.get());
    append(current->first, current->last, e);
}
void Steps::drop_first() {
    Step* const s = first.get();
    if (!s) return;
    first = s->next;
    dispose(s);
}

// ---- all kinds ------------------------------------------------------------------------------------------
void Exchange::init(addr virtual_table) {
    table = virtual_table;
    callbacks.start = 0;
    running = false;
}
void Exchange::begin(const Callbacks& c) {
    callbacks = c;
    port::Original<void()>::call(callbacks.start, port::Convention::Cdecl);
    running = true;
}
void Exchange::carry_out(const Entry* e, int32_t number) {
    if (e->order) port::Original<void(OrderPackage*, int32_t)>::call(callbacks.order, port::Convention::Cdecl, e->order.get(), number);
}

template <class T, class... A> T* new_exchange(A... args) { return guest::ptr<T>(base::allocate(sizeof(T)))->init(args...); }
template LocalExchange* new_exchange<LocalExchange>(addr);
template HostExchange* new_exchange<HostExchange>(addr, uint32_t, int32_t);
template GuestExchange* new_exchange<GuestExchange>(addr, uint32_t);

// ---- one player -----------------------------------------------------------------------------------------
LocalExchange* LocalExchange::init(addr virtual_table) {
    Exchange::init(virtual_table);
    first = last = {};
    return this;
}
void LocalExchange::add(OrderPackage* p) {
    Entry* const e = guest::ptr<Entry>(base::allocate(sizeof(Entry)));
    e->order = {guest::to_guest(p)};
    e->next = {};                                 // e->own is not used here, and the original does not set it
    append(first, last, e);
}
bool LocalExchange::step(int32_t number) {
    while (Entry* const e = first.get()) {        // carrying out may add more
        first = e->next;
        port::Original<void(OrderPackage*, int32_t)>::call(callbacks.order, port::Convention::Cdecl, e->order.get(), number);
        logic::delete_package(e->order.get());
        dispose(e);
    }
    first = last = {};
    return true;
}
int32_t LocalExchange::forget() {
    int32_t count = 0;
    for (; Entry* const e = first.get(); ++count) {
        first = e->next;
        logic::delete_package(e->order.get());
        dispose(e);
    }
    last = {};
    return count;
}

// ---- host -----------------------------------------------------------------------------------------------
HostExchange* HostExchange::init(addr virtual_table, uint32_t server_, int32_t delay_) {
    Exchange::init(virtual_table);
    server = server_;
    first = last = {};
    incoming = ready = {};
    player_count = 1;
    buffer = {};
    capacity = 0xffffffff;
    delay = delay_;
    last_received = delay_after_leaving = 0;
    return this;
}
bool HostExchange::add_player(const Player& p) {
    if (player_count == kPlayers) return false;
    players[player_count++] = p;
    return true;
}
void HostExchange::remove_player(const Player& p) {
    int32_t i = 0;
    while (i < kPlayers && !(players[i] == p)) ++i;
    if (i == kPlayers) return;
    for (; i + 1 < kPlayers; ++i) players[i] = players[i + 1];
    --player_count;
    delay_after_leaving = delay;
}
void HostExchange::start(const Callbacks* c) {
    first = last = {};
    buffer = {base::allocate(kFirstBuffer)};
    capacity = kFirstBuffer;
    last_received = delay_after_leaving = 0;
    begin(*c);
    const DelayMessage message{kDelay, delay};
    if (const auto s = net::program().servers.get(server)) s->send_to_all({reinterpret_cast<const char*>(&message), sizeof message});
}
void HostExchange::add(OrderPackage* p) { append(first, last, entry(p, true)); }
bool HostExchange::step(int32_t number, int32_t& previous) {
    if (number != previous) {                     // a step that has to wait is asked for again
        send_own(number);
        previous = number;
    }
    return carry_out_due(number);
}
void HostExchange::send_own(int32_t number) {
    Entry* e = first ? first.get() : entry(nullptr, false);
    incoming.select(number);
    while (e) {
        Entry* const next = e->next.get();
        incoming.add(e);
        e = next;
    }
    incoming.player_done();
    first = last = {};
    send_complete();
}
void HostExchange::send_complete() {
    const Step* const step = incoming.complete(player_count);
    if (!step) return;
    OrdersMessage message(buffer, capacity, step->bytes, {kOrders, step->number, step->count});
    ready.select(step->number);
    for (Entry* e = step->first.get(); e;) {
        Entry* const next = e->next.get();
        message.add(e->order.get());
        ready.add(e);
        e = next;
    }
    if (const auto s = net::program().servers.get(server)) s->send_to_all(message.bytes());
    incoming.drop_first();
}
bool HostExchange::carry_out_due(int32_t number) {
    const Step* const step = ready.first.get();
    if (!step) return false;
    if (step->number + delay != number) return true;
    for (Entry* e = step->first.get(); e;) {
        carry_out(e, step->number);
        Entry* const next = e->next.get();
        logic::delete_package(e->order.get());
        if (!e->own) dispose(e);                  // the original never gives its own ones back; free them when it is gone
        e = next;
    }
    ready.drop_first();
    return true;
}
void HostExchange::receive(uint32_t connection) {
    const auto c = net::program().connections.get(connection);
    if (!c || !take_orders(*c, incoming, last_received)) return;
    incoming.player_done();
    send_complete();
}

// ---- guest ----------------------------------------------------------------------------------------------
GuestExchange* GuestExchange::init(addr virtual_table, uint32_t connection_) {
    Exchange::init(virtual_table);
    connection = connection_;
    first = last = {};
    bytes = count = 0;
    buffer = {};
    capacity = 0xffffffff;
    delay = last_received = 0;
    ready = {};
    return this;
}
void GuestExchange::start(const Callbacks* c) {
    first = last = {};
    bytes = count = 0;
    capacity = kFirstBuffer;
    buffer = {base::allocate(kFirstBuffer)};
    delay = last_received = 0;
    begin(*c);
}
void GuestExchange::add(OrderPackage* p) {
    append(first, last, entry(p, true));
    ++count;
    bytes += bytes_of(p);
}
bool GuestExchange::step(int32_t number, int32_t& previous) {
    if (number != previous) {
        send_own(number);
        previous = number;
    }
    return carry_out_due(number);
}
void GuestExchange::send_own(int32_t number) {
    if (!first) {
        first = {guest::to_guest(entry(nullptr, false))};
        count = 1;
        bytes = bytes_of(nullptr);
    }
    OrdersMessage message(buffer, capacity, bytes, {kOrders, number, count});
    while (Entry* const e = first.get()) {
        first = e->next;
        message.add(e->order.get());
        logic::delete_package(e->order.get());    // his own orders come back from the host
        dispose(e);
    }
    if (const auto c = net::program().connections.get(connection)) c->write(message.bytes());
    first = last = {};
    count = bytes = 0;
}
bool GuestExchange::carry_out_due(int32_t number) {
    const Step* const step = ready.first.get();
    if (!step) return !delay || number < last_received + delay; // nothing is due yet, or the host is late
    if (step->number + delay != number) return true;
    for (Entry* e = step->first.get(); e;) {
        carry_out(e, step->number);
        Entry* const next = e->next.get();
        logic::delete_package(e->order.get());
        dispose(e);
        e = next;
    }
    ready.drop_first();
    return true;
}
void GuestExchange::receive(uint32_t connection_) {
    if (const auto c = net::program().connections.get(connection_)) take_orders(*c, ready, last_received);
}
} // namespace hgn::match
