#include "Encoder.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <algorithm>
#include <vector>
#include <cstring>

extern "C" {
#include <libavutil/channel_layout.h>
#include <libavutil/pixdesc.h>
#include <libavutil/samplefmt.h>
}

namespace zedit {

namespace {

QString avErr(int code)
{
    char buf[AV_ERROR_MAX_STRING_SIZE] = {0};
    av_strerror(code, buf, sizeof(buf));
    return QString::fromLatin1(buf);
}

struct FormatSpec {
    const char* muxer;
    const char* extension;
    AVCodecID videoCodec;
    const char* hwVideoCodec;
    const char* swVideoCodec;
    AVPixelFormat swPixelFormat;
    AVPixelFormat alphaPixelFormat;
    AVCodecID audioCodec;
};

FormatSpec specFor(OutputFormat f, bool alpha)
{
    switch (f) {
    case OutputFormat::Mp4H264:
        return {"mp4", "mp4", AV_CODEC_ID_H264, "h264_vaapi", "libx264",
            AV_PIX_FMT_YUV420P, AV_PIX_FMT_YUVA420P, AV_CODEC_ID_AAC};
    case OutputFormat::Mp4H265:
        return {"mp4", "mp4", AV_CODEC_ID_HEVC, "hevc_vaapi", "libx265",
            AV_PIX_FMT_YUV420P, AV_PIX_FMT_YUV420P, AV_CODEC_ID_AAC};
    case OutputFormat::WebmVp9:
        return {"webm", "webm", AV_CODEC_ID_VP9, "vp9_vaapi", "libvpx-vp9",
            AV_PIX_FMT_YUV420P, AV_PIX_FMT_YUVA420P, AV_CODEC_ID_OPUS};
    case OutputFormat::ProRes422:
        return {"mov", "mov", AV_CODEC_ID_PRORES, nullptr, "prores_ks",
            AV_PIX_FMT_YUV422P10, AV_PIX_FMT_YUV422P10, AV_CODEC_ID_PCM_S16LE};
    case OutputFormat::ProRes4444:
        return {"mov", "mov", AV_CODEC_ID_PRORES, nullptr, "prores_ks",
            AV_PIX_FMT_YUV444P10, AV_PIX_FMT_YUVA444P10, AV_CODEC_ID_PCM_S16LE};
    case OutputFormat::Gif:
        return {"gif", "gif", AV_CODEC_ID_GIF, nullptr, "gif",
            AV_PIX_FMT_RGB8, AV_PIX_FMT_RGB8, AV_CODEC_ID_NONE};
    case OutputFormat::PngSequence:
    case OutputFormat::StillPng:
        return {"image2", "png", AV_CODEC_ID_PNG, nullptr, "png",
            AV_PIX_FMT_RGBA, AV_PIX_FMT_RGBA, AV_CODEC_ID_NONE};
    case OutputFormat::JpgSequence:
    case OutputFormat::StillJpg:
        return {"image2", "jpg", AV_CODEC_ID_MJPEG, nullptr, "mjpeg",
            AV_PIX_FMT_YUVJ420P, AV_PIX_FMT_YUVJ420P, AV_CODEC_ID_NONE};
    case OutputFormat::Wav:
        return {"wav", "wav", AV_CODEC_ID_NONE, nullptr, nullptr,
            AV_PIX_FMT_NONE, AV_PIX_FMT_NONE, AV_CODEC_ID_PCM_S16LE};
    }
    return {"mp4", "mp4", AV_CODEC_ID_H264, nullptr, "libx264",
        AV_PIX_FMT_YUV420P, AV_PIX_FMT_YUVA420P, AV_CODEC_ID_AAC};
}

bool isImageSequence(OutputFormat f)
{
    return f == OutputFormat::PngSequence || f == OutputFormat::JpgSequence;
}

bool isStillImage(OutputFormat f)
{
    return f == OutputFormat::StillPng || f == OutputFormat::StillJpg;
}

} // namespace

Encoder::Encoder() = default;

Encoder::~Encoder()
{
    close();
}

QStringList Encoder::availableVideoEncoders(OutputFormat format)
{
    QStringList out;
    const FormatSpec spec = specFor(format, false);
    if (spec.swVideoCodec && avcodec_find_encoder_by_name(spec.swVideoCodec))
        out.append(QString::fromLatin1(spec.swVideoCodec));
    if (spec.hwVideoCodec && avcodec_find_encoder_by_name(spec.hwVideoCodec))
        out.append(QString::fromLatin1(spec.hwVideoCodec));
    if (out.isEmpty() && spec.videoCodec != AV_CODEC_ID_NONE) {
        const AVCodec* c = avcodec_find_encoder(spec.videoCodec);
        if (c) out.append(QString::fromLatin1(c->name));
    }
    return out;
}

bool Encoder::hardwareAvailable()
{
    return avcodec_find_encoder_by_name("h264_vaapi") || avcodec_find_encoder_by_name("h264_nvenc");
}

bool Encoder::open(const ExportSettings& settings, QString* error)
{
    close();
    m_settings = settings;
    const FormatSpec spec = specFor(settings.format, settings.alpha);

    int ret = 0;
    if (isStillImage(settings.format) || isImageSequence(settings.format)) {
        ret = avformat_alloc_output_context2(&m_fmt, nullptr, spec.muxer,
            QFile::encodeName(settings.outputPath).constData());
        if (ret < 0) {
            if (error) *error = avErr(ret);
            return false;
        }
        if (!openVideo(settings, error)) {
            close();
            return false;
        }
        if (!(m_fmt->oformat->flags & AVFMT_NOFILE)) {
            ret = avio_open(&m_fmt->pb, QFile::encodeName(settings.outputPath).constData(), AVIO_FLAG_WRITE);
            if (ret < 0) {
                if (error) *error = avErr(ret);
                close();
                return false;
            }
        }
        ret = avformat_write_header(m_fmt, nullptr);
        if (ret < 0) {
            if (error) *error = avErr(ret);
            close();
            return false;
        }
        return true;
    }
    ret = avformat_alloc_output_context2(&m_fmt, nullptr, spec.muxer,
        QFile::encodeName(settings.outputPath).constData());
    if (ret < 0) {
        if (error) *error = avErr(ret);
        return false;
    }
    if (spec.videoCodec != AV_CODEC_ID_NONE && !openVideo(settings, error)) {
        close();
        return false;
    }
    if ((settings.includeAudio || settings.format == OutputFormat::Wav)
        && spec.audioCodec != AV_CODEC_ID_NONE && !openAudio(settings, error)) {
        close();
        return false;
    }
    if (!(m_fmt->oformat->flags & AVFMT_NOFILE)) {
        ret = avio_open(&m_fmt->pb, QFile::encodeName(settings.outputPath).constData(), AVIO_FLAG_WRITE);
        if (ret < 0) {
            if (error) *error = avErr(ret);
            close();
            return false;
        }
    }
    ret = avformat_write_header(m_fmt, nullptr);
    if (ret < 0) {
        if (error) *error = avErr(ret);
        close();
        return false;
    }
    return true;
}

bool Encoder::openVideo(const ExportSettings& s, QString* error)
{
    const FormatSpec spec = specFor(s.format, s.alpha);
    const AVCodec* codec = nullptr;
    m_hw = false;
    if (s.hardware && spec.hwVideoCodec) {
        codec = avcodec_find_encoder_by_name(spec.hwVideoCodec);
        if (codec) m_hw = true;
    }
    if (!codec && spec.swVideoCodec)
        codec = avcodec_find_encoder_by_name(spec.swVideoCodec);
    if (!codec)
        codec = avcodec_find_encoder(spec.videoCodec);
    if (!codec) {
        if (error) *error = QStringLiteral("no encoder available for this format");
        return false;
    }

    m_vctx = avcodec_alloc_context3(codec);
    m_vctx->width = s.width;
    m_vctx->height = s.height;
    m_vctx->time_base = AVRational{1, int(std::max(1.0, s.fps))};
    m_vctx->framerate = AVRational{int(std::max(1.0, s.fps)), 1};
    m_vctx->bit_rate = s.videoBitrate;
    m_vctx->gop_size = int(std::max(1.0, s.fps)) * 2;
    m_vctx->max_b_frames = 2;
    m_vctx->pix_fmt = (s.alpha && spec.alphaPixelFormat != AV_PIX_FMT_NONE)
        ? spec.alphaPixelFormat
        : spec.swPixelFormat;

    if (s.format == OutputFormat::ProRes422)
        av_opt_set(m_vctx->priv_data, "profile", "3", 0);
    if (s.format == OutputFormat::ProRes4444)
        av_opt_set(m_vctx->priv_data, "profile", "4", 0);
    if (codec->id == AV_CODEC_ID_H264 && !m_hw && s.cbr) {
        m_vctx->rc_max_rate = s.videoBitrate;
        m_vctx->rc_buffer_size = s.videoBitrate;
        av_opt_set(m_vctx->priv_data, "x264-params", "nal-hrd=cbr:force-cfr=1", 0);
    }

    if (m_fmt) {
        m_vstream = avformat_new_stream(m_fmt, nullptr);
        if (!m_vstream) {
            if (error) *error = QStringLiteral("cannot create video stream");
            return false;
        }
    }

    int ret = avcodec_open2(m_vctx, codec, nullptr);
    if (ret < 0 && m_hw) {
        m_hw = false;
        codec = spec.swVideoCodec ? avcodec_find_encoder_by_name(spec.swVideoCodec) : nullptr;
        if (codec) {
            avcodec_free_context(&m_vctx);
            m_vctx = avcodec_alloc_context3(codec);
            m_vctx->width = s.width;
            m_vctx->height = s.height;
            m_vctx->time_base = AVRational{1, int(std::max(1.0, s.fps))};
            m_vctx->framerate = AVRational{int(std::max(1.0, s.fps)), 1};
            m_vctx->bit_rate = s.videoBitrate;
            m_vctx->pix_fmt = (s.alpha && spec.alphaPixelFormat != AV_PIX_FMT_NONE)
                ? spec.alphaPixelFormat
                : spec.swPixelFormat;
            if (s.format == OutputFormat::ProRes422)
                av_opt_set(m_vctx->priv_data, "profile", "3", 0);
            if (s.format == OutputFormat::ProRes4444)
                av_opt_set(m_vctx->priv_data, "profile", "4", 0);
            if (codec->id == AV_CODEC_ID_H264 && s.cbr) {
                m_vctx->rc_max_rate = s.videoBitrate;
                m_vctx->rc_buffer_size = s.videoBitrate;
                av_opt_set(m_vctx->priv_data, "x264-params", "nal-hrd=cbr:force-cfr=1", 0);
            }
            ret = avcodec_open2(m_vctx, codec, nullptr);
        }
    }
    if (ret < 0) {
        if (error) *error = avErr(ret);
        return false;
    }
    if (m_fmt && m_vstream) {
        avcodec_parameters_from_context(m_vstream->codecpar, m_vctx);
        m_vstream->time_base = m_vctx->time_base;
    }

    m_vframe = av_frame_alloc();
    m_vframe->format = m_vctx->pix_fmt;
    m_vframe->width = s.width;
    m_vframe->height = s.height;
    if (av_frame_get_buffer(m_vframe, 32) < 0) {
        if (error) *error = QStringLiteral("cannot allocate frame");
        return false;
    }
    m_packet = av_packet_alloc();
    return true;
}

bool Encoder::openAudio(const ExportSettings& s, QString* error)
{
    const FormatSpec spec = specFor(s.format, s.alpha);
    AVCodecID id = spec.audioCodec;
    if (s.format == OutputFormat::Wav) {
        id = s.audioCodec == QLatin1String("mp3") ? AV_CODEC_ID_MP3
            : (s.audioCodec == QLatin1String("opus") ? AV_CODEC_ID_OPUS : AV_CODEC_ID_PCM_S16LE);
    } else if (s.audioCodec == QLatin1String("opus")) {
        id = AV_CODEC_ID_OPUS;
    } else if (s.audioCodec == QLatin1String("mp3")) {
        id = AV_CODEC_ID_MP3;
    }
    const AVCodec* codec = avcodec_find_encoder(id);
    if (!codec) {
        if (error) *error = QStringLiteral("no audio encoder");
        return false;
    }
    m_actx = avcodec_alloc_context3(codec);
    m_actx->sample_rate = 48000;
    AVChannelLayout layout;
    av_channel_layout_default(&layout, 2);
    av_channel_layout_copy(&m_actx->ch_layout, &layout);
    m_actx->sample_fmt = codec->sample_fmts ? codec->sample_fmts[0] : AV_SAMPLE_FMT_FLTP;
    m_actx->bit_rate = s.audioBitrate;
    if (codec->capabilities & AV_CODEC_CAP_VARIABLE_FRAME_SIZE)
        m_actx->frame_size = 1024;
    if (m_fmt) {
        m_astream = avformat_new_stream(m_fmt, nullptr);
        if (!m_astream) {
            if (error) *error = QStringLiteral("cannot create audio stream");
            return false;
        }
    }
    int ret = avcodec_open2(m_actx, codec, nullptr);
    if (ret < 0) {
        if (error) *error = avErr(ret);
        return false;
    }
    if (m_fmt && m_astream) {
        avcodec_parameters_from_context(m_astream->codecpar, m_actx);
        m_astream->time_base = AVRational{1, 48000};
    }
    m_aframe = av_frame_alloc();
    m_aframe->format = m_actx->sample_fmt;
    m_aframe->sample_rate = 48000;
    av_channel_layout_copy(&m_aframe->ch_layout, &m_actx->ch_layout);
    m_aframe->nb_samples = m_actx->frame_size > 0 ? m_actx->frame_size : 1024;
    if (av_frame_get_buffer(m_aframe, 0) < 0) {
        if (error) *error = QStringLiteral("cannot allocate audio frame");
        return false;
    }
    if (!m_packet)
        m_packet = av_packet_alloc();
    return true;
}

void Encoder::close()
{
    if (m_sws) {
        sws_freeContext(m_sws);
        m_sws = nullptr;
    }
    if (m_swr) {
        swr_free(&m_swr);
        m_swr = nullptr;
    }
    if (m_vframe) av_frame_free(&m_vframe);
    if (m_aframe) av_frame_free(&m_aframe);
    if (m_packet) av_packet_free(&m_packet);
    if (m_vctx) avcodec_free_context(&m_vctx);
    if (m_actx) avcodec_free_context(&m_actx);
    if (m_fmt) {
        if (!(m_fmt->oformat->flags & AVFMT_NOFILE) && m_fmt->pb)
            avio_closep(&m_fmt->pb);
        avformat_free_context(m_fmt);
        m_fmt = nullptr;
    }
    m_vstream = nullptr;
    m_astream = nullptr;
    m_framesWritten = 0;
    m_audioPts = 0;
    m_pendingAudio.clear();
}

bool Encoder::writeFrame(AVFrame* frame, AVCodecContext* ctx, AVStream* stream, QString* error)
{
    int ret = avcodec_send_frame(ctx, frame);
    if (ret < 0) {
        if (error) *error = avErr(ret);
        return false;
    }
    while (true) {
        ret = avcodec_receive_packet(ctx, m_packet);
        if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF)
            return true;
        if (ret < 0) {
            if (error) *error = avErr(ret);
            return false;
        }
        if (stream)
            av_packet_rescale_ts(m_packet, ctx->time_base, stream->time_base);
        m_packet->stream_index = stream ? stream->index : 0;
        if (m_fmt) {
            ret = av_interleaved_write_frame(m_fmt, m_packet);
            if (ret < 0) {
                if (error) *error = avErr(ret);
                av_packet_unref(m_packet);
                return false;
            }
        }
        av_packet_unref(m_packet);
    }
}

bool Encoder::writeVideoFrame(const QImage& source, double seconds)
{
    Q_UNUSED(seconds);
    if (!m_vctx)
        return false;

    if (isStillImage(m_settings.format) || isImageSequence(m_settings.format)) {
        QString path = m_settings.outputPath;
        if (isImageSequence(m_settings.format)) {
            const QFileInfo info(path);
            path = info.dir().filePath(
                info.completeBaseName() + QStringLiteral("%1.%2")
                    .arg(m_framesWritten, 6, 10, QLatin1Char('0'))
                    .arg(specFor(m_settings.format, false).extension));
        }
        QImage out = (m_settings.format == OutputFormat::StillJpg || m_settings.format == OutputFormat::JpgSequence)
            ? source.convertToFormat(QImage::Format_RGB888)
            : source.convertToFormat(QImage::Format_RGBA8888);
        if (!out.save(path))
            return false;
        ++m_framesWritten;
        return true;
    }

    QImage img = source.convertToFormat(QImage::Format_RGBA8888_Premultiplied)
                     .scaled(m_settings.width, m_settings.height, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);

    if (av_frame_make_writable(m_vframe) < 0)
        return false;

    if (!m_sws) {
        m_sws = sws_getContext(img.width(), img.height(), AV_PIX_FMT_RGBA,
            m_settings.width, m_settings.height, m_vctx->pix_fmt,
            SWS_LANCZOS, nullptr, nullptr, nullptr);
        if (!m_sws)
            return false;
    }
    const uint8_t* srcData[4] = {img.constBits(), nullptr, nullptr, nullptr};
    const int srcStride[4] = {img.bytesPerLine(), 0, 0, 0};
    sws_scale(m_sws, srcData, srcStride, 0, img.height(), m_vframe->data, m_vframe->linesize);
    m_vframe->pts = m_framesWritten;
    ++m_framesWritten;
    return writeFrame(m_vframe, m_vctx, m_vstream, nullptr);
}

bool Encoder::writeAudioFrame(const float* interleaved, int frames, int channels, int sampleRate, double seconds)
{
    Q_UNUSED(seconds);
    if (!m_actx || frames <= 0)
        return true;
    if (!m_swr) {
        AVChannelLayout inLayout;
        av_channel_layout_default(&inLayout, channels);
        AVChannelLayout outLayout;
        av_channel_layout_copy(&outLayout, &m_actx->ch_layout);
        swr_alloc_set_opts2(&m_swr,
            &outLayout, m_actx->sample_fmt, m_actx->sample_rate,
            &inLayout, AV_SAMPLE_FMT_FLT, sampleRate,
            0, nullptr);
        if (swr_init(m_swr) < 0)
            return false;
    }
    const int outChannels = m_actx->ch_layout.nb_channels;
    const int sampleBytes = av_get_bytes_per_sample(m_actx->sample_fmt);
    const bool planar = av_sample_fmt_is_planar(m_actx->sample_fmt);
    const int outFrames = swr_get_out_samples(m_swr, frames);
    if (outFrames <= 0)
        return true;

    const size_t planeBytes = size_t(outFrames) * sampleBytes;
    std::vector<uint8_t> converted(planar ? planeBytes * outChannels : planeBytes * outChannels);
    uint8_t* outPtr[AV_NUM_DATA_POINTERS] = {};
    if (planar) {
        for (int ch = 0; ch < outChannels; ++ch)
            outPtr[ch] = converted.data() + size_t(ch) * planeBytes;
    } else {
        outPtr[0] = converted.data();
    }
    const int got = swr_convert(m_swr, outPtr, outFrames,
        reinterpret_cast<const uint8_t**>(&interleaved), frames);
    if (got <= 0)
        return true;

    QByteArray packed(size_t(got) * outChannels * sampleBytes, Qt::Uninitialized);
    if (planar) {
        for (int ch = 0; ch < outChannels; ++ch) {
            const uint8_t* src = converted.data() + size_t(ch) * planeBytes;
            for (int i = 0; i < got; ++i)
                std::memcpy(packed.data() + (size_t(i) * outChannels + ch) * sampleBytes,
                    src + size_t(i) * sampleBytes, sampleBytes);
        }
    } else {
        std::memcpy(packed.data(), converted.data(), packed.size());
    }
    m_pendingAudio.append(packed);

    const int frameSize = m_actx->frame_size > 0 ? m_actx->frame_size : 1024;
    const size_t frameBytes = size_t(frameSize) * outChannels * sampleBytes;
    while (size_t(m_pendingAudio.size()) >= frameBytes) {
        if (av_frame_make_writable(m_aframe) < 0)
            return false;
        if (planar) {
            for (int ch = 0; ch < outChannels; ++ch) {
                uint8_t* dst = m_aframe->data[ch];
                for (int i = 0; i < frameSize; ++i)
                    std::memcpy(dst + size_t(i) * sampleBytes,
                        m_pendingAudio.constData() + (size_t(i) * outChannels + ch) * sampleBytes,
                        sampleBytes);
            }
        } else {
            std::memcpy(m_aframe->data[0], m_pendingAudio.constData(), frameBytes);
        }
        m_aframe->nb_samples = frameSize;
        m_aframe->pts = m_audioPts;
        m_audioPts += frameSize;
        m_pendingAudio.remove(0, qsizetype(frameBytes));
        if (!writeFrame(m_aframe, m_actx, m_astream, nullptr))
            return false;
    }
    return true;
}

bool Encoder::drainEncoder(QString* error)
{
    if (m_vctx && !writeFrame(nullptr, m_vctx, m_vstream, error))
        return false;
    if (m_actx && !writeFrame(nullptr, m_actx, m_astream, error))
        return false;
    return true;
}

bool Encoder::finish(QString* error)
{
    if (m_actx && m_aframe && !m_pendingAudio.isEmpty()) {
        const int outChannels = m_actx->ch_layout.nb_channels;
        const int sampleBytes = av_get_bytes_per_sample(m_actx->sample_fmt);
        const bool planar = av_sample_fmt_is_planar(m_actx->sample_fmt);
        const int remaining = int(size_t(m_pendingAudio.size())
            / (size_t(outChannels) * sampleBytes));
        if (remaining > 0) {
            if (av_frame_make_writable(m_aframe) < 0)
                return false;
            if (planar) {
                for (int ch = 0; ch < outChannels; ++ch) {
                    uint8_t* dst = m_aframe->data[ch];
                    for (int i = 0; i < remaining; ++i)
                        std::memcpy(dst + size_t(i) * sampleBytes,
                            m_pendingAudio.constData() + (size_t(i) * outChannels + ch) * sampleBytes,
                            sampleBytes);
                }
            } else {
                std::memcpy(m_aframe->data[0], m_pendingAudio.constData(),
                    size_t(remaining) * outChannels * sampleBytes);
            }
            m_aframe->nb_samples = remaining;
            m_aframe->pts = m_audioPts;
            m_audioPts += remaining;
        }
        m_pendingAudio.clear();
        if (!writeFrame(m_aframe, m_actx, m_astream, error))
            return false;
    }
    if (!drainEncoder(error))
        return false;
    if (m_fmt && av_write_trailer(m_fmt) < 0) {
        if (error) *error = QStringLiteral("write trailer failed");
        return false;
    }
    return true;
}

} // namespace zedit
