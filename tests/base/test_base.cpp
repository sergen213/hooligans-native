#include "compare/check.h"
// Library functions that recorded missions do not reach: the user's own modules (HGN_GAME_DIR) and our functions run on the same
// made-up objects, and the bridge compares everything that they change. Only calls from here are compared, not what they call.
#include "base/bindings.h"
#include "base/cell.h"
#include "base/engine.h"
#include "base/image.h"
#include "base/list.h"
#include "base/objects.h"
#include "base/page.h"
#include "base/resources.h"
#include "base/stream.h"
#include "compare/machine.h"
#include "runtime/sync.h"
#include "compare/win32/host.h"
#include <algorithm>
#include <cstdlib>
#include <functional>
#include <gtest/gtest.h>
#include <map>
#include <random>
#include <set>
using namespace hgn;
using namespace hgn::base;
using port::addr;
using port::Ptr;

namespace {
class NoHost final : public win32::Host {
    void present(const win32::Frame&) override {}
    void set_cursor(uint32_t) override {}
    void warp_mouse(int, int) override {}
    int message_box(std::string_view, std::string_view, uint32_t) override { return 1; }
} g_host;
std::function<void()> g_body;
uint32_t body(uint32_t) { g_body(); return 0; }
void on_guest(std::function<void()> f) {
    g_body = std::move(f);
    static const addr entry = guest::stdcall_thunk<body>("test body");
    const uint32_t threads[] = {guest::create_thread(entry, 0, 0x100000, false, nullptr)};
    ASSERT_EQ(guest::wait_objects(threads, false, 600000), 0u);
}
struct Function { addr at; port::Convention convention; };
std::map<std::string, std::vector<Function>> g_functions; // "module name"

template <class R = void, class... A> R call(const Library& library, const std::string& name, A... arguments) {
    const auto found = g_functions.find(library.module + (" " + name));
    if (std::getenv("HGN_TEST_TRACE")) std::fprintf(stderr, "%s %s\n", library.module, name.c_str());
    if (found == g_functions.end()) { ADD_FAILURE() << library.module << " has no " << name; if constexpr (std::is_void_v<R>) return; else return R{}; }
    return port::Original<R(A...)>::call(found->second[0].at, found->second[0].convention, arguments...);
}
addr place_of(const Library& library, const std::string& name) { return g_functions.at(library.module + (" " + name))[0].at; }

template <class T> T* room() { return guest::ptr<T>(guest::alloc(sizeof(T))); }
char* chars(const char* text) {
    if (!text) return nullptr;
    char* const p = guest::ptr<char>(guest::alloc(std::strlen(text) + 1));
    std::strcpy(p, text);
    return p;
}

class Base : public testing::Test {
protected:
    static void SetUpTestSuite() {
        const char* const dir = std::getenv("HGN_GAME_DIR");
        if (!dir || !*dir) return;
        guest::use_machine_code();
        guest::install_signal_handlers();
        win32::Options options;
        options.game_dir = dir;
        win32::install(options, g_host);
        std::vector<guest::Module> modules;
        for (const char* const name : {"XIIIGame.dll", "Logix.dll", "XIIIConnection.dll", "Hooligans.exe"}) {
            std::string error;
            const auto m = guest::load_module(std::filesystem::path(dir) / name, std::string_view(name).ends_with("dll"), error);
            ASSERT_TRUE(m) << error;
            modules.push_back(*m);
        }
        port::install(bindings(), port::Mode::Check);
        std::set<addr> registrations;
        for (const port::Binding& b : bindings()) {
            g_functions[b.module + (" " + std::string(b.name))].push_back({port::place(b.module, b.at), b.convention});
            if (std::string_view(b.name).starts_with("register_") && b.module == std::string_view("hooligans")) registrations.insert(b.at);
        }
        on_guest([&] {
            for (int i = 0; i < 2; ++i) guest::call(modules[size_t(i)].entry, {modules[size_t(i)].base, 1, 1});
            // The program itself is not started: only its classes are entered, in the order of its table of initialisers.
            for (addr at = 0x528004; at < 0x52894c; at += 4) if (const addr f = guest::ref<addr>(at); registrations.contains(f)) guest::call(f, {});
        });
        loaded_ = true;
    }
    void SetUp() override { if (!loaded_) GTEST_SKIP() << "HGN_GAME_DIR is not set"; }
    void play(std::function<void()> f) {
        on_guest(std::move(f));
        EXPECT_FALSE(guest::has_exited());
        const port::Total t = port::report();
        EXPECT_EQ(t.different, 0u);
        std::printf("%u functions, %u compared up to now\n", t.functions, t.compared);
    }
    static inline bool loaded_ = false;
};
const Library* const kBoth[] = {&kProgram, &kLogic};
const Library* const kAll[] = {&kProgram, &kLogic, &kPlatform};
const char* const kWords[] = {nullptr, "", "a", "A", "b", "abc", "ABD", "Abc", "abcd", "zz", "[", "\xe4", "\xc4", "0123456789012345678901234567890", "01234567890123456789012345678901"};

// ---- text -----------------------------------------------------------------------------------------------
TEST_F(Base, PlainText) {
    play([] {
        for (const Library* const l : kAll) {
            for (const char* const a : kWords)
                for (const char* const b : kWords) {
                    const int order = call<int>(*l, "compare_text", chars(a), chars(b));
                    EXPECT_EQ(order < 0, call<int>(*l, "compare_text", chars(b), chars(a)) > 0);
                }
            auto* const text = room<Ptr<char>>();
            for (const char* const word : kWords) call<addr>(*l, "set_text", text, chars(word));
            call<addr>(*l, "set_text", text, chars("same"));
            EXPECT_EQ(call<addr>(*l, "set_text", text, text->get()), text->value);
            for (const uint32_t n : {5u, 0u, 40u}) call<addr>(*l, "reserve_text", text, n);
            call<addr>(*l, "set_text", static_cast<Ptr<char>*>(nullptr), chars("x"));
            call<addr>(*l, "reserve_text", static_cast<Ptr<char>*>(nullptr), 3u);
            for (const uint32_t n : {12u, 200u, 0u}) call<addr>(*l, "replace_block", text, n);
            call(*l, "release", text);
        }
        for (const Library* const l : {&kProgram, &kPlatform}) call<char*>(*l, "make_upper", chars("Already \xe4 GROSS z{"));
        call<char*>(kPlatform, "make_lower", chars("Already \xc4 GROSS Z["));
        call<char*>(kProgram, "make_upper", static_cast<char*>(nullptr));
        for (const Library* const l : {&kProgram, &kPlatform}) for (const uint32_t v : {0u, 1u, 5u, 0xf800u, 0xffffffffu}) call<int>(*l, "bit_width", v);
    });
}
TEST_F(Base, GrowingText) {
    play([] {
        for (const Library* const l : kBoth) {
            auto* const t = room<Text>();
            auto* const other = room<Text>();
            call<Text*>(*l, "Text::Text", t);
            for (const char* const word : kWords) {
                call<Text*>(*l, "Text::operator=(char)", t, chars(word));
                call<Text*>(*l, "Text::Text(char)", other, chars(word));
                call<int>(*l, "Text::compare", t, other);
                call(*l, "Text::~Text", other);
            }
            for (const int32_t n : {5, 5, 31, 32, 33, 10, 200, 3, 0, -1, 7}) call<bool>(*l, "Text::resize", t, n);
            call<Text*>(*l, "Text::operator=(char)", t, chars("first"));
            if (l == &kProgram) call<Text*>(*l, "Text::Text(Text)", other, t);
            call<Text*>(*l, "Text::operator=(Text)", other, t);
            if (l == &kLogic) {
                for (const char* const word : {" and", "", " a longer end of the text"}) call<Text*>(*l, "Text::append", t, chars(word));
                EXPECT_STREQ(t->data.get(), "first and a longer end of the text");
            }
            call<Text*>(*l, "Text::clear", t);
            call<Text*>(*l, "Text::operator=(Text)", other, t);
            auto* const block = room<Block>();
            for (const int32_t n : {8, 8, 8, 100, 0, -4, 3}) call<int32_t>(*l, "Block::resize", block, n);
            call<Block*>(*l, "Block::clear", block);
        }
    });
}

// ---- arrays ---------------------------------------------------------------------------------------------
TEST_F(Base, ArraysSearchAndSort) {
    play([] {
        std::mt19937 random(1);
        for (const Library* const l : kBoth) {
            for (int round = 0; round < 60; ++round) {
                auto* const a = room<base::Array>();
                a->step = 1 + round % 20;
                a->compare = a->compare_key = place_of(*l, "compare_text_elements");
                const int32_t n = round < 12 ? round : int32_t(random() % 60);
                for (int32_t i = 0; i < n; ++i) {
                    const int32_t at = int32_t(random() % uint32_t(a->count + 1));
                    ASSERT_TRUE(call<bool>(*l, "Array::insert", a, &a->data, &a->capacity, &a->count, at, 1, a->step, 4));
                    const char word[] = {char('a' + random() % 6), char('a' + random() % 3), 0}; // with equal ones, some only up to the case
                    reinterpret_cast<addr*>(a->data.get())[at] = guest::to_guest(chars(word));
                    if (random() % 2) *guest::ptr<char>(reinterpret_cast<addr*>(a->data.get())[at]) -= 32;
                }
                if (l == &kProgram) call<bool>(*l, "Array::sort", a, a->data.get(), a->count, 4);
                else sort_elements(a->data.get(), uint32_t(a->count), 4, a->compare);
                auto* const index = room<int32_t>();
                auto* const key = room<addr>();
                for (const char* const word : {"", "a", "Bb", "cc", "dA", "fc", "zz"}) {
                    *key = guest::to_guest(chars(word));
                    call<bool>(*l, "Array::find_sorted", a, key, a->data.get(), a->count, 4, index);
                    call<bool>(*l, "Array::find", a, key, a->data.get(), a->count, 4, index);
                    if (l == &kProgram) call<bool>(*l, "Array::find_sorted_key", a, key, a->data.get(), a->count, 4, index);
                }
                call<bool>(*l, "Array::insert", a, &a->data, &a->capacity, &a->count, 0, 0, a->step, 4);
                if (n > 2) call<bool>(*l, "Array::remove", a, &a->data, &a->capacity, &a->count, 1, 2, a->step, 4);
                call<bool>(*l, "Array::resize", a, &a->data, &a->capacity, &a->count, n / 2, a->step, 4);
                call<bool>(*l, "Array::reserve", a, &a->data, &a->capacity, &a->count, 0, a->step, 4);
            }
        }
    });
}
TEST_F(Base, ElementsOfArrays) {
    play([] {
        for (const Library* const l : kBoth) {
            auto* const table = room<addr>();
            auto* const texts = guest::ptr<Text>(guest::alloc(3 * sizeof(Text)));
            for (int i = 0; i < 2; ++i) texts[i].assign("text");
            *table = guest::to_guest(texts);
            for (int i = 0; i < 3; ++i) call(*l, "clear_text_element", table, i, 12);
            auto* const nodes = guest::ptr<addr>(guest::alloc(12));
            for (int i = 0; i < 2; ++i) {
                auto* const n = construct_xiii_node(*l, room<XIIINode>());
                set_text(&n->name, i ? "b" : "a");
                nodes[i] = guest::to_guest(n);
            }
            for (int i = 0; i < 2; ++i)
                for (int k = 0; k < 2; ++k) EXPECT_EQ(call<int>(*l, "compare_object_elements", nodes + i, nodes + k), i - k);
            for (const char* const key : {static_cast<const char*>(nullptr), "a", "b", "c"}) {
                call<int>(*l, "compare_key_with_object", chars(key), nodes);
                call<int>(*l, "compare_key_with_object", chars(key), static_cast<addr*>(nullptr));
            }
            addr* const none = nullptr;
            for (const char* const name : {"compare_object_elements", "compare_text_elements"}) {
                call<int>(*l, name, none, none);
                call<int>(*l, name, none, nodes);
                call<int>(*l, name, nodes, none);
            }
            *table = guest::to_guest(nodes);
            for (int i = 0; i < 3; ++i) call(*l, "destroy_object_element", table, i, 4);
        }
    });
}

// ---- lists ----------------------------------------------------------------------------------------------
TEST_F(Base, Lists) {
    play([] {
        for (const Library* const l : kAll) {
            const auto make_list = [&] { return call<List*>(*l, "List::List", room<List>()); };
            List* const list = make_list();
            std::vector<Node*> nodes;
            for (int i = 0; i < 6; ++i) nodes.push_back(call<Node*>(*l, "List::create_node", list));
            call<Node*>(*l, "List::append", list, static_cast<Node*>(nullptr));
            for (Node* const n : nodes) if (n != nodes[5]) call<Node*>(*l, "List::append", list, n);
            EXPECT_EQ(call<Node*>(*l, "List::append", list, nodes[0]), nodes[0]);
            Node* const none = nullptr;
            if (l != &kLogic) {
                List* const empty = make_list();
                EXPECT_EQ(call<Node*>(*l, "List::insert_before", empty, none, nodes[5]), nodes[5]);
                call<Node*>(*l, "List::remove", empty, nodes[5]);
                EXPECT_EQ(call<Node*>(*l, "List::insert_after", empty, none, nodes[5]), nodes[5]);
                call<Node*>(*l, "List::insert_before", empty, nodes[5], none);
                call<Node*>(*l, "List::insert_before", list, nodes[5], nodes[0]);
                call<Node*>(*l, "List::remove", empty, nodes[5]);
                for (const char* const name : {"List::insert_before", "List::insert_after"})
                    for (Node* const marker : {nodes[0], nodes[2], nodes[4], none, nodes[5]}) {
                        call<Node*>(*l, name, list, marker, nodes[5]);
                        call<Node*>(*l, "List::remove", list, nodes[5]);
                    }
                for (Node* const marker : {nodes[0], nodes[2], nodes[4], nodes[1], none}) {
                    call<Node*>(*l, "List::move_after", list, marker, nodes[1]);
                    if (!nodes[1]->list) list->append(nodes[1]);
                    if (l == &kPlatform) call<Node*>(*l, "List::move_before", list, marker, nodes[3]);
                    if (!nodes[3]->list) list->append(nodes[3]);
                }
            }
            if (l != &kPlatform) for (int i = -1; i < 7; ++i) call<Node*>(*l, "List::at", list, i);
            call<Node*>(*l, "List::remove", list, nodes[2]);
            EXPECT_EQ(call<Node*>(*l, "List::remove", list, nodes[2]), nullptr);
            List* const copy = make_list();
            for (int i = 0; i < 3; ++i) copy->append(copy->create_node());
            EXPECT_TRUE(call<bool>(*l, "List::assign", copy, list));
            EXPECT_EQ(copy->count, list->count);
            EXPECT_FALSE(call<bool>(*l, "List::assign", copy, nodes[2]));
            EXPECT_FALSE(call<bool>(*l, "List::assign", copy, static_cast<Node*>(nullptr)));
            EXPECT_TRUE(call<bool>(*l, "Node::assign", nodes[1], nodes[2]));
            EXPECT_FALSE(call<bool>(*l, "Node::assign", nodes[1], static_cast<Node*>(nullptr)));
            call<const char*>(*l, "Object::class_name", list);
            call(*l, "Node::free", nodes[3]);
            call(*l, "List::clear", list);
            call(*l, "List::free", list);
            for (Object* const o : {static_cast<Object*>(list), static_cast<Object*>(nodes[1]), static_cast<Object*>(nullptr)}) call(*l, "destroy_object", o);
            auto* const data = call<DataNode*>(*l, "DataNode::DataNode", room<DataNode>());
            if (l != &kPlatform) call(*l, "DataNode::set_data", data, 7u);
            call(*l, "Object::~Object", room<Object>());
            call<Object*>(*l, "Object::Object", room<Object>());
            call<int>(*l, "Object::compare", data, 0u);
            if (l == &kLogic) continue;
            List* const data_list = call<List*>(*l, "DataList::DataList", room<List>());
            call<Node*>(*l, "DataList::create_node", data_list);
        }
    });
}
TEST_F(Base, TextNodes) {
    play([] {
        const Library& l = kPlatform;
        List* const list = construct_data_list(l, room<List>());
        TextNode* nodes[4];
        for (int i = 0; i < 4; ++i) {
            nodes[i] = static_cast<TextNode*>(list->append(list->create_node()));
            call<addr>(l, "TextNode::set_text", nodes[i], chars(kWords[i + 3]));
        }
        for (const char* const key : kWords) call<int>(l, "TextNode::compare_key", nodes[1], chars(key));
        for (Object* const other : {static_cast<Object*>(nodes[0]), static_cast<Object*>(nodes[2]), static_cast<Object*>(list), static_cast<Object*>(nullptr)}) {
            call<int>(l, "TextNode::compare", nodes[1], other);
            call<bool>(l, "TextNode::assign", nodes[3], other);
        }
        call(l, "TextNode::free", nodes[0]);
    });
}

// ---- XIIINode and XIIIList ------------------------------------------------------------------------------
XIIINode* named(const Library& l, const char* name, int32_t tag = 0, int32_t id = 0, addr data = 0) {
    XIIINode* const n = construct_xiii_node(l, room<XIIINode>());
    set_text(&n->name, name);
    n->tag = tag;
    n->id = id;
    n->data = data;
    return n;
}
TEST_F(Base, Nodes) {
    play([] {
        for (const Library* const l : kBoth) {
            XIIINode* const none = nullptr;
            XIIINode* const a = call<XIIINode*>(*l, "XIIINode::XIIINode", room<XIIINode>());
            call<XIIINode*>(*l, "XIIINode::create");
            call<addr>(*l, "XIIINode::set_name", a, chars("alpha"));
            call(*l, "XIIINode::set_tag", a, 3);
            call(*l, "XIIINode::set_id", a, 4);
            call(*l, "XIIINode::set_data", a, 5u);
            call<addr>(*l, "XIIINode::load", a);
            a->data = 5;
            XIIINode* const b = named(*l, "beta");
            XIIINode* const nameless = named(*l, nullptr);
            for (Object* const other : {static_cast<Object*>(a), static_cast<Object*>(b), static_cast<Object*>(nameless), construct_object(*l, room<Object>()), static_cast<Object*>(nullptr)}) {
                call<int>(*l, "XIIINode::compare", b, other);
                call<bool>(*l, "XIIIObject::assign", b, other);
            }
            for (XIIINode* const other : {a, nameless}) call<bool>(*l, "XIIINode::do_assign", b, other);
            for (const char* const key : kWords) call<int>(*l, "XIIINode::compare_key", a, chars(key));
            for (const uint32_t data : {5u, 0u}) {
                a->data = data;
                call<addr>(*l, "XIIINode::unload", a);
            }
            a->data = 5;
            call(*l, "XIIINode::do_unload", a);

            XIIIList* const outer = construct_xiii_list(*l, room<XIIIList>());
            XIIIList* lists[3];
            for (XIIIList*& list : lists) outer->append(list = construct_xiii_list(*l, room<XIIIList>()));
            XIIINode* n[4];
            for (int i = 0; i < 4; ++i) lists[1]->append(n[i] = named(*l, kWords[i + 5]));
            for (XIIINode* const marker : {n[0], n[2], n[3], a}) {
                call<XIIINode*>(*l, "XIIINode::move_before", n[1], marker);
                call<XIIINode*>(*l, "XIIINode::move_after", n[1], marker);
            }
            call<XIIINode*>(*l, "XIIINode::move_before", a, n[0]);
            for (const char* const name : {"XIIINode::move_to_first", "XIIINode::move_to_last"}) for (XIIINode* const which : {n[2], a}) call(*l, name, which);
            for (const char* const name : {"XIIINode::move_to_first_list", "XIIINode::move_to_last_list"}) for (XIIINode* const which : {n[2], n[1], a, static_cast<XIIINode*>(outer)}) call(*l, name, which);
            call<bool>(*l, "XIIINode::handle_message", a, 7, b);
            call<bool>(*l, "XIIINode::handle_message", a, 7, none);
            call<bool>(*l, "XIIINode::send_message", a, 7, b);
            call<bool>(*l, "XIIINode::send_message", a, 7, none);
            call(*l, "XIIINode::debug_dump", a, false);
            call(*l, "XIIIList::debug_dump", outer, false);
            call(*l, "XIIIList::dump_fields", outer);
            call(*l, "XIIINode::do_free", n[3]);
            call(*l, "XIIIObject::free", n[0]);
            call(*l, "destroy_object", static_cast<Object*>(outer));
        }
    });
}
TEST_F(Base, NodeLists) {
    play([] {
        for (const Library* const l : kBoth) {
            const auto many = [&](const char* name, std::initializer_list<XIIINode*> markers, XIIIList* list, XIIINode* node) { for (XIIINode* const m : markers) call<XIIINode*>(*l, name, list, m, node); };
            XIIINode* const none = nullptr;
            XIIIList* const list = call<XIIIList*>(*l, "XIIIList::XIIIList", room<XIIIList>());
            call<XIIIList*>(*l, "XIIIList::create");
            XIIINode* n[7];
            for (int i = 0; i < 7; ++i) n[i] = named(*l, kWords[i + 2], i % 3, i, i % 2 ? 100u + uint32_t(i) : 0);
            for (int i = 0; i < 5; ++i) call<XIIINode*>(*l, "XIIIList::append", list, n[i]);
            call<XIIINode*>(*l, "XIIIList::append", list, none);
            for (int i = -1; i < 6; ++i) call<XIIINode*>(*l, "XIIIList::at", list, i);
            for (XIIINode* const x : {n[0], n[4], n[5], none}) {
                call<int32_t>(*l, "XIIIList::index_of", list, x);
                if (l == &kProgram) call<bool>(*l, "XIIIList::contains", list, x);
            }
            for (const char* const name : {"XIIIList::insert_before", "XIIIList::insert_after"}) {
                XIIIList* const empty = construct_xiii_list(*l, room<XIIIList>());
                EXPECT_EQ(call<XIIINode*>(*l, name, empty, none, n[5]), n[5]);
                call<XIIINode*>(*l, "XIIIList::remove", empty, n[5]);
                for (XIIINode* const marker : {n[0], n[2], n[4], n[6], none}) {
                    call<XIIINode*>(*l, name, list, marker, n[5]);
                    call<XIIINode*>(*l, "XIIIList::remove", list, n[5]);
                }
                call<XIIINode*>(*l, name, list, n[0], none);
                call<XIIINode*>(*l, name, list, n[0], n[1]);
            }
            many("XIIIList::move_before", {n[0], n[4], n[2], n[1], n[6], none}, list, n[1]);
            many("XIIIList::move_after", {n[0], n[4], n[2], n[3], n[6], none}, list, n[3]);
            call<XIIINode*>(*l, "XIIIList::move_after", list, n[0], none);
            for (const char* const word : kWords) call<XIIINode*>(*l, "XIIIList::find_name", list, chars(word));
            for (const uint32_t data : {0u, 101u, 103u, 7u}) call<XIIINode*>(*l, "XIIIList::find_data", list, data);
            for (const int32_t id : {0, 3, 6}) call<XIIINode*>(*l, "XIIIList::find_id", list, id);
            call<XIIINode*>(*l, "XIIIList::create_node", list);
            for (const char* const word : {static_cast<const char*>(nullptr), "abc", "new"}) {
                call<XIIINode*>(*l, "XIIIList::create_named", list, chars(word));
                call<XIIINode*>(*l, "XIIIList::add_named", list, chars(word));
            }
            for (const bool unique : {false, true, false}) call<bool>(*l, "XIIIList::set_unique", list, unique);
            for (const char* const word : {"abc", "newer"}) call<XIIINode*>(*l, "XIIIList::add_named", list, chars(word));
            call<bool>(*l, "XIIIList::do_register_object", list, n[6]);
            call<bool>(*l, "XIIIList::do_register_object", list, n[6]);
            call(*l, "XIIIList::do_unregister_object", list, n[6]);
            XIIIObject* const plain = construct_xiii_object(*l, room<XIIIObject>());
            call<bool>(*l, "XIIIList::do_register_object", list, plain);
            call(*l, "XIIIList::do_unregister_object", list, plain);
            call<bool>(*l, "XIIIObject::register_object", list, n[6]);
            call<bool>(*l, "XIIIObject::register_object", plain, n[5]);
            call<bool>(*l, "XIIIObject::on_register_object", plain, n[5], true);
            call<bool>(*l, "XIIIObject::prepare", list, n[6]);
            call(*l, "XIIIList::dereference", list);
            if (l == &kProgram) {
                call<XIIINode*>(*l, "XIIIList::remove_at", list, 2);
                call<XIIINode*>(*l, "XIIIList::remove_at", list, 99);
                for (const char* const name : {"XIIIList::load_all", "XIIIList::raise_tags", "XIIIList::lower_tags", "XIIIList::unload_all", "XIIIList::destroy_tagged"}) call(*l, name, list);
                call<XIIINode*>(*l, "XIIIList::add_loaded", list, chars("nothing to load"));
                call(*l, "XIIIList::populate", list);
            }
            call(*l, "XIIIList::clear", list);
            for (int i = 0; i < 2; ++i) list->append(named(*l, "x"));
            call(*l, "XIIIList::do_deactivate", list);
        }
    });
}
TEST_F(Base, PopulationFailureLooksUpTypeEvenWithoutDebugOutput) {
    play([] {
        XIIIList* const list = construct_xiii_list(kProgram, room<XIIIList>());
        list->name.value = guest::strdup("SyntheticList");
        list->table = guest::alloc((Object::kClassName + 1) * sizeof(addr));
        guest::ptr<addr>(list->table)[Object::kClassName] = guest::make_thunk("count class lookups", [](guest::Call& call) {
            auto* const self = guest::ptr<XIIIList>(call.r.ecx);
            ++self->tag;
            call.r.eax = self->name.value;
        }, 0);
        for (const int32_t step : {-1, 0, 1, 2, 3, 4, 5, 6, 7, 8}) {
            list->tag = 0;
            call(kProgram, "XIIIList::report_population_failure", list, step);
            EXPECT_EQ(list->tag, 1) << step;
        }
        list->tag = 0;
        { ListPopulation normal(list); }
        EXPECT_EQ(list->tag, 0);
        struct Failure {};
        try {
            ListPopulation population(list);
            population.step = 2;
            throw Failure{};
        } catch (const Failure&) {
            EXPECT_EQ(list->tag, 1);
        }
    });
}
TEST_F(Base, CopyOfAListIsNotEndless) {
    play([] { // the original never comes back from this
        XIIIList* const from = construct_xiii_list(kProgram, room<XIIIList>());
        XIIIList* const to = construct_xiii_list(kProgram, room<XIIIList>());
        for (const char* const name : {"a", "b"}) from->append(named(kProgram, name));
        EXPECT_TRUE(XIIIList::Own::do_assign(to, from));
        EXPECT_EQ(to->count, 2);
        EXPECT_STREQ(to->last->name.get(), "b");
    });
}
TEST_F(Base, References) {
    play([] {
        const Library& l = kProgram;
        XIIINode* n[4];
        for (XIIINode*& x : n) x = named(l, "n");
        XIIIObject* const none = nullptr;
        const auto refer = [&](int from, int to) { return call<XIIIObject*>(l, "XIIIObject::refer_to", n[from], static_cast<XIIIObject*>(n[to])); };
        for (const auto& [from, to] : {std::pair{0, 1}, {0, 2}, {2, 1}, {1, 0}, {0, 1}, {3, 3}}) EXPECT_EQ(refer(from, to), n[to]);
        call<XIIIObject*>(l, "XIIIObject::refer_to", n[0], none);
        for (XIIINode* const x : n) call<bool>(l, "XIIIObject::is_referenced", x);
        call(l, "XIIIObject::end_reference_to", n[0], static_cast<XIIIObject*>(n[1]));
        call(l, "XIIIObject::end_reference_to", n[2], static_cast<XIIIObject*>(n[0]));
        call(l, "XIIIObject::end_reference_to", n[0], none);
        for (XIIINode* const x : n) call(l, "XIIIObject::dereference", x);
        for (XIIINode* const x : n) EXPECT_FALSE(x->references);
        call<bool>(l, "XIIIObject::is_referenced", n[0]);
        call<Node*>(l, "ReferenceList::create_node", construct_list(l, room<List>()));
        call(l, "XIIIObject::do_free", n[0]);
    });
}

// ---- random numbers -------------------------------------------------------------------------------------
TEST_F(Base, RandomNumbers) {
    play([] {
        for (const Library* const l : kBoth) {
            for (const uint32_t seed : {0u, 666u, 0x100002au, 0x100002bu, 0xffffffffu}) {
                call<uint32_t>(*l, "seed_random", seed);
                for (const int32_t last : {0, 1, 100, -1, -100, 0x7ffffffe}) call<int32_t>(*l, "random_up_to", last);
                call<double>(*l, "random_fraction");
            }
        }
        for (const auto& [a, b] : {std::pair{0, 10}, {10, 0}, {-5, 5}, {3, 3}, {0, 1}, {1, 0}, {-100, -200}}) {
            call<int32_t>(kProgram, "random_between", a, b);
            call<int32_t>(kProgram, "random_around_middle", a, b);
        }
        call<uint32_t>(kProgram, "random_state");
    });
}

// ---- streams --------------------------------------------------------------------------------------------
XIIIMemoryStream* memory_stream(uint32_t size, uint32_t growth = 0) { // with a block of its own
    XIIIMemoryStream* const s = construct_memory_stream(room<XIIIMemoryStream>());
    s->owns = true;
    s->size = size;
    s->granularity = 8;
    s->growth = growth;
    s->error = StreamError::None;
    EXPECT_TRUE(static_cast<XIIIStream*>(s)->open(8, 0));
    return s;
}
TEST_F(Base, MemoryStreams) {
    play([] {
        const Library& l = kProgram;
        call<XIIIStream*>(l, "XIIIStream::XIIIStream", room<XIIIStream>());
        auto* const s = call<XIIIMemoryStream*>(l, "XIIIMemoryStream::XIIIMemoryStream", room<XIIIMemoryStream>());
        auto* const plain = construct_stream(room<XIIIStream>());
        const addr block = guest::alloc(100);
        auto* const done = room<uint32_t>();
        auto* const buffer = guest::ptr<char>(guest::alloc(200));
        for (int i = 0; i < 200; ++i) buffer[i] = char(i);
        call<bool>(l, "XIIIMemoryStream::do_read", s, buffer, 4u, done);
        call<bool>(l, "XIIIMemoryStream::do_write", s, buffer, 4u, done);
        call<int32_t>(l, "XIIIMemoryStream::do_seek", s, 0, 0);
        EXPECT_TRUE(call<bool>(l, "XIIIMemoryStream::open", s, block, 100u, 4u, 0u));
        call<bool>(l, "XIIIMemoryStream::do_open", s);
        for (const uint32_t n : {10u, 0u, 60u}) call<bool>(l, "XIIIMemoryStream::do_write", s, buffer, n, done);
        for (const uint32_t n : {31u, 30u}) call<bool>(l, "XIIIMemoryStream::do_write", s, buffer, n, done);
        for (const auto& [at, from] : {std::pair{5, 0}, {3, 1}, {-2, 1}, {-10, 2}, {0, 2}, {-200, 1}, {101, 0}, {100, 0}, {4, 3}}) call<int32_t>(l, "XIIIMemoryStream::do_seek", s, at, from);
        for (const uint32_t n : {7u, 200u, 1u}) call<bool>(l, "XIIIMemoryStream::do_read", s, buffer + 100, n, done);
        call<int32_t>(l, "XIIIStream::tell", s);
        for (const int32_t at : {50, 0, -1}) call<int32_t>(l, "XIIIStream::seek", s, at);
        call<bool>(l, "XIIIStream::read", s, buffer, 5u);
        call<bool>(l, "XIIIStream::read_some", s, buffer, 5u, done);
        call<bool>(l, "XIIIStream::write", s, buffer, 5u);
        call<bool>(l, "XIIIStream::write_some", s, buffer, 5u, done);
        call<bool>(l, "XIIIStream::read", s, buffer, 500u);
        for (const char* const name : {"XIIIStream::set_limit", "XIIIStream::set_granularity", "XIIIStream::set_version"})
            for (const uint32_t v : {0u, 77u, 0x80000000u}) {
                call<uint32_t>(l, name, s, v);
                call<uint32_t>(l, name, plain, v);
            }
        for (XIIIStream* const x : {static_cast<XIIIStream*>(s), plain}) call<addr>(l, "XIIIStream::set_name", x, chars("name"));
        for (const uint32_t e : {0u, 1u, 5u}) call<uint32_t>(l, "XIIIStream::set_error", s, e);
        for (const bool good : {false, true}) call<bool>(l, "XIIIStream::check", s, good, 4u);
        call(l, "XIIIStream::set_failed", s, true);
        call<bool>(l, "XIIIStream::do_flush", s);
        call<int32_t>(l, "XIIIStream::do_seek", plain, 1, 0);
        call<uint32_t>(l, "XIIIMemoryStream::set_size", s, 200u);
        call<uint32_t>(l, "XIIIMemoryStream::set_growth", s, 20u);
        call<bool>(l, "XIIIStream::close", s);
        call<bool>(l, "XIIIStream::close", s);
        call<bool>(l, "XIIIStream::open", s, 4u, 0u);

        XIIIMemoryStream* const own = memory_stream(16, 16);
        for (const uint32_t n : {10u, 6u, 40u, 1u}) call<bool>(l, "XIIIMemoryStream::do_write", own, buffer, n, done);
        call<int32_t>(l, "XIIIMemoryStream::do_seek", own, 200, 0);
        for (const uint32_t n : {300u, 300u, 50u, 0u}) call<uint32_t>(l, "XIIIMemoryStream::set_size", own, n);
        for (const uint32_t n : {1u, 100u}) call<bool>(l, "XIIIMemoryStream::grow", own, n);
        for (const uint32_t n : {0u, 1u, 30u}) call<uint32_t>(l, "XIIIMemoryStream::set_growth", own, n);
        call<bool>(l, "XIIIMemoryStream::do_close", own);
        call(l, "XIIIMemoryStream::~XIIIMemoryStream", memory_stream(16, 16));
        call(l, "XIIIMemoryStream::~XIIIMemoryStream", s);
    });
}
TEST_F(Base, NumbersInStreams) {
    play([] {
        for (const Library* const l : kBoth) {
            XIIIMemoryStream* const s = memory_stream(4096, 0);
            auto* const value = guest::ptr<uint8_t>(guest::alloc(16));
            const auto store = [&](uint64_t v) { std::memcpy(value, &v, 8); return value; };
            const uint64_t numbers[] = {0, 1, 0x80, 0x1234567890abcdef, 0xffffffffffffffff, 0x3ff8000000000000};
            for (const uint64_t v : numbers) {
                s->position = 0;
                call<bool>(*l, "XIIIStream::write_byte", s, uint32_t(v));
                call<bool>(*l, "XIIIStream::write_short", s, uint32_t(v));
                call<bool>(*l, "XIIIStream::write_integer", s, uint32_t(v));
                call<bool>(*l, "XIIIStream::write_integer64", s, v);
                call<bool>(*l, "XIIIStream::write_single", s, uint32_t(v));
                call<bool>(*l, "XIIIStream::write_double", s, v);
                for (const char* const name : {"XIIIStream::write_byte_at", "XIIIStream::write_short_at", "XIIIStream::write_integer_at", "XIIIStream::write_four_bytes"}) call<bool>(*l, name, s, store(v));
                const uint32_t end = s->position;
                s->position = 0;
                call<bool>(*l, "XIIIStream::read_mark", s, value);
                call<bool>(*l, "XIIIStream::read_short", s, value);
                call<bool>(*l, "XIIIStream::read_integer", s, value);
                call<bool>(*l, "XIIIStream::read_integer64", s, value);
                EXPECT_EQ(std::memcmp(value, &v, 8), 0);
                call<bool>(*l, "XIIIStream::read_single", s, value);
                call<bool>(*l, "XIIIStream::read_double", s, value);
                call<bool>(*l, "XIIIStream::read_unsigned_byte", s, value);
                call<bool>(*l, "XIIIStream::read_unsigned_short", s, value);
                call<bool>(*l, "XIIIStream::read_unsigned", s, value);
                call<bool>(*l, "XIIIStream::read_four_bytes", s, value);
                EXPECT_EQ(s->position, end);
                s->position = 0;
                call<bool>(*l, "XIIIStream::read_byte", s, value);
                call<bool>(*l, "XIIIStream::read_bool", s, value);
            }
            s->position = s->size;                // nothing left to read, no room to write
            for (const char* const name : {"XIIIStream::read_mark", "XIIIStream::read_bool", "XIIIStream::read_byte", "XIIIStream::read_short", "XIIIStream::read_integer", "XIIIStream::read_integer64",
                     "XIIIStream::read_unsigned_byte", "XIIIStream::read_unsigned_short", "XIIIStream::read_unsigned", "XIIIStream::read_single", "XIIIStream::read_double", "XIIIStream::read_four_bytes",
                     "XIIIStream::write_byte_at", "XIIIStream::write_short_at", "XIIIStream::write_integer_at", "XIIIStream::write_four_bytes"})
                EXPECT_FALSE(call<bool>(*l, name, s, store(0x1122334455667788))) << name;
        }
    });
}
TEST_F(Base, TextInStreams) {
    play([] {
        for (const Library* const l : kBoth) {
            XIIIMemoryStream* const s = memory_stream(4096, 0);
            auto* const plain = room<Ptr<char>>();
            auto* const text = room<Text>();
            auto* const block = room<Block>();
            block->resize(5);
            for (const char* const word : kWords) {
                plain->value = guest::to_guest(chars(word));
                text->assign(chars(word));
                s->position = 0;
                call<bool>(*l, "XIIIStream::write_text(char)", s, plain);
                call<bool>(*l, "XIIIStream::write_text(Text)", s, text);
                call<bool>(*l, "XIIIStream::write_block", s, block);
                s->position = 0;
                EXPECT_TRUE(call<bool>(*l, "XIIIStream::read_text(char)", s, plain));
                call<bool>(*l, "XIIIStream::read_text(Text)", s, text); // fails for an empty text in an empty one, as in the original
                EXPECT_STREQ(plain->get() ? plain->get() : "", word ? word : "");
                call<bool>(*l, "XIIIStream::read_block", s, block);
                if (!block->size) block->resize(5);
            }
            call<bool>(*l, "XIIIStream::write_text(char)", s, static_cast<Ptr<char>*>(nullptr));
            for (const uint32_t length : {0u, 5u, 100000u, 0xffffffffu}) // the file ends too early
                for (const char* const name : {"XIIIStream::read_text(char)", "XIIIStream::read_text(Text)", "XIIIStream::read_block"}) {
                    s->position = s->size - 4;
                    s->write_integer(length);
                    s->position = s->size - 4;
                    if (length < 100001) call<bool>(*l, name, s, name[17] == 'b' ? static_cast<void*>(block) : name[22] == 'T' ? static_cast<void*>(text) : static_cast<void*>(plain));
                }
            char* const buffer = guest::ptr<char>(guest::alloc(200));
            std::memcpy(s->data.get(), "first line\r\nsecond\nthird\0fourth", 32);
            s->position = 0;
            if (l == &kProgram) for (int i = 0; i < 5; ++i) call<int32_t>(*l, "XIIIStream::read_line", s, buffer);
            for (const uint32_t size : {4u, 25u, 26u, 60u, 0u}) {
                s->position = 0;
                call<uint32_t>(*l, "XIIIStream::read_chars", s, buffer, size);
            }
            s->position = s->size;
            call<uint32_t>(*l, "XIIIStream::read_chars", s, buffer, 10u);
            if (l == &kLogic) continue;
            for (const char* const line : {"", "one", "a\nb\r\n"}) for (const bool end : {false, true}) {
                s->position = 0;
                call<bool>(*l, "XIIIStream::write_chars", s, chars(line), end);
            }
            for (const uint32_t n : {0u, 3u}) call<bool>(*l, "XIIIStream::write_byte_times", s, 'x', n);
            /* numbers with a point need the start of the C library */ call<bool>(*l, "XIIIStream::print", s, chars("%s=%5d|%-5i|%05u|%x|%X|%c|%%|%p|%hd|%lu\n"), chars("text"), -12, 34, 56u, 0xabcu, 0xabcu, 'z', 0x12abu, 0x18000, 7u);
            s->position = s->size - 1;
            call<bool>(*l, "XIIIStream::write_byte_times", s, 'x', 3u);
            call<bool>(*l, "XIIIStream::write_chars", s, chars("abc"), true);
        }
    });
}
TEST_F(Base, FileStreamsWithoutAFile) {
    play([] {
        const Library& l = kProgram;
        auto* const s = call<XIIIFileStream*>(l, "XIIIFileStream::XIIIFileStream", room<XIIIFileStream>());
        for (int open = 0; open < 2; ++open) {
            s->is_open = open;
            call<addr>(l, "XIIIFileStream::set_handle", s, 0u);
            for (const char* const name : {"XIIIFileStream::set_file_mode", "XIIIFileStream::set_open_mode", "XIIIFileStream::set_share_mode"}) call<uint32_t>(l, name, s, 2u + uint32_t(open));
        }
        s->is_open = false;
        call<addr>(l, "XIIIFileStream::get_handle", s);
        call<addr>(l, "XIIIFileStream::fetch_handle", s);
        call<addr>(l, "XIIIFileStream::open_compound", s, 0u);
        call(l, "XIIIFileStream::catch_error", s);
        call(l, "XIIIFileStream::dump_error", s);
        call<bool>(l, "XIIIFileStream::do_close", s);
        s->compound = 1;                          // the handle belongs to an archive
        call<bool>(l, "XIIIFileStream::do_open", s);
        call<bool>(l, "XIIIFileStream::do_close", s);
        s->compound = 1;
        call(l, "XIIIFileStream::do_free", s);
        call<XIIIObject*>(l, "load_object_file", 0u, static_cast<char*>(nullptr), 0u, static_cast<XIIIObject*>(nullptr));
    });
}

// ---- objects in streams ---------------------------------------------------------------------------------
TEST_F(Base, ObjectsInStreams) {
    play([] {
        for (const Library* const l : kBoth) {
            XIIIObject* const none = nullptr;
            XIIIMemoryStream* const s = memory_stream(65536, 0);
            XIIIList* const list = construct_xiii_list(*l, room<XIIIList>());
            set_text(&list->name, "list");
            for (int i = 0; i < 3; ++i) list->append(named(*l, kWords[i + 2], i, 10 + i));
            for (const char* const name : {"XIIINode", "XIIIList", "nothing", static_cast<const char*>(nullptr)}) call<XIIIList*>(*l, "class_and_bases", chars(name));
            for (const uint32_t version : {0u, 0x1040000u}) {
                s->position = 0;
                EXPECT_TRUE(call<bool>(*l, "save_object", list, static_cast<XIIIStream*>(s), version));
            }
            s->position = 0;
            XIIIObject* const loaded = call<XIIIObject*>(*l, "load_object", static_cast<XIIIStream*>(s), none);
            ASSERT_NE(loaded, nullptr);
            EXPECT_EQ(static_cast<XIIIList*>(loaded)->count, 3);
            EXPECT_STREQ(static_cast<XIIIList*>(loaded)->last->name.get(), kWords[4]);
            s->position = 0;
            EXPECT_NE(call<XIIIObject*>(*l, "load_object", static_cast<XIIIStream*>(s), static_cast<XIIIObject*>(list)), nullptr);
            s->position = 4;                      // not the start of an object
            EXPECT_EQ(call<XIIIObject*>(*l, "load_object", static_cast<XIIIStream*>(s), none), nullptr);
            s->position = 0;
            if (l == &kProgram) for (int i = 0; i < 2; ++i) call<uint32_t>(*l, "XIIIStream::read_header", s);
            if (l == &kProgram) for (const uint32_t version : {0u, 0x1060006u}) call<uint32_t>(*l, "XIIIStream::write_header", s, version);

            for (const char* const name : {"XIIIObject::do_save_to", "XIIIObject::save_to", "XIIIList::save_nodes"}) {
                s->position = 0;
                EXPECT_TRUE(call<bool>(*l, name, list, static_cast<XIIIStream*>(s))) << name;
                s->position = 0;
                XIIIList* const copy = construct_xiii_list(*l, room<XIIIList>());
                const char* const back = name[11] == ':' ? "XIIIList::load_nodes" : name[12] == 'd' ? "XIIIObject::do_load_from" : "XIIIObject::load_from";
                call<bool>(*l, std::string_view(name).starts_with("XIIIList") ? "XIIIList::load_nodes" : back, copy, static_cast<XIIIStream*>(s));
            }
            auto* const pointer = room<Ptr<XIIIObject>>();
            for (XIIIObject* const object : {none, static_cast<XIIIObject*>(list->first.get())}) {
                pointer->value = guest::to_guest(object);
                s->position = 0;
                EXPECT_TRUE(call<bool>(*l, "XIIIStream::write_object", s, pointer));
                s->position = 0;
                EXPECT_TRUE(call<bool>(*l, "XIIIStream::read_object", s, pointer));
            }
            call<bool>(*l, "XIIIStream::write_object", s, static_cast<void*>(nullptr));
            call<bool>(*l, "XIIIStream::read_object", s, static_cast<void*>(nullptr));

            // XIIIObjects: an array with an empty place.
            XIIIObjects* const objects = call<XIIIObjects*>(*l, "XIIIObjects::XIIIObjects", room<XIIIObjects>(), true);
            call<XIIIObjects*>(*l, "XIIIObjects::create");
            for (int i = 0; i < 4; ++i) call<bool>(*l, "XIIIObjects::do_register_object", objects, named(*l, kWords[i + 3]));
            objects->items()[1].value = 0;
            for (const char* const name : {"XIIIObjects::save_objects", "XIIIObjects::save_growth"}) call<bool>(*l, name, objects, s);
            s->position = 0;
            call<bool>(*l, "XIIIObjects::save_objects", objects, s);
            s->position = 0;
            XIIIObjects* const back = construct_objects(*l, room<XIIIObjects>(), true);
            EXPECT_TRUE(call<bool>(*l, "XIIIObjects::load_objects", back, s));
            EXPECT_EQ(back->array.count, 4);
            EXPECT_FALSE(back->items()[1]);
            for (const uint32_t growth : {0u, 1u, 40u, 0x80000000u}) {
                s->position = 0;
                s->write_integer(growth);
                s->position = 0;
                call<bool>(*l, "XIIIObjects::load_growth", back, s);
            }
            XIIIObjects* const view = call<XIIIObjects*>(*l, "XIIIObjects::XIIIObjects", room<XIIIObjects>(), false);
            call<bool>(*l, "XIIIObjects::assign", view, objects);
            call<bool>(*l, "XIIIObjects::assign", view, list);
            for (XIIIObject* const object : {objects->items()[2].get(), none, static_cast<XIIIObject*>(list)}) call<bool>(*l, "XIIIObjects::do_unregister_object", view, object);
            call(*l, "XIIIObjects::~XIIIObjects", view);
            call(*l, "XIIIObjects::do_deactivate", objects);
            for (int i = 0; i < 3; ++i) call<int>(*l, "compare_places", chars("a"), chars("b"));
        }
    });
}
TEST_F(Base, NonDeletingBaseDestructors) {
    play([] {
        XIIIList* const list = construct_xiii_list(kProgram, room<XIIIList>());
        XIIINode* const node = construct_xiii_node(kProgram, room<XIIINode>());
        ASSERT_EQ(list->append(node), node);
        XIIIObjects* const view = construct_objects(kProgram, room<XIIIObjects>(), false);
        ASSERT_TRUE(XIIIObjects::Own::do_register_object(view, node));
        call(kProgram, "XIIIObjects::~XIIIObjects (base)", view);
        EXPECT_FALSE(view->array.data);
        EXPECT_EQ(view->array.capacity, 0);
        EXPECT_EQ(view->array.count, 0);
        EXPECT_EQ(view->table, kProgram.at(kProgram.object));
        EXPECT_EQ(node->table, kProgram.at(kProgram.xiii_node));

        // Each of these base calls leaves everything after the table alone, even live list links.
        for (const char* type : {"XIIIList", "XIIILevel", "XIIISprite", "XIIIEngine", "XIIICell", "XIIIButton", "XIIIScrollBar", "XIIIDesktop",
                                "XIIISelector", "XIIISoundList", "XIIISortedList", "XIIISequenceList", "XIIISoundNode", "XIIIObject", "HGEffect"}) {
            list->table = kProgram.at(kProgram.xiii_list);
            call(kProgram, std::string(type) + "::~" + type, list);
            EXPECT_EQ(list->table, kProgram.at(kProgram.object)) << type;
            EXPECT_EQ(list->first.get(), node);
            EXPECT_EQ(list->last.get(), node);
            EXPECT_EQ(node->list.get(), list);
        }
    });
}
void observe_removal(const addr* data, int32_t index, int32_t size) {
    ASSERT_EQ(size, 4);
    XIIINode* const node = guest::ptr<Ptr<XIIINode>>(*data)[index].get();
    EXPECT_EQ(guest::ptr<XIIIObjects>(node->data)->table, kProgram.at(kProgram.xiii_objects));
    node->tag = 10 * node->tag + index + 1;
}
TEST_F(Base, ElementDestructorsSeeTheCollectionBase) {
    play([] {
        XIIIObjects* const owner = construct_objects(kProgram, room<XIIIObjects>(), false);
        XIIINode* const node = construct_xiii_node(kProgram, room<XIIINode>());
        node->data = guest::to_guest(owner);
        node->tag = 0;
        for (int i = 0; i < 3; ++i) ASSERT_TRUE(XIIIObjects::Own::do_register_object(owner, node));
        owner->array.destroy = guest::cdecl_thunk<observe_removal>("observe_removal");
        owner->table = kProgram.at(kProgram.xiii_object);
        destruct_objects(kProgram, owner);
        EXPECT_EQ(node->tag, 321);
        EXPECT_EQ(owner->table, kProgram.at(kProgram.object));
    });
}
TEST_F(Base, PropertiesOfEveryType) {
    play([] {
        for (const Library* const l : kBoth) {
            XIIIObject* const object = construct_xiii_object(*l, room<XIIIObject>());
            XIIIMemoryStream* const s = memory_stream(4096, 0);
            auto* const property = room<Property>();
            property->since = 0x1040000;
            for (uint32_t type = 0; type < 20; ++type) {
                if (type == 10 || type == 11) continue; // the original would overwrite its stack
                property->type = PropertyType(type | 0x100);
                for (const uint32_t version : {0x1030000u, 0x1070800u})
                    for (const char* const name : {"save_property", "load_property", "XIIIObject::do_save_property", "XIIIObject::do_load_property"}) {
                        auto* const value = guest::ptr<uint8_t>(guest::alloc(16));
                        if (type == 2) *reinterpret_cast<addr*>(value) = guest::to_guest(chars("text"));
                        else if (type) for (int i = 0; i < 8; ++i) value[i] = uint8_t(0x81 + 7 * i);
                        s->version = version;
                        s->position = 0;
                        call<bool>(*l, name, object, static_cast<XIIIStream*>(s), property, value);
                    }
            }
        }
    });
}
// An object whose virtual functions only write down their number.
Object* recorder() {
    static addr table = 0;
    if (!table) {
        table = guest::alloc(600 * 4);
        for (uint32_t i = 0; i < 600; ++i) {
            const addr code = guest::alloc_code(16);  // mov dword [ecx + 4], i; mov al, 1; ret 4
            const uint8_t bytes[] = {0xc7, 0x41, 0x04, uint8_t(i), uint8_t(i >> 8), 0, 0, 0xb0, 0x01, 0xc2, 0x04, 0x00};
            std::memcpy(guest::ptr(code), bytes, sizeof bytes);
            guest::ref<addr>(table + i * 4) = code;
        }
    }
    Object* const o = guest::ptr<Object>(guest::alloc(64) + 16);
    o->table = table;
    return o;
}
TEST_F(Base, FunctionsOfEveryProperty) {
    play([] {
        for (const Library* const l : kBoth) {
            XIIIStream* const s = memory_stream(4096, 0);
            for (const char* const name : {"Property::load", "Property::save"})
                for (const Function& f : g_functions[l->module + (" " + std::string(name))])
                    for (const uint32_t version : {0x1030000u, 0x1070800u}) {
                        s->version = version;
                        // Some want a part of the object 8 bytes further on.
                        Object* const o = recorder();
                        guest::ref<addr>(guest::to_guest(o) - 8) = o->table;
                        port::Original<bool(void*, XIIIStream*, void*)>::call(f.at, f.convention, nullptr, s, o);
                    }
            s->version = 0x1070800;
            for (const char* const name : {"load_member", "save_member"})
                for (const Function& f : g_functions[l->module + (" " + std::string(name))]) {
                    // All zero: no text and no object to save or load.
                    const addr object = guest::alloc(4096);
                    // Members of a second base class belong to the part 8 bytes further on: add ecx, 8.
                    const std::string_view rest(guest::ptr<const char>(f.at + 5), 20);
                    guest::ref<addr>(object + (rest.contains("\x83\xc1\x08") ? 8 : 0)) = l->at(l->xiii_object);
                    static_cast<XIIIMemoryStream*>(s)->position = 0;
                    std::memset(static_cast<XIIIMemoryStream*>(s)->data.get(), 0, 64);
                    port::Original<bool(void*, XIIIStream*)>::call(f.at, f.convention, guest::ptr(object), s);
                    guest::free(object);
                }
        }
    });
}

// ---- pictures -------------------------------------------------------------------------------------------
TEST_F(Base, Images) {
    play([] {
        constexpr PixelFormat kFormats[] = {{15, 2, 0, 0x7c00, 0x3e0, 0x1f, 0}, {15, 2, 0, 0x1f, 0x3e0, 0x7c00, 0}, {16, 2, 0, 0xf800, 0x7e0, 0x1f, 0}, {16, 2, 0, 0x1f, 0x7e0, 0xf800, 0},
            {24, 2, 0, 0xff0000, 0xff00, 0xff, 0}, {24, 2, 0, 0xff, 0xff00, 0xff0000, 0}, {32, 2, 0, 0xff0000, 0xff00, 0xff, 0xff000000}, {32, 2, 0, 0xff, 0xff00, 0xff0000, 0xff000000},
            {32, 0, 0, 0xff0000, 0xff00, 0xff, 0}, {8, 2, 0, 0xe0, 0x1c, 3, 0}, {16, 2, 0, 0xffff, 0xffff, 0xffff, 0}};
        for (const Library* const l : {&kProgram, &kPlatform}) {
            const auto create = [&](Image* i, const PixelFormat& f, uint32_t pitch, bool with_alpha) {
                return call<bool>(*l, "Image::create", i, pitch, 7u, 5u, f.red, f.green, f.blue, f.alpha, f.bits, f.first_row, 0x10u, with_alpha, Image::kVersion);
            };
            const auto new_image = [&] { return l == &kProgram ? call<Image*>(*l, "Image::Image", room<Image>()) : construct_image(*l, room<Image>()); };
            for (const PixelFormat& f : kFormats) {
                Image* const from = new_image();
                call<addr>(*l, "Image::set_name", from, chars("picture"));
                if (!create(from, f, f.bits == 24 ? 24 : 0, f.alpha != 0)) continue;
                for (uint32_t i = 0; i < from->header.size; ++i) from->pixels.get()[i] = uint8_t(i * 37 + (i >> 5));
                if (from->alpha) for (int i = 0; i < 35; ++i) from->alpha.get()[i] = uint8_t(i);
                for (const PixelFormat& g : kFormats) {
                    Image* const to = new_image();
                    create(to, g, 0, false);
                    if (!to->pixels) continue;
                    call<bool>(*l, "Image::blt", to, from->pixels.get(), from->header.bits, from->header.flags & 3, from->header.pitch, f.red, f.green, f.blue, f.alpha, to->pixels.get(), to->header.bits,
                        to->header.flags & 3, to->header.pitch, g.red, g.green, g.blue, g.alpha, 7u, 5u);
                    call<bool>(*l, "Image::convert_image", to, from);
                    call(*l, "Image::free", to);
                }
                Image* const copy = new_image();
                call<bool>(*l, "Image::assign", copy, from);
                call<bool>(*l, "Image::assign", copy, construct_object(*l, room<Object>()));
                call<bool>(*l, "Image::convert_image", from, from);
            }
            Image* const i = new_image();
            for (const uint32_t v : {0u, 4u, 8u, 0xcu, 0x10u, 0x14u, 0x30u, 0xffu}) {
                call<uint32_t>(*l, "Image::set_kind", i, v);
                call<uint32_t>(*l, "Image::set_origin", i, v);
            }
            for (const PixelFormat& f : kFormats) call(*l, "Image::set_format", i, f.red, f.green, f.blue, f.alpha, f.bits);
            for (const auto& [pitch, width, height] : {std::array{0u, 10u, 4u}, {50u, 10u, 4u}, {0u, 0u, 4u}, {0u, 10u, 0u}}) for (const bool with : {false, true}) call<uint32_t>(*l, "Image::set_size", i, pitch, width, height, with);
            call<uint32_t>(*l, "Image::pitch_for", i, 9u);
            call(*l, "Image::set_color", i, chars("abc"));
            call(*l, "Image::set_flags", i, 0x42u);
            call(*l, "Image::set_version", i, 3u);
            call<bool>(*l, "Image::load_from", i, 0u);
            call<bool>(*l, "Image::save_to", i, 0u);
            call(*l, "Image::clear", i);
            for (const char* const name : {"PixelReader::rgb555", "PixelReader::bgr555", "PixelReader::rgb565", "PixelReader::bgr565", "PixelReader::rgb888", "PixelReader::bgr888", "PixelReader::rgb8888",
                     "PixelWriter::rgb555", "PixelWriter::bgr555", "PixelWriter::rgb565", "PixelWriter::bgr565", "PixelWriter::bgr888"})
                for (const char* const pixel : {"\x12\x34\x56\x78", "\xff\xff\xff\xff", "\x80\x81\x07\x08"}) call(*l, name, chars(pixel), room<uint32_t>());
        }
    });
}
// ---- lists of resources, animators, pictures --------------------------------------------------------------
TEST_F(Base, SortedLists) {
    play([] {
        const Library& l = kProgram;
        call<XIIISortedList*>(l, "XIIISortedList::create");
        for (const uint32_t flags : {0u, 1u}) {
            auto* const list = call<XIIISortedList*>(l, "XIIISortedList::XIIISortedList", room<XIIISortedList>());
            list->flags |= flags;
            for (const char* const word : {"m", "c", "x", "M", "c", "a", "z", "n", "", static_cast<const char*>(nullptr)}) call<XIIINode*>(l, "XIIISortedList::add_named", list, chars(word));
            for (const char* const word : {"m", "C", "q", static_cast<const char*>(nullptr)}) call<XIIINode*>(l, "XIIISortedList::find_name", list, chars(word));
            XIIINode* const node = construct_xiii_node(l, room<XIIINode>());
            call(l, "XIIISortedList::do_attach", list, node);            // without a name
            call(l, "XIIISortedList::do_detach", list, node);
            for (const char* const word : {"d", "c"}) {
                set_text(&node->name, word);
                call(l, "XIIISortedList::do_attach", list, node);
                call(l, "XIIISortedList::do_detach", list, node);
                call(l, "XIIISortedList::do_detach", list, node);        // not there any more
            }
            call<bool>(l, "XIIISortedList::do_prepare", list, node);     // of no list
            call<bool>(l, "XIIISortedList::do_prepare", list, construct_xiii_object(l, room<XIIIObject>()));
            node->list.value = guest::to_guest(list);
            call<bool>(l, "XIIISortedList::do_prepare", list, node);
            call<bool>(l, "XIIISortedList::do_prepare", list, node);
            call(l, "XIIISortedList::do_clear", list);
            call(l, "XIIISortedList::do_free", list);
        }
    });
}
struct FakeEngine {                                   // the variable of the program points to it for a while
    XIIIEngine* engine = room<XIIIEngine>();
    FakeEngine() {
        construct_animator(kProgram, engine);
        engine->table = kProgram.at(kProgram.engine);
        engine->frames_per_pulse = 12;
        engine->pulse_duration = 1000;
        guest::ref<addr>(0x546b18) = guest::to_guest(engine);
    }
    ~FakeEngine() { guest::ref<addr>(0x546b18) = 0; }
};
TEST_F(Base, Animators) {
    play([] {
        const Library& l = kProgram;
        FakeEngine fake;
        auto* const a = call<XIIIAnimator*>(l, "XIIIAnimator::XIIIAnimator", room<XIIIAnimator>());
        auto* const child = call<XIIIAnimator*>(l, "XIIIAnimator::create");
        a->append(child);
        a->append(create_animator(l));
        const char* const steps[] = {"timer", "select_frame", "animate_frame", "start_animation", "timer", "select_frame", "animate_frame", "pause_animation", "timer", "resume_animation", "resume_animation", "timer",
            "stop_animation", "stop_animation", "prevent_animation", "start_animation", "resume_animation", "force_animation", "timer", "do_timer", "update_timer", "do_select_frame", "do_animate_frame", "do_stop",
            "do_start", "do_pause", "do_resume", "do_clear"};
        for (const char* const step : steps) call(l, std::string("XIIIAnimator::") + step, a);
        for (int i = 0; i < 13; ++i) call(l, "XIIIAnimator::update_timer", a);
        for (const bool on : {true, false}) call(l, "XIIIAnimator::set_animating", a, on);
        call(l, "XIIIAnimator::do_free", a);
    });
}
TEST_F(Base, EngineWithoutAScreen) {
    play([] {
        const Library& l = kProgram;
        for (const char* const name : {"destroy_engine", "fill_application_data"}) call(l, name);
        call<bool>(l, "populate_list", static_cast<XIIIList*>(nullptr));
        call<bool>(l, "populate_list", construct_xiii_list(l, room<XIIIList>()));
        FakeEngine fake;
        XIIIEngine* const e = fake.engine;
        for (const char* const name : {"engine_store_memory", "engine_restore_memory"}) call(l, name);
        const auto set = [&](const char* name, auto... values) { (call<uint32_t>(l, std::string("XIIIEngine::") + name, e, uint32_t(values)), ...); };
        for (const char* const name : {"set_generating", "set_loading", "set_post_populate", "set_printing"}) for (const bool on : {true, false}) call(l, std::string("XIIIEngine::") + name, e, on);
        set("set_nonnegative_option", 5, -1, 0);
        set("set_bevel_width", 5, -1, 0);
        set("set_bevel_style", 7);
        for (int i = 0; i < 8; ++i) call(l, "XIIIEngine::set_color " + std::to_string(i), e, chars("rgb"));
        call(l, "XIIIEngine::set_transparent_color", e, chars("xyz"));
        for (const bool on : {false, true, true, false, false, false}) call(l, "XIIIEngine::show_cursor", e, on);
        for (const int32_t n : {2, 0, 1}) call<int32_t>(l, "XIIIEngine::set_cursor_count", e, n);
        call(l, "XIIIEngine::hide_cursor", e);
        call(l, "XIIIEngine::hide_cursor", e);
        call<XIIINode*>(l, "XIIIEngine::first_mouse", e);
        for (const char* const name : {"do_select_frame", "do_animate_frame", "do_start", "debug_system"}) call(l, std::string("XIIIEngine::") + name, e);
        call<bool>(l, "XIIIEngine::can_terminate", e);
        call<bool>(l, "engine_can_terminate");
        call<XIIIGraphicNode*>(l, "XIIIEngine::show_picture", e, chars("nothing"));

        // Levels, cursors and fonts.
        auto* const level = call<XIIILevel*>(l, "XIIILevel::XIIILevel", room<XIIILevel>());
        call<XIIILevel*>(l, "XIIILevel::create");
        call<bool>(l, "XIIILevel::can_start", level);
        call<bool>(l, "XIIILevel::has_controls", level);
        call(l, "XIIILevel::do_populate", level);
        call(l, "XIIILevel::do_populate", level);
        for (const char* const name : {"mark_sources", "unmark_sources", "mark_sources", "destroy_marked_sources", "load_sources", "unload_sources", "clear_sources", "debug_dump"}) call(l, std::string("XIIILevel::") + name, level);
        call<bool>(l, "XIIILevel::can_leave", level, 0u);
        call(l, "XIIILevel::set_can_leave", level, false);
        for (const int32_t mode : {3, 0}) call(l, "XIIILevel::set_leave_mode", level, mode);
        for (const char* const name : {"on_start", "on_freeze", "on_pause"}) call(l, std::string("XIIILevel::") + name, level);
        call(l, "XIIILevel::generate_source", level, static_cast<char*>(nullptr));
        call(l, "XIIILevel::preload", level, 0u, 0, 0, 0u, 0, 0, 0u, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, 0u);
        call(l, "XIIILevel::preload_with_picture", level, 0u, 0u, 0, 0, 0u, 0u, 0u);
        call(l, "XIIILevel::preload_at", level, 0u, 0, 0, 0u, 0, 0, 0u, 0u, 0u);
        call(l, "XIIILevel::preload_with_button", level, 0u, 0u, 0, 0, 0u, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, 0u);
        e->append(level);
        call<bool>(l, "XIIILevel::can_start", level);
        call<bool>(l, "XIIIEngine::can_terminate", e);
        e->level.value = guest::to_guest(level);
        call<bool>(l, "XIIIEngine::can_terminate", e);
        level->append(construct_animator(l, room<XIIIAnimator>()));
        call<bool>(l, "XIIIEngine::can_terminate", e);
        call<bool>(l, "XIIILevel::has_controls", level);

        XIIINode* fonts[2];
        for (XIIINode*& f : fonts) f = construct_xiii_node(l, room<XIIINode>());
        XIIIList* const list = construct_xiii_list(l, room<XIIIList>());
        for (XIIINode* const f : fonts) list->append(f);
        e->fonts.value = guest::to_guest(list);
        for (XIIINode* const f : {fonts[1], static_cast<XIIINode*>(nullptr), fonts[0]}) call<XIIINode*>(l, "XIIIEngine::set_font", e, f);
        call<XIIINode*>(l, "XIIIEngine::set_system_font", e, fonts[1]);
        call(l, "XIIIEngine::do_abort_reference_to", e, fonts[1]);
        call(l, "XIIIEngine::do_abort_reference_to", e, fonts[0]);
        call<XIIINode*>(l, "XIIIEngine::set_mouse", e, static_cast<XIIINode*>(nullptr));
        call<XIIINode*>(l, "XIIIEngine::set_mouse", e, fonts[0]);
        e->cursor_count = 0;
        call(l, "XIIIEngine::do_abort_reference_to", e, static_cast<XIIINode*>(nullptr));
        e->retired.value = guest::to_guest(construct_xiii_list(l, room<XIIIList>()));
        call(l, "XIIIEngine::retire", e, static_cast<XIIINode*>(nullptr));
        call(l, "XIIIEngine::retire", e, fonts[0]);
        call(l, "XIIIEngine::retire", e, create_animator(l));
        call(l, "XIIILevel::do_clear", level);
        call(l, "XIIILevel::do_free", level);
    });
}
TEST_F(Base, GraphicNodesWithoutAPicture) {
    play([] {
        const Library& l = kProgram;
        FakeEngine fake;
        auto* const n = call<XIIIGraphicNode*>(l, "XIIIGraphicNode::XIIIGraphicNode", room<XIIIGraphicNode>());
        auto* const other = call<XIIIGraphicNode*>(l, "XIIIGraphicNode::create");
        const auto run = [&](const char* name, auto... a) { call(l, std::string("XIIIGraphicNode::") + name, n, a...); };
        run("move_to", 3, -4);
        run("set_size", 20, 10);
        for (const char* const name : {"set_source_key", "set_target_key", "set_fill_color", "fill_with"}) run(name, chars("rgb"));
        for (const char* const name : {"set_source_keys", "set_target_keys"}) run(name, chars("abc"), chars("xyz"));
        for (const char* const name : {"clear_source_key", "clear_target_key", "set_default_source_key", "end_alpha", "fill", "load_alpha", "release_lock", "give_back", "dump_fields"}) run(name);
        for (const bool on : {true, false}) { run("set_stretch", on); run("set_store_pixels", on); }
        run("set_alpha", 0u);
        run("set_alpha_factor", 77u);
        call<uint32_t>(l, "XIIIGraphicNode::pixel_at", n, 1, 1);
        call<addr>(l, "XIIIGraphicNode::create_lock", n);
        call<XIIIGraphicNode*>(l, "XIIIGraphicNode::copy", n, other, 1, 2);
        call<XIIIGraphicNode*>(l, "XIIIGraphicNode::copy_part", n, other, 1, 2, 3, 4, 5, 6);
        run("render_to", 0u, 1, 2);
        run("render_to", 1u, 1, 2);
        run("replace_ink_and_paper", 0, 0, 5, 5, 0u, 0u, 0u, 0u);
        run("replace_paper", 0, 0, 5, 5, 0u, 0u, 0u);
        call<addr>(l, "XIIIGraphicNode::copy_data", n);
        run("set_data", 0u);
        call<addr>(l, "XIIIGraphicNode::load", n);

        XIIIMemoryStream* const stream = construct_memory_stream(room<XIIIMemoryStream>());
        for (const bool store : {false, true}) {
            n->flags = store ? XIIIGraphicNode::kStorePixels : 0;
            stream->seek(0);
            call<bool>(l, "XIIIGraphicNode::save_pixels", n, stream);
            stream->seek(0);
            call<bool>(l, "XIIIGraphicNode::load_pixels", n, stream);
        }
        run("do_unload");
        run("do_free");

        auto* const list = call<XIIIGraphicList*>(l, "XIIIGraphicList::XIIIGraphicList", room<XIIIGraphicList>());
        call<XIIIGraphicList*>(l, "XIIIGraphicList::create");
        for (const bool on : {true, false}) call(l, "XIIIGraphicList::set_from_files", list, on);
        call(l, "XIIIGraphicList::set_image_format", list, list->image.get());
        call<XIIIGraphicNode*>(l, "XIIIGraphicList::add_file", list, static_cast<char*>(nullptr));
        list->append(other);
        call(l, "XIIIGraphicNode::give_back", other);     // without a picture it is destroyed
        call(l, "XIIIGraphicList::do_free", list);
    });
}
// ---- media, commands, cells, pages ----------------------------------------------------------------------
template <class T> T* sprite(addr constructor) { // of a class that is not rewritten yet
    T* const s = room<T>();
    port::Original<void(T*)>{"hooligans", constructor, port::Convention::Thiscall}(s);
    return s;
}
constexpr addr kSprite = 0x460fc0, kControl = 0x45e6d0;
TEST_F(Base, Media) {
    play([] {
        const Library& l = kProgram;
        FakeEngine fake;
        call<XIIIMediaNode*>(l, "XIIIMediaNode::create");
        auto* const n = call<XIIIMediaNode*>(l, "XIIIMediaNode::XIIIMediaNode", room<XIIIMediaNode>());
        XIIINode* const receiver = construct_xiii_node(l, room<XIIINode>());
        XIIIList* const list = construct_xiii_list(l, room<XIIIList>());
        const auto run = [&] {
            const auto b = [&](const char* name) { call<bool>(l, std::string("XIIIMediaNode::") + name, n); };
            for (const char* const name : {"stop", "pause", "resume", "is_playing"}) b(name);
            call<bool>(l, "XIIIMediaNode::play", n, receiver);
            for (const char* const name : {"can_play", "can_stop", "can_pause", "can_resume", "pause", "can_pause", "can_resume", "pause", "resume", "stop"}) b(name);
            for (int action = 0; action < 5; ++action) for (XIIINode* const r : {receiver, static_cast<XIIINode*>(nullptr)}) call(l, "XIIIMediaNode::perform", n, action, r);
            for (const char* const name : {"position", "size", "get_position"}) call<int32_t>(l, std::string("XIIIMediaNode::") + name, n);
            for (const char* const name : {"set_position", "set_volume", "set_pan", "do_set_position"}) call<int32_t>(l, std::string("XIIIMediaNode::") + name, n, 5);
            call(l, "XIIIMediaNode::set_started", n, true);
            for (const char* const name : {"update", "check", "do_check", "do_check"}) call(l, std::string("XIIIMediaNode::") + name, n);
        };
        run();                                        // without anything to play
        call<addr>(l, "XIIIMediaNode::set_data", n, 7u);
        run();
        list->append(receiver);
        run();
        for (const int32_t repeats : {-5, 0}) { call(l, "XIIIMediaNode::set_repeats", n, repeats); call<bool>(l, "XIIIMediaNode::play", n, receiver); }
        XIIIList* const media = construct_xiii_list(l, room<XIIIList>());
        media->append(n);
        media->append(create_media_node(l));
        n->started = true;
        for (const char* const name : {"update", "check", "freeze", "unfreeze", "stop"}) call(l, std::string("MediaList::") + name, media);
        n->data = 0;
        call(l, "XIIIMediaNode::do_free", n);
    });
}
TEST_F(Base, Commands) {
    play([] {
        const Library& l = kProgram;
        FakeEngine fake;
        auto* const list = call<XIIICommandList*>(l, "XIIICommandList::XIIICommandList", room<XIIICommandList>());
        auto* const lonely = call<XIIICommandNode*>(l, "XIIICommandNode::XIIICommandNode", room<XIIICommandNode>());
        auto* const s = sprite<XIIISprite>(kSprite);
        XIIIList* const sequence = construct_xiii_list(l, room<XIIIList>());
        call(l, "XIIICommandNode::do_sequence", lonely);
        for (const char* const name : {"do_sprite", "do_motion", "do_media", "do_print"}) call(l, std::string("XIIICommandNode::") + name, lonely);
        call(l, "XIIICommandNode::define_user", lonely, 1u);
        call(l, "XIIICommandNode::define_terminate", lonely, 2u);
        call(l, "XIIICommandNode::define_sequence", lonely, 3u, sequence);
        call(l, "XIIICommandNode::do_execute", lonely);
        for (const int32_t duration : {5, 0, -1}) {
            call(l, "XIIICommandNode::define_motion", lonely, 3u, s, 10, 20, duration);
            if (duration) call(l, "XIIICommandNode::do_execute", lonely);
        }
        call(l, "XIIICommandNode::define_sprite", lonely, 4u, s, 0);
        call(l, "XIIICommandNode::define_media", lonely, 5u, 1, static_cast<XIIIMediaNode*>(nullptr), s);
        call(l, "XIIICommandNode::define_media", lonely, 5u, 1, create_media_node(l), s);
        call(l, "XIIICommandNode::do_execute", lonely);
        call(l, "XIIICommandNode::define_print", lonely, 6u, static_cast<XIIICell*>(nullptr));
        lonely->kind = 9;
        call(l, "XIIICommandNode::do_execute", lonely);
        for (const uint32_t now : {0u, 6u}) call<bool>(l, "XIIICommandNode::execute", lonely, now);

        for (const bool once : {false, true}) {
            call(l, "XIIICommandList::set_once", list, once);
            for (const uint32_t when : {5u, 1u, 9u, 5u, 0u}) {
                auto* const node = call<XIIICommandNode*>(l, "XIIICommandList::create_node", list);
                call<XIIICommandNode*>(l, "XIIICommandList::add_user", list, when, node);
                call<XIIICommandNode*>(l, "XIIICommandList::add_user", list, when, node); // it is in the list already
            }
            call<XIIICommandNode*>(l, "XIIICommandList::add_user", list, 1u, static_cast<XIIICommandNode*>(nullptr));
            for (const uint32_t now : {0u, 4u, 5u, 6u, 2u, 6u, 20u}) call(l, "XIIICommandList::check", list, now);
            call(l, "XIIICommandList::rewind", list);
            for (const uint32_t now : {1u, 5u}) call(l, "XIIICommandList::check", list, now);
            if (list->first) call(l, "XIIICommandList::do_detach", list, list->first.get());
            list->clear();
        }
        auto* const cell = call<XIIICell*>(l, "XIIICell::XIIICell", room<XIIICell>());
        fake.engine->cursor_count = 2;
        call<XIIICommandNode*>(l, "XIIICommandList::add_print", cell->commands.get(), 3u, cell);
        call<XIIICommandNode*>(l, "XIIICommandList::add_print", cell->commands.get(), 4u, cell); // one at a time
    });
}
TEST_F(Base, Cells) {
    play([] {
        const Library& l = kProgram;
        FakeEngine fake;
        call<XIIICell*>(l, "XIIICell::create");
        XIIICell* const c = construct_cell(l, room<XIIICell>());
        XIIILevel* const level = construct_level(l, room<XIIILevel>());
        call<bool>(l, "XIIICell::can_start", c);
        call(l, "XIIICell::set_bounds", c, 1, 2, 0, 5);
        level->append(c);
        call<bool>(l, "XIIICell::can_start", c);
        c->width = 100;
        c->height = 50;
        call<bool>(l, "XIIICell::can_start", c);
        call(l, "XIIICell::scroll_to", c, 5, 5);      // without an inside
        for (const auto& [w, h] : {std::pair{100, 50}, {300, 20}, {20, 200}, {250, 220}}) call(l, "XIIICell::set_virtual_size", c, w, h);
        call<XIIINode*>(l, "XIIICell::create_node", c);
        for (int i = 0; i < 3; ++i) call<XIIISprite*>(l, "XIIICell::add_sprite", c, i, 2 * i);
        XIIIGraphicNode* const picture = construct_graphic_node(l, room<XIIIGraphicNode>());
        picture->width = 7;
        Frame* const frame = room<Frame>();
        construct_xiii_node(l, frame);
        auto* const first = static_cast<XIIISprite*>(c->first.get());
        first->frame.value = guest::to_guest(frame);
        for (const auto& [x, y] : {std::pair{5, 5}, {5, 5}, {-1, 1000}, {1000, -1}, {20, 30}}) {
            call(l, "XIIICell::scroll_to", c, x, y);
            frame->data = guest::to_guest(picture);
        }
        first->frame.value = 0;

        XIIIControl* controls[4];
        for (XIIIControl*& control : controls) {
            control = sprite<XIIIControl>(kControl);
            c->append(control);
            call(l, "XIIICell::do_attach", c, control); // the second time
        }
        XIIIControl* const none = nullptr;
        const auto search = [&] {
            for (const bool no_options : {false, true}) {
                for (const char* const name : {"get_first_focus", "get_last_focus"}) call<XIIIControl*>(l, std::string("XIIICell::") + name, c, no_options);
                for (const char* const name : {"get_previous_focus", "get_next_focus"}) for (XIIIControl* const from : {controls[0], controls[2], controls[3], none}) call<XIIIControl*>(l, std::string("XIIICell::") + name, c, from, no_options);
            }
            call<XIIIControl*>(l, "XIIICell::get_focus", c);
        };
        search();
        for (int i = 1; i < 4; ++i) controls[i]->enabled = controls[i]->can_focus = controls[i]->animating = true;
        search();
        controls[1]->animating = controls[3]->can_focus = false;
        controls[2]->focused = true;
        search();
        call<XIIIControl*>(l, "XIIICell::focus_previous", c, none, false);
        call<XIIIControl*>(l, "XIIICell::focus_next", c, none, false);
        controls[2]->focused = false;
        for (const char* const name : {"disable_all", "leave_all"}) call<XIIIControl*>(l, std::string("XIIICell::") + name, c);
        call<XIIIControl*>(l, "XIIICell::enable_all", c, controls[2]);
        call<XIIIControl*>(l, "XIIICell::enable_all", c, none);
        call<XIIIControl*>(l, "XIIICell::focus_first", c, true);
        call<XIIIControl*>(l, "XIIICell::focus_next", c, controls[2], true);
        call<XIIIControl*>(l, "XIIICell::focus_previous", c, controls[2], true);
        call(l, "XIIICell::print", c, true);
        call(l, "XIIICell::do_activate", c);
        for (const char* const name : {"do_start", "do_select_frame", "do_stop"}) call(l, std::string("XIIICell::") + name, c);
        call(l, "XIIICell::do_abort_reference_to", c, controls[0]);
        call(l, "XIIICell::do_abort_reference_to", c, controls[0]);
        call(l, "XIIICell::do_clear", c);
        call(l, "XIIICell::do_unload", c);
        call(l, "XIIICell::do_free", c);
    });
}
TEST_F(Base, Pages) {
    play([] {
        const Library& l = kProgram;
        FakeEngine fake;
        call<XIIIComplexControl*>(l, "XIIIComplexControl::XIIIComplexControl", room<XIIIComplexControl>());
        XIIIPage* const p = call<XIIIPage*>(l, "XIIIPage::XIIIPage", room<XIIIPage>());
        const auto run = [&](const char* name, auto... a) { call(l, std::string("XIIIPage::") + name, p, a...); };
        const auto number = [&](const char* name, auto... a) { return call<int32_t>(l, std::string("XIIIPage::") + name, p, a...); };
        auto* const font = room<XIIIFontNode>();
        font->height = 12;
        font->space_width = 4;
        font->gap = 1;
        font->cell_width = 9;
        XIIIGraphicNode* letter = nullptr;
        for (int c = 'a'; c < 256; c += c == 'z' ? 'Z' : 1) {
            letter = construct_graphic_node(l, room<XIIIGraphicNode>());
            letter->width = 3 + c % 7;
            letter->height = 12;
            font->letters[c].value = guest::to_guest(letter);
        }
        run("set_up_horizontal_bar");                 // without a font
        run("set_up_vertical_bar");
        fake.engine->font.value = guest::to_guest(font);
        run("set_font", static_cast<XIIIFontNode*>(nullptr));
        run("set_font", font);
        XIIIGraphicNode* const paper = construct_graphic_node(l, room<XIIIGraphicNode>());
        paper->width = 100;
        paper->height = 10;                           // too low for a scroll bar
        call<XIIIGraphicNode*>(l, "XIIIPage::set_paper", p, paper);
        call<XIIIGraphicNode*>(l, "XIIIPage::set_paper", p, paper);
        for (const char* const name : {"set_text_width", "set_text_height"}) for (const int32_t size : {50, 200, 100, 120}) number(name, size, true);
        for (const int32_t lines : {0, 3, 20}) number("set_lines", lines, false);
        for (const int32_t v : {0, -1, 6}) { number("set_margin", v); number("set_tabulator", v ? v : 3); }
        for (const char* const name : {"scroll_horizontal", "scroll_vertical"}) for (const int32_t v : {-3, 5, 1000, 0}) run(name, v);
        for (int c = 0; c < 256; ++c) { call<bool>(l, "XIIIPage::is_part_of_word", p, uint32_t(c)); call<bool>(l, "XIIIPage::has_letter", p, uint32_t(c)); }
        auto* const x = room<int32_t>();
        for (const bool proportional : {true, false}) {
            run("set_proportional", proportional);
            for (const bool wrap : {false, true}) {
                run("set_wrap", wrap);
                run("set_x", 0);
                run("set_y", 0);
                for (const char* const text : {"", "abc", "two words\tand a tabulator", "line\nnext\vdown", "a very long text that does not fit into one line of the page", "averyverylongwordthatisalsotoolongforthepage x", "A \x01 "}) {
                    number("print", chars(text));
                    number("print_words", chars(text));
                    number("print_centered", chars(text));
                    number("print_escaped", chars(text), uint32_t('a'));
                    number("print_escaped", chars(text), uint32_t(' '));
                }
                for (const uint32_t c : {'a', 'Z', ' ', '\t', '\n', '\v', '\0'}) run("put_character", c);
                for (const char* const name : {"print_space", "print_tabulator", "line_feed", "new_line"}) run(name);
                run("print_letter", uint32_t('b'));
                number("next_x", letter, 5);
                number("next_x", static_cast<XIIIGraphicNode*>(nullptr), 5);
                for (const uint32_t c : {'b', ' ', 'z'}) { *x = 110; call<bool>(l, "XIIIPage::goes_over", p, c, x); }
            }
        }
        run("clear_paper");
        port::Original<void(XIIIPage*, const char*, int, const char*)>::call(place_of(l, "XIIIPage::print(format)"), port::Convention::Cdecl, p, chars("%i of %s"), 12, chars("many"));
        port::Original<void(XIIIPage*, const char*, int)>::call(place_of(l, "XIIIPage::print_centered(format)"), port::Convention::Cdecl, p, chars("%04x"), 255);
        auto* const step = room<int32_t>();
        run("begin", step, 3, 4, font, false, 0u);
        call(l, "XIIIPage::do_abort_reference_to", p, paper);
        call(l, "XIIIPage::do_abort_reference_to", p, paper);
        call(l, "XIIIPage::do_clear", p);
    });
}
TEST_F(Base, NamesOfFiles) {
    play([] {
        char* const extension = guest::ptr<char>(guest::alloc(64));
        for (const char* const name : {"", "a", ".", "a.b", ".b", "a.", "name.txt", "folder.x\\name", "folder\\name.x.long", "c:a.b", "a.c:", "c:", "a*b", "?"}) {
            call<bool>(kPlatform, "has_extension", chars(name));
            call<bool>(kPlatform, "copy_extension", chars(name), extension);
            call<bool>(kPlatform, "has_wildcards", chars(name));
        }
        call<bool>(kPlatform, "has_wildcards", static_cast<char*>(nullptr));
        for (const uint32_t v : {0u, 1u, 2u, 12u, 0x80000000u, 0xf800u}) call<int>(kPlatform, "trailing_zeros", v);
        for (const Library* const l : {&kProgram, &kPlatform}) for (const uint32_t flags : {0u, 1u}) call<Object*>(*l, "Object::delete", construct_object(*l, guest::ptr<Object>(guest::alloc(16))), flags);
    });
}
TEST_F(Base, ResourcesOfAMission) {
    play([] {
        const Library& l = kProgram;
        FakeEngine fake;
        XIIILevel* const level = construct_level(l, room<XIIILevel>());
        XIIILevel::Own::do_populate(level);
        fake.engine->level.value = guest::to_guest(level);

        auto* const cache = room<SequenceCache>();
        construct_xiii_list(l, cache);
        XIIIList* const source = construct_xiii_list(l, room<XIIIList>());
        source->append(construct_xiii_node(l, room<XIIINode>()));
        CachedSequence* s[4];
        for (CachedSequence*& x : s) x = call<CachedSequence*>(l, "SequenceCache::add", cache, source);
        for (const int i : {1, 1, 3, 0, 2}) call(l, "CachedSequence::use", s[i]);
        for (const int i : {1, 1, 1, 3, 2, 0, 0}) call(l, "CachedSequence::release", s[i]);
        call(l, "SequenceCache::do_clear", cache);

        auto* const circles = call<SelectionResource*>(l, "create_selection_resource");
        call(l, "SelectionResource::set_steps", circles, 10);
        circles->colors = 3;
        circles->sizes = 2;
        circles->array.reserve(60, 4);
        for (uint32_t i = 0; i < 60; ++i) circles->items()[i].value = i + 1;
        for (const float health : {-1.0f, 0.0f, 0.05f, 0.1f, 0.3f, 0.7f, 0.99999f, 1.0f, 3.0f}) for (const int color : {0, 2}) call<addr>(l, "SelectionResource::circle", circles, color, 1, health);
        for (uint32_t i = 0; i < 60; ++i) circles->items()[i].value = 0;

        auto* const gore = call<GoreResourceSet*>(l, "create_gore_resource_set");
        gore->array.reserve(20, 4);
        for (uint32_t i = 0; i < 20; ++i) {
            GoreResource* const stain = call<GoreResource*>(l, "create_gore_resource");
            stain->graphic.value = i + 1;
            gore->items()[i].value = guest::to_guest(stain);
        }
        for (const int sort : {0, 1, 2, 3}) for (const float part : {-0.5f, 0.0f, 0.2f, 0.3333f, 0.5f, 0.99f, 1.0f, 2.0f}) call<XIIIGraphicNode*>(l, "GoreResourceSet::stain", gore, sort, part);

        auto* const things = call<ThingResource*>(l, "create_thing_resource");
        call(l, "ThingResource::set_color_mode", things, 2);
        for (const int32_t i : {-1, 0, 5}) {
            call<XIIIObject*>(l, "ThingResource::at", things, i);
            call<int32_t>(l, "ThingResource::frames_of", things, i);
            call<addr>(l, "ThingResource::animation", things, i, 1, 2);
        }
        call<int32_t>(l, "ThingResource::part_count", things);

        for (const bool sound : {false, true}) {
            auto* const files = call<FileResources*>(l, sound ? "create_sound_file_resources" : "create_graphic_file_resources");
            const std::string need = sound ? "FileResources::need_sound" : "FileResources::need_graphic", drop = sound ? "FileResources::drop_sound" : "FileResources::drop_graphic";
            XIIINode* loaded[2];
            for (int i = 0; i < 2; ++i) {
                loaded[i] = sound ? static_cast<XIIINode*>(create_media_node(l)) : create_graphic_node(l);
                if (!sound) static_cast<XIIIGraphicNode*>(loaded[i])->width = 30 + i;
                set_text(&loaded[i]->name, i ? "second" : "first");
            }
            for (const int i : {0, 1, 0}) call(l, need, files, loaded[i]);
            for (const int i : {0, 0, 0, 1}) call(l, drop, files, loaded[i]);
            XIIIMemoryStream* const stream = construct_memory_stream(room<XIIIMemoryStream>());
            call<bool>(l, "FileResources::save_size", files, stream);
            stream->seek(0);
            call<bool>(l, "FileResources::load_size", files, stream);
            call<bool>(l, "FileResources::load_size", files, stream);
            call<XIIINode*>(l, sound ? "create_sound_file_resource" : "create_graphic_file_resource");
        }
        auto* const mask = call<ColorMask*>(l, "create_color_mask");
        mask->runs.value = guest::to_guest(chars("\x05\x03\x02\x09"));
        XIIIMemoryStream* const stream = construct_memory_stream(room<XIIIMemoryStream>());
        guest::ref<uint32_t>(mask->runs.value + 8) = 0;
        call<bool>(l, "ColorMask::save", mask, stream);
        stream->seek(0);
        mask->runs.value = 0;
        call<bool>(l, "ColorMask::load", mask, stream);
        call(l, "ColorMask::do_deactivate", mask);
        for (const char* const name : {"create_selection_resource", "create_gore_resource_set", "create_thing_resource"}) call<addr>(l, name);
    });
}
TEST_F(Base, Destructors) {
    play([] {
        for (const Library* const l : kAll) {
            for (const Function& f : g_functions[l->module + std::string(" destructor")]) port::Original<void(void*)>::call(f.at, f.convention, guest::ptr(guest::alloc(16)));
        }
    });
}
} // namespace
