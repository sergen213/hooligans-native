#pragma once
// XIIIGraphicNode, a picture with the way it is drawn, and XIIIGraphicList, the pictures of a level or of the program.
#include "base/image.h"
#include "base/platform.h"
#include "base/sorted_list.h"

namespace hgn::base {
#pragma pack(push, 1)
struct XIIIGraphicNode : XIIINode {
    static constexpr std::string_view kType = ".?AVXIIIGraphicNode@@";
    using Color = platform::Color;
    // Flags. A node is either in the file of its level with all pixels, or only with its name.
    static constexpr uint32_t kOwnPixels = 1;     // the data does not come from the file `name`
    static constexpr uint32_t kSpare = 2;         // one of the list's temporary pictures
    static constexpr uint32_t kSpareInUse = 4;
    static constexpr uint32_t kStorePixels = 8;
    enum Slot : uint32_t {
        kLoadPixels = kXIIINodeSlots, kSavePixels, kProperties, kDoCreateLock = 90, kTakeImage, kGiveImage, kSetStorePixels, kMoveTo, kSetSize, kSetStretch,
        kClearSourceKey, kSetDefaultSourceKey, kSetSourceKey, kSetSourceKeys, kClearTargetKey, kSetTargetKey, kSetTargetKeys, kSetFillColor, kSetAlpha, kXIIIGraphicNodeSlots
    };

    platform::Blit blit;                          // place and transparent colours
    int32_t width, height;
    Color fill_color;                             // also of the paper of a new picture
    uint8_t unused;
    addr canvas;                                  // the locked pixels, between create_lock() and release_lock()
    uint32_t pen_color;                           // value of a pixel
    addr alpha;
    bool alpha_blending, alpha_info;              // drawn half transparent; and with a value for each pixel
    uint8_t alpha_factor;                         // for all pixels, without alpha_info
    bool stretch;
    addr device_context;

    void set_fill_color(const Color* c) { port::virtual_call<void>(this, kSetFillColor, c); }
    void set_alpha(addr value) { port::virtual_call<void>(this, kSetAlpha, value); }
    void move_to(int32_t left, int32_t top) { port::virtual_call<void>(this, kMoveTo, left, top); }

    void give_back();                             // to the spare pictures of its list
    void fill();                                  // with the fill colour
    void fill_with(const Color* color);
    uint32_t pixel_at(int32_t x, int32_t y) const;
    XIIIGraphicNode* copy(XIIIGraphicNode* from, int32_t left, int32_t top); // `from`, or null with a message
    XIIIGraphicNode* copy_part(XIIIGraphicNode* from, int32_t from_left, int32_t from_top, int32_t to_left, int32_t to_top, int32_t w, int32_t h);
    void render_to(addr viewport, int32_t left, int32_t top);
    void replace_ink_and_paper(int32_t left, int32_t top, int32_t w, int32_t h, const Color* ink, const Color* paper, const Color* new_ink, const Color* new_paper);
    void replace_paper(int32_t left, int32_t top, int32_t w, int32_t h, const Color* paper, const Color* new_ink, const Color* new_paper);

    // Drawing with the pen colour at the selected pixel, on a locked picture.
    addr create_lock();
    void release_lock();
    void draw_frame(int32_t w, int32_t h);
    void draw_box(int32_t w, int32_t h);
    void draw_ellipse(int32_t radius_x, int32_t radius_y);
    void flood(int32_t x, int32_t y, uint32_t border);
    void flood_row(int32_t x, int32_t y, uint32_t border);
    void flood_column(int32_t x, int32_t y, uint32_t border);

    void end_alpha() { alpha_info = alpha_blending = false; }
    void set_alpha_factor(uint8_t factor) { alpha_blending = true; alpha_factor = factor; alpha_info = false; }
    void load_alpha();

    struct Own {
        static bool do_assign(XIIIGraphicNode*, XIIIObject* other);
        static void do_free(XIIIGraphicNode*);
        static bool do_save_to(const Library&, XIIIGraphicNode*, XIIIStream*);
        static bool load_pixels(const Library&, XIIIGraphicNode*, XIIIStream*);
        static bool save_pixels(const Library&, XIIIGraphicNode*, XIIIStream*);
        static void dump_fields(XIIIGraphicNode*);
        static void set_data(XIIIGraphicNode*, addr graphic);
        static void do_unload(XIIIGraphicNode*);
        static addr load(XIIIGraphicNode*);
        static addr copy_data(XIIIGraphicNode*);
        static bool take_image(XIIIGraphicNode*, Image*);
        static bool give_image(XIIIGraphicNode*, Image*);
        static void set_store_pixels(XIIIGraphicNode*, bool store);
        static void move_to(XIIIGraphicNode* n, int32_t left, int32_t top) { n->blit.left = left; n->blit.top = top; }
        static void set_size(XIIIGraphicNode*, int32_t w, int32_t h); // only of a node without picture
        static void set_stretch(XIIIGraphicNode* n, bool on) { n->stretch = on; }
        static void clear_source_key(XIIIGraphicNode* n) { n->blit.keys.source.mode = platform::ColorKey::None; }
        static void set_default_source_key(XIIIGraphicNode*);
        static void set_source_key(XIIIGraphicNode*, const Color*);
        static void set_source_keys(XIIIGraphicNode*, const Color* first, const Color* last);
        static void clear_target_key(XIIIGraphicNode* n) { n->blit.keys.target.mode = platform::ColorKey::None; }
        static void set_target_key(XIIIGraphicNode*, const Color*);
        static void set_target_keys(XIIIGraphicNode*, const Color* first, const Color* last);
        static void set_fill_color(XIIIGraphicNode* n, const Color* c) { n->fill_color = *c; }
        static void set_alpha(XIIIGraphicNode*, addr alpha);
    };

private:
    void unlock();
    void unselect();
    addr load_alpha_file();
    void blend(addr to, addr from, int32_t w, int32_t h) const;
    void copy_failed(const XIIIGraphicNode* from) const;
};
static_assert(sizeof(XIIIGraphicNode) == 104 && offsetof(XIIIGraphicNode, canvas) == 0x54);

struct XIIIGraphicList : XIIISortedList {
    static constexpr std::string_view kType = ".?AVXIIIGraphicList@@";
    static constexpr uint32_t kFromFiles = 4;     // flag: names can stand for files with a stored XIIIGraphicNode
    static constexpr uint32_t kStoreAsImage = 8;  // flag: pixels are stored in the format of `image`

    port::Ptr<Image> image;

    XIIIGraphicNode* add_filled(int32_t w, int32_t h, const platform::Color* color, bool shared, uint32_t key); // shared: the same one for equal wishes
    XIIIGraphicNode* add_empty(int32_t w, int32_t h);
    XIIIGraphicNode* add_file(const char* name);
    XIIIGraphicNode* add_file_at(const char* name, int32_t left, int32_t top, bool with_alpha);
    XIIIGraphicNode* borrow(int32_t w, int32_t h); // a spare picture that is at least so large
    void take_back(XIIIGraphicNode* node);

    struct Own {
        static void do_free(XIIIGraphicList*);
        static void set_from_files(XIIIGraphicList*, bool on);
        static void set_image_format(XIIIGraphicList*, const Image* from);
    };
};
static_assert(sizeof(XIIIGraphicList) == 60);
#pragma pack(pop)

XIIIGraphicNode* construct_graphic_node(const Library&, XIIIGraphicNode*);
XIIIGraphicNode* create_graphic_node(const Library&);
XIIIGraphicList* construct_graphic_list(const Library&, XIIIGraphicList*);
XIIIGraphicList* create_graphic_list(const Library&);
} // namespace hgn::base
