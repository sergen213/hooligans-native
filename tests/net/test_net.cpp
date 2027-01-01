// Network games without anything of the original.
#include "net/search.h"
#include "net/server.h"
#include "peer.h"
#include <atomic>
#include <chrono>
#include <deque>
#include <gtest/gtest.h>
#include <latch>
using namespace hgn::net;
using namespace hgn::net::test;

namespace {
std::string text(const Packet& p) { return p.data(); }

TEST(Packets, Texts) {
    EXPECT_EQ(text(search_packet()), "XIIIConnection|0.01|0");
    EXPECT_EQ(text(join_packet(50000)), "XIIIConnection|0.01|1|50000");
    EXPECT_EQ(text(answer_packet("Al", "map 2")), "XIIIConnection|0.01|Al|map 2");
    EXPECT_EQ(text(greeting_packet()), "XIIIConnection|0.01|ServerToClientConnect");
}
TEST(Packets, AnswerNeverLeavesThePacket) {
    const Packet p = answer_packet(std::string(300, 'x'), "info");
    EXPECT_EQ(p.back(), 0);
    EXPECT_EQ(text(p).size(), 255u);
}
TEST(Packets, BrokenRequestsAreNoRequests) {
    const auto kind = [](std::string_view s) { const auto r = read_request(s); return r ? int(r->kind) : -1; };
    EXPECT_EQ(kind(""), -1);
    EXPECT_EQ(kind("||||"), -1);
    EXPECT_EQ(kind("XIIIConnection|0.01"), -1);
    EXPECT_EQ(kind("XIIIConnection|0.01|1"), -1);  // no port
    EXPECT_EQ(kind(std::string(256, 'x')), -1);    // no end
    EXPECT_EQ(kind("XIIIConnection|0.01|1|77"), 1);
}

TEST(Packets, HostsThatTheProgramCannotShowAreLeftOut) {
    const auto shown = [](const std::string& rest) {
        std::string packet = "XIIIConnection|0.01|" + rest;
        packet.resize(256, 'x');                   // also without an end
        packet[std::min<size_t>(20 + rest.size(), 255)] = rest.size() > 235 ? 'x' : 0;
        const auto a = read_answer(packet);
        return a ? a->name + '|' + a->info : "nothing";
    };
    EXPECT_EQ(shown("2~SMALL BRAWL~0~1|BULCH"), "2~SMALL BRAWL~0~1|BULCH");
    EXPECT_EQ(shown(" ~SMALL BRAWL~3~4|BULCH"), " ~SMALL BRAWL~3~4|BULCH"); // a running game
    EXPECT_EQ(shown("2~SMALL BRAWL~4~1|BULCH"), "nothing"); // there are four kinds of games
    EXPECT_EQ(shown("2~SMALL BRAWL~-1~1|BULCH"), "nothing");
    EXPECT_EQ(shown("2~SMALL BRAWL~99999999999999999999~1|BULCH"), "nothing");
    EXPECT_EQ(shown("2~SMALL BRAWL~0|BULCH"), "nothing");
    EXPECT_EQ(shown("NETWORK ERROR|BULCH"), "nothing");
    EXPECT_EQ(shown("2~SMALL BRAWL~0~1"), "nothing");
    EXPECT_EQ(shown(""), "nothing");
    EXPECT_EQ(shown(std::string(300, 'a')), "nothing");
}
TEST(Packets, TextsOfAHostFitIntoTheProgram) { // 32 and 14 bytes; the address ends the second
    const auto a = read_answer("XIIIConnection|0.01|222~" + std::string(80, 'L') + "~  0000003~" + std::string(40, '4') + '|' + std::string(90, 'P'));
    ASSERT_TRUE(a);
    EXPECT_EQ(a->name, "2~" + std::string(25, 'L') + "~3~4");
    EXPECT_EQ(a->name.size(), 31u);
    EXPECT_EQ(a->info, std::string(14, 'P'));
    for (const size_t length : {25u, 26u}) {      // the longest that is not cut, and one more
        const auto b = read_answer("XIIIConnection|0.01|2~" + std::string(length, 'L') + "~0~1|" + std::string(length - 11, 'P'));
        ASSERT_TRUE(b);
        EXPECT_EQ(b->name, "2~" + std::string(25, 'L') + "~0~1");
        EXPECT_EQ(b->info, std::string(14, 'P'));
    }
}

TEST(Packets, TextsAreNoFormats) {
    for (const char* s : {"100%", "100 % ", "50% off", "a%%", "%", ""}) EXPECT_TRUE(is_printable(s)) << s;
    for (const char* s : {"%s", "%%s", "100% sure", "%n", "%hn", "%ls", "%*d", "%99999999d", "%.500f", "%-+ #0s", "% 5", "%d%d%S"}) EXPECT_FALSE(is_printable(s)) << s;
    EXPECT_FALSE(read_answer("XIIIConnection|0.01|2~L%s~0~1|P"));
    EXPECT_FALSE(read_answer("XIIIConnection|0.01|2~L~0~1|%n"));
}

// Takes the part of the game: its own thread is the one that calls run().
class Network : public testing::Test {
protected:
    void SetUp() override { if (!g_private_network) GTEST_SKIP() << kNeedsNetwork; }
    void TearDown() override { // connections must go before the loop
        joined_.reset();
        std::deque<Loop::Task> rest;
        { std::lock_guard lock(mutex_); rest.swap(tasks_); }
    }
    bool run(const std::function<bool()>& until, int ms = 3000) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
        while (!until()) {
            if (std::chrono::steady_clock::now() > end) return false;
            Loop::Task task;
            { std::lock_guard lock(mutex_); if (!tasks_.empty()) { task = std::move(tasks_.front()); tasks_.pop_front(); } }
            if (task) task();
            else std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        return true;
    }
    std::vector<std::jthread> threads_;
    std::mutex mutex_;
    std::deque<Loop::Task> tasks_;
    std::atomic<bool> ended_{false};
    Loop loop_{{[this](Loop::Task t) { threads_.emplace_back(std::move(t)); },
                [this](Loop::Task t) { std::lock_guard lock(mutex_); tasks_.push_back(std::move(t)); }, [this] { return ended_.load(); }}};

    std::shared_ptr<Connection> joined_;
    std::atomic<bool> greeted_{false};
    Server::Handlers host(Connection::Event received = [](Connection&) {}, Connection::Event closed = [](Connection&) {}) {
        return {[this](Connection& c) { joined_ = c.shared_from_this(); greeted_ = true; return true; }, {received, closed}};
    }
    Peer guest_of(uint16_t port) {
        const Peer door(SOCK_STREAM), question(SOCK_DGRAM);
        EXPECT_TRUE(door.bind(0) && door.listen());
        question.send_to(port, "XIIIConnection|0.01|1|" + std::to_string(door.port()));
        Peer p = door.accept();
        EXPECT_EQ(p.receive(256).substr(0, 41), "XIIIConnection|0.01|ServerToClientConnect");
        EXPECT_TRUE(run([&] { return greeted_.exchange(false); }));
        return p;
    }
};

TEST_F(Network, ALateRestOfAMessageIsNotLost) {
    std::string got;
    int refused = 0;
    const auto server = Server::open(loop_, 0, host([&](Connection& c) {
        char b[8];
        if (c.read(b)) got.assign(b, 8);
        else ++refused;
    }));
    const Peer guest = guest_of(kFirstPort);
    guest.send("123");
    ASSERT_TRUE(run([&] { return refused > 0; }, 5000));
    guest.send("45678");
    ASSERT_TRUE(run([&] { return !got.empty(); }));
    EXPECT_EQ(got, "12345678");
}
TEST_F(Network, AGuestThatCannotBeReachedDisturbsNobody) {
    const auto server = Server::open(loop_, 0, host());
    const Peer question(SOCK_DGRAM);
    question.send_to(kFirstPort, "XIIIConnection|0.01|1|1"); // nobody listens there
    question.send_to(kFirstPort, "XIIIConnection|0.01|0");
    EXPECT_EQ(question.packet(), "256:XIIIConnection|0.01|<noname>|");
}
TEST_F(Network, ClosedServerTakesNobodyAndSaysGoodbye) {
    bool closed = false;
    auto server = Server::open(loop_, 0, host([](Connection&) {}, [&](Connection&) { closed = true; }));
    Peer guest = guest_of(kFirstPort);
    server->close();
    EXPECT_EQ(guest.receive(1), "+end");
    EXPECT_TRUE(Peer(SOCK_DGRAM).bind(kFirstPort));
    server.reset();                               // the guest's goodbye comes after the server has gone
    guest.close();
    EXPECT_TRUE(run([&] { return closed; }));
    char b[1];
    EXPECT_FALSE(joined_->read(b));
    EXPECT_FALSE(joined_->write(b));
}
TEST_F(Network, CloseWaitsForTheGuestBeingGreeted) {
    std::latch resume{1};
    Server::Handlers handlers{[&](Connection& c) {
        joined_ = c.shared_from_this();
        greeted_ = true;
        resume.wait();
        return c.write(std::string_view("welcome"));
    }, {[](Connection&) {}, [](Connection&) {}}};
    auto server = Server::open(loop_, kFirstPort, std::move(handlers));
    ASSERT_TRUE(server);
    const Peer guest = guest_of(kFirstPort);
    std::atomic<bool> closed{false};
    std::jthread closer([&] { server->close(); closed = true; });
    const Peer next(SOCK_DGRAM);
    EXPECT_TRUE(run([&] { return next.bind(kFirstPort); })); // close has stopped accepting requests
    EXPECT_FALSE(closed.load());
    resume.count_down();
    closer.join();
    server.reset();
    EXPECT_EQ(guest.receive(8), "welcome+end");
}
TEST_F(Network, JoinedCanCloseItsOwnServer) {
    std::shared_ptr<Server> server;
    Server::Handlers handlers{[&](Connection& c) {
        joined_ = c.shared_from_this();
        server->close();
        greeted_ = true;
        return true;
    }, {[](Connection&) {}, [](Connection&) {}}};
    server = Server::open(loop_, kFirstPort, std::move(handlers));
    ASSERT_TRUE(server);
    const Peer guest = guest_of(kFirstPort);
    server->close();
    EXPECT_EQ(guest.receive(1), "+end");
    EXPECT_TRUE(Peer(SOCK_DGRAM).bind(kFirstPort));
}
TEST_F(Network, WaitingForAHostStopsWhenTheGameEnds) {
    std::jthread quit([&] { std::this_thread::sleep_for(std::chrono::milliseconds(300)); ended_ = true; });
    EXPECT_EQ(Connection::join(loop_, {INADDR_LOOPBACK, 9}, {}), nullptr);
}
TEST_F(Network, AStoppedReaderEndsTheConnectionInsteadOfShiftingIt) {
    bool closed = false;
    const auto server = Server::open(loop_, 0, host([](Connection&) {}, [&](Connection&) { closed = true; }));
    const Peer guest = guest_of(kFirstPort);
    const std::string block(1 << 20, 'x');
    bool sent = true;
    for (int i = 0; sent && i < 64; ++i) sent = joined_->write(block); // nobody reads
    EXPECT_FALSE(sent);
    EXPECT_FALSE(joined_->write(block));
    EXPECT_TRUE(run([&] { return closed; }));
}
} // namespace
