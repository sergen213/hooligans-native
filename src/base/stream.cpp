#include "base/stream.h"
#include "base/debug.h"
#include <algorithm>
#include <array>
#include <bit>

namespace hgn::base {
using port::Temporary;
namespace {
constexpr uint32_t kSignature = 0x58494949;       // "XIII"
template <class T> bool read_swapped(XIIIStream* stream, T* value) {
    if (!stream->read(value, sizeof(T))) return false;
    *value = std::byteswap(*value);
    return true;
}
template <class T> bool read_checked(XIIIStream* stream, T* value) {
    Temporary<uint32_t> room;
    if (!stream->read(&*room, sizeof(T))) return false;
    T v;
    std::memcpy(&v, &*room, sizeof v);
    *value = std::byteswap(v);
    return true;
}
template <class T> bool write_swapped(XIIIStream* stream, T value) {
    Temporary<std::array<uint32_t, 2>> room;
    value = std::byteswap(value);
    std::memcpy(&*room, &value, sizeof value);
    return stream->write(&*room, sizeof value);
}
} // namespace

bool XIIIStream::open(uint32_t granularity_, uint32_t limit_) {
    port::virtual_call<uint32_t>(this, kSetGranularity, granularity_);
    port::virtual_call<uint32_t>(this, kSetLimit, limit_);
    return is_open = check(port::virtual_call<bool>(this, kDoOpen), StreamError::Open);
}
bool XIIIStream::close() {
    if (is_open && check(port::virtual_call<bool>(this, kDoClose), StreamError::Close)) is_open = false;
    return !is_open;
}
int32_t XIIIStream::tell() {
    const int32_t at = port::virtual_call<int32_t>(this, kDoSeek, 0, SeekFrom::Current);
    check(at != -1, StreamError::Seek);
    return at;
}
int32_t XIIIStream::seek(int32_t position) {
    const int32_t at = port::virtual_call<int32_t>(this, kDoSeek, position, SeekFrom::Start);
    check(at != -1, StreamError::Seek);
    return at;
}

bool XIIIStream::read_some(void* buffer, uint32_t size, uint32_t* done) { return check(port::virtual_call<bool>(this, kDoRead, buffer, size, done), StreamError::Read); }
bool XIIIStream::write_some(const void* buffer, uint32_t size, uint32_t* done) { return check(port::virtual_call<bool>(this, kDoWrite, buffer, size, done), StreamError::Write); }
bool XIIIStream::read(void* buffer, uint32_t size) {
    Temporary<uint32_t> done;
    return read_some(buffer, size, &*done) && *done == size;
}
bool XIIIStream::write(const void* buffer, uint32_t size) {
    Temporary<uint32_t> done;
    return write_some(buffer, size, &*done) && *done == size;
}

bool XIIIStream::read_bool(bool* value) {
    auto* const byte = reinterpret_cast<uint8_t*>(value);
    if (!read(byte, 1)) return false;
    *byte = *byte != 0;
    return true;
}
bool XIIIStream::read_short(uint16_t* value) { *value = 0; return read_swapped(this, value); }
bool XIIIStream::read_integer(void* value) { auto* const v = static_cast<uint32_t*>(value); *v = 0; return read_swapped(this, v); }
bool XIIIStream::read_integer64(uint64_t* value) {
    std::memset(value, 0, 8);
    if (!read(value, 8)) return false;
    uint64_t v;
    std::memcpy(&v, value, 8);
    v = std::byteswap(v);
    std::memcpy(value, &v, 8);
    return true;
}
bool XIIIStream::read_unsigned_byte(uint8_t* value) { return read_checked(this, value); }
bool XIIIStream::read_unsigned_short(uint16_t* value) { return read_checked(this, value); }
bool XIIIStream::read_unsigned(uint32_t* value) { return read_checked(this, value); }
bool XIIIStream::write_byte(uint8_t value) { return write_swapped(this, value); }
bool XIIIStream::write_short(uint16_t value) { return write_swapped(this, value); }
bool XIIIStream::write_integer(uint32_t value) { return write_swapped(this, value); }
bool XIIIStream::write_integer64(uint64_t value) { return write_swapped(this, value); }

bool XIIIStream::read_text(port::Ptr<char>* text) {
    release(text);
    Temporary<uint32_t> length;
    if (!read_swapped(this, &*length)) return false;
    if (!*length) return true;
    if (!reserve_text(text, *length)) return false;
    if (read(text->get(), *length)) { text->get()[*length] = 0; return true; }
    release(text);
    return false;
}
bool XIIIStream::read_text(Text* text) {
    Temporary<uint32_t> length;
    if (read_swapped(this, &*length)) {
        if (!text->resize(int32_t(*length))) { if (!*length) return true; }
        else if (read(text->data.get(), *length)) return true;
    }
    text->clear();
    return false;
}
bool XIIIStream::read_block(Block* block) {
    Temporary<uint32_t> size;
    if (read_swapped(this, &*size)) {
        if (!block->resize(int32_t(*size))) { if (!*size) return true; }
        else if (read(block->data.get(), *size)) return true;
    }
    block->clear();
    return false;
}
bool XIIIStream::write_text(const char* text) {
    const uint32_t length = text ? uint32_t(std::strlen(text)) : 0;
    return write_integer(length) && (!length || write(text, length));
}
bool XIIIStream::write_text(const Text& text) { return write_integer(uint32_t(text.length)) && (!text.length || write(text.data.get(), uint32_t(text.length))); }
bool XIIIStream::write_block(const Block& block) { return write_integer(uint32_t(block.size)) && (!block.size || write(block.data.get(), uint32_t(block.size))); }
int32_t XIIIStream::read_line(char* buffer) {
    Temporary<char> c;
    for (int32_t n = 0;;) {
        buffer[n] = read(&*c, 1) ? *c : char(0);
        if (!buffer[n]) return n;
        if (buffer[n] == '\n') { buffer[n] = 0; return n; }
        if (buffer[n] != '\r') ++n;
    }
}
uint32_t XIIIStream::read_chars(char* buffer, uint32_t size) {
    Temporary<uint32_t> done;
    if (!read_some(buffer, size, &*done)) return 0;
    if (!*done) { if (size) *buffer = 0; return 0; }
    const uint32_t length = uint32_t(strnlen(buffer, *done));
    if (length < *done) {
        const int32_t at = port::virtual_call<int32_t>(this, kDoSeek, int32_t(length - *done) + 1, SeekFrom::Current);
        check(at != -1, StreamError::Seek);
        if (at < 0) return 0;
    }
    if (length < size) buffer[length] = 0;
    return length;
}
bool XIIIStream::write_chars(const char* text, bool new_line) {
    for (; *text; ++text) {
        if (*text == '\n' && !write_byte('\r')) return false;
        if (!write_byte(uint8_t(*text))) return false;
    }
    return !new_line || (write_byte('\r') && write_byte('\n'));
}
bool XIIIStream::write_byte_times(uint8_t value, uint32_t count) {
    for (; count; --count) if (!write_byte(value)) return false;
    return failed;                                // so in the original: false when all went well
}

XIIIStream* construct_stream(XIIIStream* stream) {
    construct_xiii_list(kProgram, stream);
    stream->table = kProgram.at(0x4f392c);
    stream->limit = 0;
    stream->granularity = 1;
    stream->error = StreamError::Unknown;         // until it is opened
    stream->version = XIIIStream::kDefaultVersion;
    stream->failed = true;
    stream->is_open = false;
    return stream;
}
StreamError XIIIStream::Own::set_error(XIIIStream* stream, StreamError error) {
    static constexpr const char* kTexts[] = {"Unknown error", "Unknown failure", "Cannot open stream", "Cannot close stream", "Cannot write to stream",
        "Cannot read from stream", "Cannot seek position", "Cannot flush stream", "Out of memory"};
    stream->error = error;
    port::virtual_call<void>(stream, kCatchError);
    if (port::virtual_call<bool>(stream, kSetFailed, stream->error != StreamError::None) && debug_level() >= 3) {
        const auto code = uint32_t(stream->error);
        write_debug_text("XIIIStream::SetError() ");
        write_debug_text(code < std::size(kTexts) ? kTexts[code] : kTexts[0]);
        write_debug_text(" (");
        if (stream->name) debug("Name={}, ", stream->name.get());
        debug("Data={:08X}", stream->data);
        port::virtual_call<void>(stream, kDumpError);
        debug(", Stream={})\n", name_of(stream));
    }
    return stream->error;
}
bool XIIIStream::Own::check(XIIIStream* stream, bool good, StreamError error) {
    stream->set_error(good ? StreamError::None : error);
    return good;
}
addr XIIIStream::Own::set_name(XIIIStream* stream, const char* text) { return stream->is_open ? stream->name.value : XIIINode::Own::set_name(stream, text); }
uint32_t XIIIStream::Own::set_limit(XIIIStream* stream, uint32_t limit) {
    if (!stream->is_open) stream->limit = limit > 0x7fffffff ? 0 : limit;
    return stream->limit;
}
uint32_t XIIIStream::Own::set_granularity(XIIIStream* stream, uint32_t granularity) {
    if (!stream->is_open) stream->granularity = granularity;
    return stream->granularity;
}
uint32_t XIIIStream::Own::set_version(XIIIStream* stream, uint32_t version) { return version ? stream->version = version : 0; }
uint32_t XIIIStream::Own::read_header(XIIIStream* stream) {
    Temporary<uint32_t> value;
    if (!read_swapped(stream, &*value) || *value != kSignature) return 0;
    *value = 0;
    return read_swapped(stream, &*value) ? stream->set_version(*value) : 0;
}
uint32_t XIIIStream::Own::write_header(XIIIStream* stream, uint32_t version) {
    if (!version) version = stream->version;
    return stream->write_integer(kSignature) && stream->write_integer(version) ? stream->set_version(version) : 0;
}

// ---- memory --------------------------------------------------------------------------------------------
XIIIMemoryStream* construct_memory_stream(XIIIMemoryStream* stream) {
    construct_stream(stream);
    stream->table = kProgram.at(0x4f3aac);
    stream->data.value = 0;
    stream->size = stream->position = stream->growth = 0;
    stream->owns = false;
    return stream;
}
void destruct_memory_stream(XIIIMemoryStream* stream) {
    if (stream->owns) guest::free(stream->data.value);
    stream->data.value = 0;
    stream->size = stream->position = 0;
    destruct_object(kProgram, stream);
}
bool XIIIMemoryStream::open(void* block, uint32_t size_, uint32_t granularity_, uint32_t limit_) {
    close();
    data.value = guest::to_guest(block);
    size = size_;
    growth = 0;
    owns = false;
    return XIIIStream::open(granularity_, limit_);
}
bool XIIIMemoryStream::Own::do_open(XIIIMemoryStream* stream) {
    if (stream->owns) stream->data.value = allocate(stream->size);
    return stream->data && stream->size;
}
bool XIIIMemoryStream::Own::do_close(XIIIMemoryStream* stream) {
    if (stream->owns) {
        guest::free(stream->data.value);
        stream->data.value = 0;
    }
    stream->size = stream->position = 0;
    return true;
}
bool XIIIMemoryStream::Own::do_read(XIIIMemoryStream* stream, void* buffer, uint32_t size, uint32_t* done) {
    *done = 0;
    if (!stream->data || !stream->size || !buffer) return false;
    *done = std::min(size, stream->size - stream->position);
    if (*done) std::memmove(buffer, stream->data.get() + stream->position, *done);
    stream->position += *done;
    return true;
}
namespace {
bool make_room(XIIIMemoryStream* stream, uint32_t bytes) {
    return stream->is_open && stream->owns && stream->growth && stream->check(port::virtual_call<bool>(stream, XIIIMemoryStream::kGrow, bytes), StreamError::Memory);
}
} // namespace
bool XIIIMemoryStream::Own::do_write(XIIIMemoryStream* stream, const void* buffer, uint32_t size, uint32_t* done) {
    *done = 0;
    if (!stream->data || !stream->size || !buffer) return false;
    if (size > stream->size - stream->position && !make_room(stream, size)) return false;
    *done = size;
    if (!size) return false;                      // fault of the original
    std::memmove(stream->data.get() + stream->position, buffer, size);
    stream->position += *done;
    return true;
}
int32_t XIIIMemoryStream::Own::do_seek(XIIIMemoryStream* stream, int32_t distance, SeekFrom from) {
    if (!stream->data || !stream->size) return -1;
    if (from == SeekFrom::Current) distance += int32_t(stream->position);
    if (from == SeekFrom::End) distance += int32_t(stream->size);
    if (distance < 0) return -1;
    if (uint32_t(distance) > stream->size && !make_room(stream, uint32_t(distance) - stream->size)) return -1;
    stream->position = uint32_t(distance);
    return distance;
}
uint32_t XIIIMemoryStream::Own::set_size(XIIIMemoryStream* stream, uint32_t size) {
    if (!stream->owns || !stream->is_open || !size || size == stream->size) return 0;
    const addr moved = guest::realloc(stream->data.value, (size + 15) & ~15u, false);
    if (!moved) return 0;
    stream->data.value = moved;
    stream->size = size;
    if (stream->position > size) stream->seek(int32_t(size));
    return stream->size;
}
bool XIIIMemoryStream::Own::grow(XIIIMemoryStream* stream, uint32_t missing) {
    const uint32_t step = stream->granularity;
    if (!step) return false;                      // the original divides by zero
    const uint32_t wanted = (stream->growth + step + missing + stream->size - 1) / step * step;
    return wanted > stream->size && port::virtual_call<uint32_t>(stream, kSetSize, wanted);
}
uint32_t XIIIMemoryStream::Own::set_growth(XIIIMemoryStream* stream, uint32_t growth) {
    const uint32_t step = stream->granularity;
    if (!stream->owns || !step) return 0;
    const uint32_t rounded = (step + growth - 1) / step * step;
    return rounded ? stream->growth = rounded : 0;
}

// ---- files ---------------------------------------------------------------------------------------------
namespace {
constexpr auto kCdecl = port::Convention::Cdecl;
constexpr port::Original<bool(addr)> kCloseFile{"xiiigame", 0x1001ca90, kCdecl}, kFlushFile{"xiiigame", 0x1001cb40, kCdecl};
constexpr port::Original<uint32_t()> kGetFileError{"xiiigame", 0x1001cb60, kCdecl};
constexpr port::Original<addr(const char*, uint32_t, uint32_t, uint32_t)> kOpenFile{"xiiigame", 0x1001c990, kCdecl};
constexpr port::Original<bool(addr, void*, uint32_t, uint32_t*)> kReadFile{"xiiigame", 0x1001cab0, kCdecl};
constexpr port::Original<bool(addr, const void*, uint32_t, uint32_t*)> kWriteFile{"xiiigame", 0x1001caf0, kCdecl};
constexpr port::Original<int32_t(addr, int32_t, SeekFrom)> kSeekFile{"xiiigame", 0x1001cb20, kCdecl};
constexpr port::Original<addr(addr)> kGetCompoundFile{"xiiigame", 0x1001c790, kCdecl};
constexpr port::Original<addr()> kGetCompound{"xiiigame", 0x1001a580, kCdecl};
constexpr port::Original<addr(addr, const char*, int32_t*, uint32_t*)> kLookupCompound{"xiiigame", 0x1001b170, kCdecl};
constexpr port::Original<bool(const char*, uint32_t, char*)> kRelativeFileName{"xiiigame", 0x10017d20, kCdecl};
constexpr port::Original<bool(uint32_t, const char*, uint32_t, char*)> kAbsoluteFileName{"xiiigame", 0x10017bf0, kCdecl};
} // namespace

XIIIFileStream* construct_file_stream(XIIIFileStream* stream) {
    construct_stream(stream);
    stream->table = kProgram.at(0x4f3c3c);
    stream->handle = stream->compound = 0;
    stream->file_mode = stream->open_mode = stream->share_mode = stream->system_error = 0;
    return stream;
}
bool XIIIFileStream::open(const char* file, uint32_t file_mode_, uint32_t open_mode_, uint32_t share_mode_, uint32_t granularity_, uint32_t limit_) {
    close();
    set_name(file);
    port::virtual_call<uint32_t>(this, kSetFileMode, file_mode_);
    port::virtual_call<uint32_t>(this, kSetOpenMode, open_mode_);
    port::virtual_call<uint32_t>(this, kSetShareMode, share_mode_);
    return XIIIStream::open(granularity_, limit_);
}
bool XIIIFileStream::open_for_reading(const char* file, uint32_t granularity_, uint32_t limit_) { return open(file, 2, 2, 0, granularity_, limit_); }
void XIIIFileStream::Own::do_free(XIIIFileStream* stream) {
    if (!stream->compound) kCloseFile(stream->handle);
    stream->compound = stream->handle = 0;
    XIIINode::Own::do_free(stream);
}
void XIIIFileStream::Own::catch_error(XIIIFileStream* stream) { stream->system_error = kGetFileError(); }
void XIIIFileStream::Own::dump_error(XIIIFileStream* stream) { debug(", Error={:X}", stream->system_error); }
bool XIIIFileStream::Own::do_open(XIIIFileStream* stream) {
    if (stream->compound) return true;
    const addr handle = kOpenFile(stream->name.get(), stream->file_mode, stream->open_mode, stream->share_mode);
    return port::virtual_call<addr>(stream, kSetHandle, handle) != 0;
}
bool XIIIFileStream::Own::do_close(XIIIFileStream* stream) {
    if (stream->compound) stream->compound = 0;
    else if (stream->handle && !kCloseFile(stream->handle)) return false;
    stream->handle = 0;
    return true;
}
bool XIIIFileStream::Own::do_read(XIIIFileStream* stream, void* buffer, uint32_t size, uint32_t* done) { return kReadFile(stream->get_handle(), buffer, size, done); }
bool XIIIFileStream::Own::do_write(XIIIFileStream* stream, const void* buffer, uint32_t size, uint32_t* done) { return kWriteFile(stream->get_handle(), buffer, size, done); }
int32_t XIIIFileStream::Own::do_seek(XIIIFileStream* stream, int32_t distance, SeekFrom from) { return kSeekFile(stream->get_handle(), distance, from); }
bool XIIIFileStream::Own::do_flush(XIIIFileStream* stream) { return kFlushFile(stream->get_handle()); }
namespace {
uint32_t set_while_closed(XIIIFileStream* stream, uint32_t XIIIFileStream::* member, uint32_t value) {
    if (!stream->is_open) stream->*member = value;
    return stream->*member;
}
} // namespace
addr XIIIFileStream::Own::set_handle(XIIIFileStream* s, addr handle) { return set_while_closed(s, &XIIIFileStream::handle, handle); }
uint32_t XIIIFileStream::Own::set_file_mode(XIIIFileStream* s, uint32_t mode) { return set_while_closed(s, &XIIIFileStream::file_mode, mode); }
uint32_t XIIIFileStream::Own::set_open_mode(XIIIFileStream* s, uint32_t mode) { return set_while_closed(s, &XIIIFileStream::open_mode, mode); }
uint32_t XIIIFileStream::Own::set_share_mode(XIIIFileStream* s, uint32_t mode) { return set_while_closed(s, &XIIIFileStream::share_mode, mode); }
addr XIIIFileStream::Own::get_handle(XIIIFileStream* stream) {
    if (stream->compound) stream->handle = kGetCompoundFile(stream->compound);
    return stream->handle;
}
addr XIIIFileStream::Own::open_compound(XIIIFileStream* stream, addr archive) {
    stream->close();
    if (archive && (stream->handle = kGetCompoundFile(archive)) != 0) {
        stream->compound = archive;
        if (!static_cast<XIIIStream*>(stream)->open(0, 0)) stream->handle = stream->compound = 0;
    }
    return stream->compound;
}

XIIIObject* load_object_file(uint32_t folder, const char* file, uint32_t base_folder, XIIIObject* owner) {
    if (!file) return nullptr;
    const auto stream = guest::ptr<XIIIFileStream>(allocate(sizeof(XIIIFileStream)));
    if (!stream) return nullptr;
    construct_file_stream(stream);
    Temporary<std::array<char, 260>> path;
    XIIIObject* object = nullptr;
    if (stream->open_compound(kGetCompound()) && kRelativeFileName(file, base_folder, path->data())) {
        const int32_t before = stream->tell();
        Temporary<int32_t> index;
        Temporary<uint32_t> size;
        if (kLookupCompound(stream->compound, path->data(), &*index, &*size)) object = load_object(kProgram, stream, owner);
        stream->seek(before);
    }
    if (!object && kAbsoluteFileName(folder, file, base_folder, path->data()) && stream->open(path->data(), 0, 0, 1, 1, 0)) object = load_object(kProgram, stream, owner);
    destroy_object(stream);
    return object;
}

bool read_object(const Library& library, XIIIStream* stream, port::Ptr<XIIIObject>* object) {
    Temporary<bool> present;
    if (!object || !stream->read_bool(&*present)) return false;
    if (!*present) return true;                   // the pointer keeps its value
    object->value = guest::to_guest(load_object(library, stream, nullptr));
    return bool(*object);
}
bool write_object(const Library& library, XIIIStream* stream, const port::Ptr<XIIIObject>* object) {
    return object && stream->write_byte(bool(*object)) && (!*object || save_object(library, object->get(), stream, 0));
}

// ---- properties ----------------------------------------------------------------------------------------
bool load_property(XIIIObject* object, XIIIStream* stream, const Property* property, void* value) {
    return stream->version < property->since || object->load_property(stream, property, value);
}
bool save_property(XIIIObject* object, XIIIStream* stream, const Property* property, const void* value) {
    return stream->version < property->since || object->save_property(stream, property, value);
}
namespace {
PropertyType stored_type(const Property* property) { return PropertyType(uint32_t(property->type) & 0xff); }
bool write_copy(XIIIStream* stream, const void* value, uint32_t size) {
    Temporary<std::array<uint32_t, 2>> room;
    std::memcpy(&*room, value, size);
    return stream->write(&*room, size);
}
template <class T> T value_at(const void* p) { T v; std::memcpy(&v, p, sizeof v); return v; }
} // namespace
bool XIIIObject::Own::do_load_property(const Library& library, XIIIObject*, XIIIStream* stream, const Property* property, void* value) {
    switch (stored_type(property)) {
    case PropertyType::Object: return read_object(library, stream, static_cast<port::Ptr<XIIIObject>*>(value));
    case PropertyType::Bool: return stream->read_bool(static_cast<bool*>(value));
    case PropertyType::Text: return stream->read_text(static_cast<port::Ptr<char>*>(value));
    case PropertyType::Mark: return stream->read_mark(static_cast<uint8_t*>(value));
    case PropertyType::Byte: return stream->read(value, 1);
    case PropertyType::Short: return stream->read_short(static_cast<uint16_t*>(value));
    case PropertyType::Integer: return stream->read_integer(value);
    case PropertyType::Integer64: return stream->read_integer64(static_cast<uint64_t*>(value));
    case PropertyType::Single: std::memset(value, 0, 4); return stream->read(value, 4);
    case PropertyType::Double: std::memset(value, 0, 8); return stream->read(value, 8);
    case PropertyType::UnsignedByte: return stream->read_unsigned_byte(static_cast<uint8_t*>(value));
    case PropertyType::UnsignedShort: return stream->read_unsigned_short(static_cast<uint16_t*>(value));
    case PropertyType::Set: return stream->read_unsigned(static_cast<uint32_t*>(value));
    case PropertyType::FourBytes: return stream->read(value, 4);
    // For these two the original passes a wrong address and would overwrite its stack. No class has such a property.
    case PropertyType::String: case PropertyType::Block: return false;
    case PropertyType::Pointer: break;
    }
    return false;
}
bool XIIIObject::Own::do_save_property(const Library& library, XIIIObject*, XIIIStream* stream, const Property* property, const void* value) {
    switch (stored_type(property)) {
    case PropertyType::Object: return write_object(library, stream, static_cast<const port::Ptr<XIIIObject>*>(value));
    case PropertyType::Text: return stream->write_text(value_at<port::Ptr<char>>(value).get());
    case PropertyType::Bool: case PropertyType::Mark: case PropertyType::Byte: case PropertyType::UnsignedByte: return stream->write_byte(value_at<uint8_t>(value));
    case PropertyType::Short: case PropertyType::UnsignedShort: return stream->write_short(value_at<uint16_t>(value));
    case PropertyType::Integer: case PropertyType::Set: return stream->write_integer(value_at<uint32_t>(value));
    case PropertyType::Integer64: return stream->write_integer64(value_at<uint64_t>(value));
    case PropertyType::Single: case PropertyType::FourBytes: return write_copy(stream, value, 4);
    case PropertyType::Double: return write_copy(stream, value, 8);
    case PropertyType::String: case PropertyType::Block: return false; // as above
    case PropertyType::Pointer: break;
    }
    return false;
}
} // namespace hgn::base
