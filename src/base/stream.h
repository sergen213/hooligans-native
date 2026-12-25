#pragma once
// XIIIStream: files and memory blocks that objects are loaded from and saved to. Numbers are stored with the high byte first.
#include "base/node.h"
#include "base/registry.h"

namespace hgn::base {
enum class StreamError : uint32_t { None, Unknown, Open, Close, Write, Read, Seek, Flush, Memory };
enum class SeekFrom : uint32_t { Start, Current, End };

#pragma pack(push, 1)
struct XIIIStream : XIIIList {
    static constexpr std::string_view kType = ".?AVXIIIStream@@";
    static constexpr uint32_t kDefaultVersion = 0x1070800;
    enum Slot : uint32_t {
        kSetError = kXIIIListSlots, kCatchError, kDumpError, kCheck, kSetFailed, kDoOpen, kDoClose, kDoRead, kDoWrite, kDoSeek, kDoFlush,
        kSetLimit, kSetGranularity, kSetVersion, kReadHeader, kWriteHeader, kXIIIStreamSlots
    };

    uint32_t limit;                               // passed to open(); nothing reads it
    uint32_t granularity;                         // memory streams grow in multiples of it
    StreamError error;
    uint32_t version;
    bool failed, is_open;

    StreamError set_error(StreamError e) { return port::virtual_call<StreamError>(this, kSetError, e); }
    bool check(bool good, StreamError e) { return port::virtual_call<bool>(this, kCheck, good, e); } // remembers the error; returns `good`
    uint32_t set_version(uint32_t v) { return port::virtual_call<uint32_t>(this, kSetVersion, v); } // 0 changes nothing
    // The version of the file, 0 when it is not a file of the game.
    uint32_t read_header() { return port::virtual_call<uint32_t>(this, kReadHeader); }
    uint32_t write_header(uint32_t v) { return port::virtual_call<uint32_t>(this, kWriteHeader, v); }

    bool open(uint32_t granularity, uint32_t limit);
    bool close();
    int32_t tell();
    int32_t seek(int32_t position);               // from the start; -1 when it fails

    // Buffers must be memory of the game (or a port::Temporary).
    bool read_some(void* buffer, uint32_t size, uint32_t* done);
    bool read(void* buffer, uint32_t size);
    bool write_some(const void* buffer, uint32_t size, uint32_t* done);
    bool write(const void* buffer, uint32_t size);

    bool read_bool(bool* value);
    bool read_mark(uint8_t* value) { return read(value, 1) && *value; } // fails when the byte is 0
    bool read_short(uint16_t* value);             // short, integer and integer64 set the value to 0 first
    bool read_integer(void* value);
    bool read_integer64(uint64_t* value);
    bool read_unsigned_byte(uint8_t* value);      // these leave the value alone when they fail
    bool read_unsigned_short(uint16_t* value);
    bool read_unsigned(uint32_t* value);
    bool write_byte(uint8_t value);
    bool write_short(uint16_t value);
    bool write_integer(uint32_t value);
    bool write_integer64(uint64_t value);

    bool read_text(port::Ptr<char>* text);
    bool read_text(Text* text);
    bool read_block(Block* block);
    bool write_text(const char* text);            // length and characters
    bool write_text(const Text& text);
    bool write_block(const Block& block);
    int32_t read_line(char* buffer);              // up to a line feed; returns the length
    uint32_t read_chars(char* buffer, uint32_t size); // up to a zero in the file; the position is set behind it
    bool write_chars(const char* text, bool new_line); // plain text with CR LF at the end of lines
    bool write_byte_times(uint8_t value, uint32_t count);

    struct Own {
        static StreamError set_error(XIIIStream*, StreamError);
        static bool check(XIIIStream*, bool good, StreamError);
        static bool set_failed(XIIIStream* s, bool failed) { return s->failed = failed; }
        static int32_t do_seek(XIIIStream*, int32_t, SeekFrom) { return 0; }
        static bool do_flush(XIIIStream* s) { return s->failed; }
        static addr set_name(XIIIStream*, const char* text); // the settings of an open stream cannot be changed
        static uint32_t set_limit(XIIIStream*, uint32_t);
        static uint32_t set_granularity(XIIIStream*, uint32_t);
        static uint32_t set_version(XIIIStream*, uint32_t);
        static uint32_t read_header(XIIIStream*);
        static uint32_t write_header(XIIIStream*, uint32_t version);
    };
};
static_assert(sizeof(XIIIStream) == 0x46);

struct XIIIMemoryStream : XIIIStream {
    enum Slot : uint32_t { kSetSize = kXIIIStreamSlots, kGrow, kSetGrowth };

    port::Ptr<uint8_t> data;
    uint32_t size, position, growth;              // growth 0: the block keeps its size
    bool owns;                                    // the block belongs to the stream; otherwise it only looks at it

    bool open(void* block, uint32_t size, uint32_t granularity, uint32_t limit); // reads and writes the given block

    struct Own {
        static bool do_open(XIIIMemoryStream*);
        static bool do_close(XIIIMemoryStream*);
        static bool do_read(XIIIMemoryStream*, void* buffer, uint32_t size, uint32_t* done);
        static bool do_write(XIIIMemoryStream*, const void* buffer, uint32_t size, uint32_t* done);
        static int32_t do_seek(XIIIMemoryStream*, int32_t distance, SeekFrom);
        static uint32_t set_size(XIIIMemoryStream*, uint32_t);
        static bool grow(XIIIMemoryStream*, uint32_t missing);
        static uint32_t set_growth(XIIIMemoryStream*, uint32_t);
    };
};
static_assert(sizeof(XIIIMemoryStream) == 0x57);

struct XIIIFileStream : XIIIStream {
    static constexpr std::string_view kType = ".?AVXIIIFileStream@@";
    enum Slot : uint32_t { kSetHandle = kXIIIStreamSlots, kGetHandle, kSetFileMode, kSetOpenMode, kSetShareMode, kOpenCompound };

    addr handle;
    addr compound;                                // archive in which the file lies; then the handle belongs to the archive
    uint32_t file_mode, open_mode, share_mode, system_error;

    addr get_handle() { return port::virtual_call<addr>(this, kGetHandle); }
    addr fetch_handle() { get_handle(); return handle; } // opens the file when that has not happened yet
    addr open_compound(addr archive) { return port::virtual_call<addr>(this, kOpenCompound, archive); }
    bool open(const char* file, uint32_t file_mode, uint32_t open_mode, uint32_t share_mode, uint32_t granularity, uint32_t limit);
    bool open_for_reading(const char* file, uint32_t granularity, uint32_t limit);

    struct Own {
        static void do_free(XIIIFileStream*);
        static void catch_error(XIIIFileStream*);
        static void dump_error(XIIIFileStream*);
        static bool do_open(XIIIFileStream*);
        static bool do_close(XIIIFileStream*);
        static bool do_read(XIIIFileStream*, void* buffer, uint32_t size, uint32_t* done);
        static bool do_write(XIIIFileStream*, const void* buffer, uint32_t size, uint32_t* done);
        static int32_t do_seek(XIIIFileStream*, int32_t distance, SeekFrom);
        static bool do_flush(XIIIFileStream*);
        static addr set_handle(XIIIFileStream*, addr);
        static addr get_handle(XIIIFileStream*);
        static uint32_t set_file_mode(XIIIFileStream*, uint32_t);
        static uint32_t set_open_mode(XIIIFileStream*, uint32_t);
        static uint32_t set_share_mode(XIIIFileStream*, uint32_t);
        static addr open_compound(XIIIFileStream*, addr archive);
    };
};
static_assert(sizeof(XIIIFileStream) == 0x5e);
#pragma pack(pop)

XIIIStream* construct_stream(XIIIStream*);        // only the program has streams
XIIIMemoryStream* construct_memory_stream(XIIIMemoryStream*);
void destruct_memory_stream(XIIIMemoryStream*);
XIIIFileStream* construct_file_stream(XIIIFileStream*);
XIIIObject* load_object_file(uint32_t folder, const char* file, uint32_t base_folder, XIIIObject* owner); // from the open archive or the disk

bool read_object(const Library&, XIIIStream*, port::Ptr<XIIIObject>*); // a byte says whether there is one; false when it cannot be loaded
bool write_object(const Library&, XIIIStream*, const port::Ptr<XIIIObject>*);
bool load_property(XIIIObject*, XIIIStream*, const Property*, void* value); // true without reading when the file is older than the property
bool save_property(XIIIObject*, XIIIStream*, const Property*, const void* value);
} // namespace hgn::base
