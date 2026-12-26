#pragma once
// Text of the library: plain strings on the game's heap, and the growable tString.
#include "port/port.h"
#include <string>

namespace hgn::base {
using port::addr;

// Capital and small letters are equal, only A to Z. A missing text comes first. The sign says which one is first.
int compare_text(const char* a, const char* b);
char* make_lower(char* text);
char* make_upper(char* text);
// The next part of the text, without the characters in `between`; it is cut there. nullptr goes on in the last text, and after its end there is none.
char* next_part(char* text, const char* between);

// Names of files.
bool has_extension(const char* name);
bool copy_extension(const char* name, char* extension); // without the dot
bool has_wildcards(const char* name);

// `text` is the address of a pointer to a text on the heap; the old text is given back.
addr set_text(port::Ptr<char>* text, const char* value);   // the new text; 0 for none or when memory is missing
addr reserve_text(port::Ptr<char>* text, uint32_t length); // room for `length` characters and the end

// sprintf of the original compiler with the arguments of a 32-bit caller.
std::string format_text(const char* format, const uint32_t* arguments);

// tString. The capacity is a multiple of 32 and there is always a zero behind the text.
struct Text {
    port::Ptr<char> data;
    int32_t capacity, length;

    void construct() { data.value = 0; capacity = length = 0; }
    void clear();
    bool resize(int32_t wanted);                  // new characters are zero; 0 or less empties the text and returns false
    Text* assign(const Text& other);
    Text* assign(const char* text);
    Text* append(const char* text);
};
static_assert(sizeof(Text) == 12);

// A text of ours for functions that need it in the game's memory.
class GuestText {
    addr block_;
public:
    explicit GuestText(const std::string& text);
    ~GuestText();
    GuestText(const GuestText&) = delete;
    GuestText& operator=(const GuestText&) = delete;
    operator const char*() const { return guest::ptr<const char>(block_); }
};

void reserve_texts();                             // gets their memory now, before the first comparison

// A block of bytes that knows its size.
struct Block {
    port::Ptr<uint8_t> data;
    int32_t size;

    int32_t resize(int32_t wanted);               // the content is lost; returns the new size
    void clear();
};
static_assert(sizeof(Block) == 8);
} // namespace hgn::base
