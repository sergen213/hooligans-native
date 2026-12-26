#pragma once
// Small helpers to build the interface of a mission: new sprites, pages and texts for the original.
#include "play/panels.h"
#include "ui/buttons.h"
#include "ui/fonts.h"
#include <cstdio>
#include <cstring>

namespace hgn::play::parts {
inline constexpr int32_t kStepsPerPulse = 24;
inline constexpr Color kPurple{255, 0, 255}, kBlack{0, 0, 0};
template <class T, class Construct> T* make(Construct construct, uint32_t size = sizeof(T)) {
    auto* const object = guest::ptr<T>(allocate(size));
    return object ? construct(object) : nullptr;
}
template <class T = XIIISprite> T* make_sprite(addr table) { // 0: a plain sprite
    return make<T>([table](T* s) {
        sprite::construct(s);
        if (table) use_table(s, table);
        return s;
    });
}
template <class T = XIIIPage> T* make_page() { return make<T>([](T* p) { construct_page(kProgram, p); return p; }); }
template <class T = XIIIButton> T* make_button(addr table) {
    return make<T>([table](T* b) {
        button::construct(b);
        use_table(b, table);
        return b;
    });
}
inline void set_key(XIIIGraphicNode* g) { call(g, XIIIGraphicNode::kSetDefaultSourceKey); }
inline void clear(XIIIPage* p) { call(p, XIIIPage::kClearPaper); }
inline void set_x(XIIIPage* p, int32_t x) { call(p, XIIIPage::kSetX, x); }
inline void set_y(XIIIPage* p, int32_t y) { call(p, XIIIPage::kSetY, y); }

// A short text that the original can read as well.
class Name {
    struct Letters { char text[272]; };
    port::Temporary<Letters> letters_;
    bool there_ = true;
public:
    explicit Name(const char* text) : there_(text) { if (text) std::snprintf(letters_->text, sizeof(Letters), "%s", text); }
    template <class... A> Name(const char* format, A... arguments) { std::snprintf(letters_->text, sizeof(Letters), format, arguments...); }
    operator const char*() const { return there_ ? letters_->text : nullptr; }
};
template <class... A> void print(XIIIPage* p, const char* format, A... arguments) { p->print(Name(format, arguments...)); }
template <class... A> void print_centered(XIIIPage* p, const char* format, A... arguments) { call(p, XIIIPage::kPrintCentered, static_cast<const char*>(Name(format, arguments...))); }
} // namespace hgn::play::parts
