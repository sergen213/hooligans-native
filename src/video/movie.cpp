#include "video/movie.h"
#include "core/log.h"
#include <algorithm>
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/imgutils.h>
#include <libavutil/pixdesc.h>
}

namespace hgn::video {
namespace {
std::string av_error(int code) { char text[AV_ERROR_MAX_STRING_SIZE]{}; av_strerror(code, text, sizeof text); return text; }
struct FreePacket { void operator()(AVPacket* p) const { av_packet_free(&p); } };
using PacketPtr = std::unique_ptr<AVPacket, FreePacket>;

// Studio-range BT.601, which Indeo 5 uses. Chroma may be subsampled by any power of two (Indeo: 4 by 4).
void to_rgb(const AVFrame& f, int shift_x, int shift_y, std::vector<uint32_t>& out) {
    out.resize(size_t(f.width) * size_t(f.height));
    for (int y = 0; y < f.height; ++y) {
        const uint8_t* luma = f.data[0] + ptrdiff_t(y) * f.linesize[0];
        const uint8_t* u = f.data[1] + ptrdiff_t(y >> shift_y) * f.linesize[1];
        const uint8_t* v = f.data[2] + ptrdiff_t(y >> shift_y) * f.linesize[2];
        uint32_t* to = out.data() + size_t(y) * size_t(f.width);
        for (int x = 0; x < f.width; ++x) {
            const int c = 298 * (luma[x] - 16) + 128, d = u[x >> shift_x] - 128, e = v[x >> shift_x] - 128;
            const int r = std::clamp((c + 409 * e) >> 8, 0, 255), g = std::clamp((c - 100 * d - 208 * e) >> 8, 0, 255), b = std::clamp((c + 516 * d) >> 8, 0, 255);
            to[x] = uint32_t(r << 16 | g << 8 | b);
        }
    }
}
} // namespace

struct Movie::Codec {
    AVCodecContext* context = nullptr;
    AVFrame* frame = nullptr;
    AVFrame* last = nullptr;              // newest decoded picture; a packet without a new one repeats it
    std::vector<PacketPtr> packets;       // the whole video stream; the largest film has 45 MB
    int next = 0;                         // packet to decode next
    int shift_x = 0, shift_y = 0;
    ~Codec() { avcodec_free_context(&context); av_frame_free(&frame); av_frame_free(&last); }
};
Movie::Movie() : codec_(std::make_unique<Codec>()) {}
Movie::~Movie() = default;
int Movie::frames() const { return int(codec_->packets.size()); }

std::unique_ptr<Movie> Movie::open(const std::filesystem::path& path, std::string& error) {
    av_log_set_level(AV_LOG_FATAL);
    AVFormatContext* raw = nullptr;
    if (const int r = avformat_open_input(&raw, path.c_str(), nullptr, nullptr); r < 0) { error = av_error(r); return nullptr; }
    const std::unique_ptr<AVFormatContext, void (*)(AVFormatContext*)> input(raw, [](AVFormatContext* c) { avformat_close_input(&c); });
    if (const int r = avformat_find_stream_info(raw, nullptr); r < 0) { error = av_error(r); return nullptr; }
    int picture = -1, sound = -1;
    for (unsigned i = 0; i < raw->nb_streams; ++i) {
        const auto type = raw->streams[i]->codecpar->codec_type;
        if (type == AVMEDIA_TYPE_VIDEO && picture < 0) picture = int(i);
        if (type == AVMEDIA_TYPE_AUDIO && sound < 0) sound = int(i);
    }
    if (picture < 0) { error = "no video stream"; return nullptr; }
    std::unique_ptr<Movie> m(new Movie);
    Codec& c = *m->codec_;
    const AVStream& s = *raw->streams[picture];
    const AVCodec* decoder = avcodec_find_decoder(s.codecpar->codec_id);
    if (!decoder) { error = std::string("no decoder for ") + avcodec_get_name(s.codecpar->codec_id); return nullptr; }
    c.context = avcodec_alloc_context3(decoder);
    avcodec_parameters_to_context(c.context, s.codecpar);
    c.context->thread_count = 1;          // no frame delay: a packet gives its picture at once
    if (const int r = avcodec_open2(c.context, decoder, nullptr); r < 0) { error = av_error(r); return nullptr; }
    c.frame = av_frame_alloc();
    c.last = av_frame_alloc();
    m->width_ = s.codecpar->width; m->height_ = s.codecpar->height;
    const AVRational rate = s.r_frame_rate.num ? s.r_frame_rate : s.avg_frame_rate;
    if (rate.num && rate.den) m->fps_ = av_q2d(rate);
    if (m->width_ <= 0 || m->height_ <= 0 || m->width_ > 4096 || m->height_ > 4096 || !(m->fps_ > 0.1 && m->fps_ < 240)) { error = "implausible video format"; return nullptr; }
    if (sound >= 0) {
        const AVCodecParameters& a = *raw->streams[sound]->codecpar;
        if (a.codec_id == AV_CODEC_ID_PCM_S16LE && (a.ch_layout.nb_channels == 1 || a.ch_layout.nb_channels == 2)) { m->audio_.rate = a.sample_rate; m->audio_.channels = a.ch_layout.nb_channels; }
        else { log::warn(log::Cat::Video, "{}: unsupported sound {}", path.string(), avcodec_get_name(a.codec_id)); sound = -1; }
    }
    for (;;) {
        PacketPtr p(av_packet_alloc());
        const int r = av_read_frame(raw, p.get());
        if (r < 0) { if (r != AVERROR_EOF) log::warn(log::Cat::Video, "{}: {}", path.string(), av_error(r)); break; }
        if (p->stream_index == sound) { const auto* d = reinterpret_cast<const int16_t*>(p->data); m->audio_.pcm.insert(m->audio_.pcm.end(), d, d + p->size / 2); }
        else if (p->stream_index == picture && av_packet_make_refcounted(p.get()) == 0) c.packets.push_back(std::move(p));
    }
    if (c.packets.empty()) { error = "no pictures"; return nullptr; }
    return m;
}

const Picture* Movie::frame(int index) {
    Codec& c = *codec_;
    index = std::clamp(index, 0, frames() - 1);
    if (index == picture_.index) return &picture_;
    bool have = false;
    const auto decode = [&] {
        for (; c.next <= index; ++c.next) {
            if (avcodec_send_packet(c.context, c.packets[size_t(c.next)].get()) < 0) continue; // a damaged picture: keep the previous one
            while (avcodec_receive_frame(c.context, c.frame) == 0) {
                have = true;
                av_frame_unref(c.last);
                av_frame_move_ref(c.last, c.frame);
            }
        }
    };
    if (index >= c.next - 1 && c.next > 0) decode();
    else for (int key = index; !have && key >= 0; --key) { // the key frame itself may be damaged: then try the one before
        while (key > 0 && !(c.packets[size_t(key)]->flags & AV_PKT_FLAG_KEY)) --key;
        avcodec_flush_buffers(c.context);
        c.next = key;
        decode();
    }
    if (have) {
        const AVPixFmtDescriptor* d = av_pix_fmt_desc_get(AVPixelFormat(c.last->format));
        if (!d || d->nb_components < 3 || d->flags & AV_PIX_FMT_FLAG_RGB || d->comp[0].depth != 8) return nullptr;
        if (c.last->width == width_ && c.last->height == height_) to_rgb(*c.last, d->log2_chroma_w, d->log2_chroma_h, picture_.rgb);
    }
    if (!picture_.rgb.empty()) picture_.index = index;
    return picture_.rgb.empty() ? nullptr : &picture_;
}
} // namespace hgn::video
