#include "Decoder.h"

#include <QFile>

#include <algorithm>
#include <cstring>

extern "C" {
#include <libavutil/opt.h>
#include <libavutil/pixdesc.h>
}

namespace zedit {

namespace {

QString avErr(int code)
{
    char buf[AV_ERROR_MAX_STRING_SIZE] = {0};
    av_strerror(code, buf, sizeof(buf));
    return QString::fromLatin1(buf);
}

} // namespace

ProbeResult probeMedia(const QString& path)
{
    ProbeResult r;
    AVFormatContext* fmt = nullptr;
    int ret = avformat_open_input(&fmt, QFile::encodeName(path).constData(), nullptr, nullptr);
    if (ret < 0) {
        r.error = avErr(ret);
        return r;
    }
    if (avformat_find_stream_info(fmt, nullptr) < 0) {
        r.error = QStringLiteral("no stream info");
        avformat_close_input(&fmt);
        return r;
    }
    r.duration = fmt->duration == AV_NOPTS_VALUE ? 0.0 : fmt->duration / double(AV_TIME_BASE);
    for (unsigned i = 0; i < fmt->nb_streams; ++i) {
        const AVStream* s = fmt->streams[i];
        if (s->codecpar->codec_type == AVMEDIA_TYPE_VIDEO && !r.hasVideo) {
            r.hasVideo = true;
            r.width = s->codecpar->width;
            r.height = s->codecpar->height;
            AVRational fr = s->avg_frame_rate;
            if (fr.num <= 0 || fr.den <= 0)
                fr = s->r_frame_rate;
            r.fps = (fr.num > 0 && fr.den > 0) ? double(fr.num) / double(fr.den) : 0.0;
            r.codecName = QString::fromLatin1(avcodec_get_name(s->codecpar->codec_id));
            if (s->duration != AV_NOPTS_VALUE)
                r.duration = std::max(r.duration, s->duration * av_q2d(s->time_base));
        } else if (s->codecpar->codec_type == AVMEDIA_TYPE_AUDIO && !r.hasAudio) {
            r.hasAudio = true;
            r.audioSampleRate = s->codecpar->sample_rate;
            r.audioChannels = s->codecpar->ch_layout.nb_channels;
            if (s->duration != AV_NOPTS_VALUE)
                r.duration = std::max(r.duration, s->duration * av_q2d(s->time_base));
        }
    }
    avformat_close_input(&fmt);
    return r;
}

Decoder::Decoder() = default;

Decoder::~Decoder()
{
    close();
}

void Decoder::close()
{
    if (m_sws) {
        sws_freeContext(m_sws);
        m_sws = nullptr;
    }
    if (m_swr) {
        swr_free(&m_swr);
        m_swr = nullptr;
    }
    if (m_vctx) {
        avcodec_free_context(&m_vctx);
        m_vctx = nullptr;
    }
    if (m_actx) {
        avcodec_free_context(&m_actx);
        m_actx = nullptr;
    }
    if (m_packet) {
        av_packet_free(&m_packet);
        m_packet = nullptr;
    }
    if (m_frame) {
        av_frame_free(&m_frame);
        m_frame = nullptr;
    }
    if (m_fmt) {
        avformat_close_input(&m_fmt);
        m_fmt = nullptr;
    }
    m_vstream = m_astream = -1;
    m_videoEof = m_audioEof = false;
}

bool Decoder::open(const QString& path, QString* error)
{
    close();
    m_path = path;
    int ret = avformat_open_input(&m_fmt, QFile::encodeName(path).constData(), nullptr, nullptr);
    if (ret < 0) {
        if (error) *error = avErr(ret);
        return false;
    }
    if (avformat_find_stream_info(m_fmt, nullptr) < 0) {
        if (error) *error = QStringLiteral("no stream info");
        close();
        return false;
    }
    m_info.duration = m_fmt->duration == AV_NOPTS_VALUE ? 0.0 : m_fmt->duration / double(AV_TIME_BASE);
    for (unsigned i = 0; i < m_fmt->nb_streams; ++i) {
        const AVStream* s = m_fmt->streams[i];
        if (s->codecpar->codec_type == AVMEDIA_TYPE_VIDEO && m_vstream < 0) {
            m_vstream = int(i);
            m_info.hasVideo = true;
            m_info.width = s->codecpar->width;
            m_info.height = s->codecpar->height;
            AVRational fr = s->avg_frame_rate;
            if (fr.num <= 0 || fr.den <= 0)
                fr = s->r_frame_rate;
            m_info.fps = (fr.num > 0 && fr.den > 0) ? double(fr.num) / double(fr.den) : 30.0;
            m_info.codecName = QString::fromLatin1(avcodec_get_name(s->codecpar->codec_id));
            if (s->duration != AV_NOPTS_VALUE)
                m_info.duration = std::max(m_info.duration, s->duration * av_q2d(s->time_base));
        } else if (s->codecpar->codec_type == AVMEDIA_TYPE_AUDIO && m_astream < 0) {
            m_astream = int(i);
            m_info.hasAudio = true;
            m_info.audioSampleRate = s->codecpar->sample_rate;
            m_info.audioChannels = s->codecpar->ch_layout.nb_channels;
            if (s->duration != AV_NOPTS_VALUE)
                m_info.duration = std::max(m_info.duration, s->duration * av_q2d(s->time_base));
        }
    }

    m_packet = av_packet_alloc();
    m_frame = av_frame_alloc();

    if (m_vstream >= 0) {
        const AVStream* s = m_fmt->streams[m_vstream];
        const AVCodec* codec = avcodec_find_decoder(s->codecpar->codec_id);
        if (!codec) {
            if (error) *error = QStringLiteral("no decoder for video");
            close();
            return false;
        }
        m_vctx = avcodec_alloc_context3(codec);
        avcodec_parameters_to_context(m_vctx, s->codecpar);
        m_vctx->thread_count = 0;
        m_vctx->thread_type = FF_THREAD_FRAME | FF_THREAD_SLICE;
        if (avcodec_open2(m_vctx, codec, nullptr) < 0) {
            if (error) *error = QStringLiteral("cannot open video decoder");
            close();
            return false;
        }
    }
    if (m_astream >= 0) {
        const AVStream* s = m_fmt->streams[m_astream];
        const AVCodec* codec = avcodec_find_decoder(s->codecpar->codec_id);
        if (!codec) {
            if (error) *error = QStringLiteral("no decoder for audio");
            close();
            return false;
        }
        m_actx = avcodec_alloc_context3(codec);
        avcodec_parameters_to_context(m_actx, s->codecpar);
        if (avcodec_open2(m_actx, codec, nullptr) < 0) {
            if (error) *error = QStringLiteral("cannot open audio decoder");
            close();
            return false;
        }
        AVChannelLayout outLayout;
        av_channel_layout_default(&outLayout, 2);
        swr_alloc_set_opts2(&m_swr,
            &outLayout, AV_SAMPLE_FMT_FLT, 48000,
            &m_actx->ch_layout, m_actx->sample_fmt, m_actx->sample_rate,
            0, nullptr);
        if (swr_init(m_swr) < 0) {
            if (error) *error = QStringLiteral("cannot init resampler");
            close();
            return false;
        }
    }
    return m_vstream >= 0 || m_astream >= 0;
}

bool Decoder::seek(double seconds)
{
    if (!m_fmt)
        return false;
    m_videoEof = m_audioEof = false;
    const int64_t ts = int64_t(seconds * AV_TIME_BASE);
    if (avformat_seek_file(m_fmt, -1, INT64_MIN, ts, ts, 0) < 0)
        return false;
    if (m_vctx)
        avcodec_flush_buffers(m_vctx);
    if (m_actx)
        avcodec_flush_buffers(m_actx);
    return true;
}

DecodedVideoFrame Decoder::nextVideoFrame()
{
    DecodedVideoFrame out;
    if (!m_vctx || m_videoEof)
        return out;
    while (true) {
        int ret = avcodec_receive_frame(m_vctx, m_frame);
        if (ret == 0) {
            if (!m_sws) {
                m_sws = sws_getContext(m_vctx->width, m_vctx->height, m_vctx->pix_fmt,
                    m_vctx->width, m_vctx->height, AV_PIX_FMT_RGBA,
                    SWS_BILINEAR, nullptr, nullptr, nullptr);
                if (!m_sws)
                    return out;
            }
            QImage img(m_vctx->width, m_vctx->height, QImage::Format_RGBA8888_Premultiplied);
            uint8_t* dst[4] = {img.bits(), nullptr, nullptr, nullptr};
            int dstStride[4] = {int(img.bytesPerLine()), 0, 0, 0};
            sws_scale(m_sws, m_frame->data, m_frame->linesize, 0, m_vctx->height, dst, dstStride);
            const AVRational tb = m_fmt->streams[m_vstream]->time_base;
            out.pts = m_frame->pts == AV_NOPTS_VALUE ? 0.0 : m_frame->pts * av_q2d(tb);
            out.image = img;
            if (m_info.fps > 0)
                out.frameIndex = int(std::round(out.pts * m_info.fps));
            av_frame_unref(m_frame);
            return out;
        }
        if (ret == AVERROR_EOF) {
            m_videoEof = true;
            return out;
        }
        if (ret != AVERROR(EAGAIN))
            return out;
        while (true) {
            if (av_read_frame(m_fmt, m_packet) < 0) {
                avcodec_send_packet(m_vctx, nullptr);
                break;
            }
            if (m_packet->stream_index == m_vstream) {
                const int send = avcodec_send_packet(m_vctx, m_packet);
                av_packet_unref(m_packet);
                if (send < 0 && send != AVERROR(EAGAIN))
                    return out;
                break;
            }
            if (m_astream >= 0 && m_packet->stream_index == m_astream)
                avcodec_send_packet(m_actx, m_packet);
            av_packet_unref(m_packet);
        }
    }
}

AudioFrame Decoder::nextAudioChunk(int maxSamples)
{
    AudioFrame out;
    if (!m_actx || m_audioEof)
        return out;
    const int channels = 2;
    out.channels = channels;
    out.sampleRate = 48000;

    while (true) {
        const int buffered = swr_get_out_samples(m_swr, 0);
        if (buffered > 0) {
            const int target = std::min(maxSamples, buffered);
            QVector<float> buf(size_t(target) * channels);
            uint8_t* outPtr[1] = {reinterpret_cast<uint8_t*>(buf.data())};
            const int got = swr_convert(m_swr, outPtr, target, nullptr, 0);
            if (got > 0) {
                buf.resize(size_t(got) * channels);
                out.samples = buf;
                return out;
            }
        }
        int ret = avcodec_receive_frame(m_actx, m_frame);
        if (ret == AVERROR_EOF) {
            m_audioEof = true;
            return out;
        }
        if (ret == AVERROR(EAGAIN)) {
            while (true) {
                if (av_read_frame(m_fmt, m_packet) < 0) {
                    avcodec_send_packet(m_actx, nullptr);
                    break;
                }
                if (m_packet->stream_index == m_astream) {
                    const int send = avcodec_send_packet(m_actx, m_packet);
                    av_packet_unref(m_packet);
                    if (send < 0 && send != AVERROR(EAGAIN)) {
                        m_audioEof = true;
                        return out;
                    }
                    break;
                }
                if (m_vstream >= 0 && m_packet->stream_index == m_vstream)
                    avcodec_send_packet(m_vctx, m_packet);
                av_packet_unref(m_packet);
            }
            continue;
        }
        if (ret < 0) {
            m_audioEof = true;
            return out;
        }
        const AVRational tb = m_fmt->streams[m_astream]->time_base;
        if (m_frame->pts != AV_NOPTS_VALUE && out.pts == 0.0)
            out.pts = m_frame->pts * av_q2d(tb);
        const int dstCap = swr_get_out_samples(m_swr, m_frame->nb_samples);
        QVector<float> buf(size_t(std::max(dstCap, 1)) * channels);
        uint8_t* outPtr[1] = {reinterpret_cast<uint8_t*>(buf.data())};
        const int got = swr_convert(m_swr, outPtr, dstCap,
            const_cast<const uint8_t**>(m_frame->data), m_frame->nb_samples);
        av_frame_unref(m_frame);
        if (got > 0) {
            buf.resize(size_t(got) * channels);
            out.samples = buf;
            return out;
        }
    }
}

} // namespace zedit
