#pragma once

#include <QImage>
#include <QString>
#include <QVector>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/opt.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
}

namespace zedit {

enum class OutputFormat {
    Mp4H264,
    Mp4H265,
    WebmVp9,
    ProRes422,
    ProRes4444,
    Gif,
    PngSequence,
    JpgSequence,
    StillPng,
    StillJpg,
    Wav,
};

struct ExportSettings {
    OutputFormat format = OutputFormat::Mp4H264;
    int width = 1920;
    int height = 1080;
    double fps = 30.0;
    int videoBitrate = 12000000;
    bool cbr = true;
    bool alpha = false;
    bool hardware = true;
    QString audioCodec = QStringLiteral("aac");
    int audioBitrate = 192000;
    bool includeAudio = false;
    QString outputPath;
};

class Encoder {
public:
    Encoder();
    ~Encoder();

    bool open(const ExportSettings& settings, QString* error = nullptr);
    void close();
    bool isOpen() const { return m_fmt != nullptr; }

    bool writeVideoFrame(const QImage& frame, double seconds);
    bool writeAudioFrame(const float* interleaved, int frames, int channels, int sampleRate, double seconds);
    bool finish(QString* error = nullptr);
    int64_t framesWritten() const { return m_framesWritten; }

    static QStringList availableVideoEncoders(OutputFormat format);
    static bool hardwareAvailable();

private:
    bool openVideo(const ExportSettings& s, QString* error);
    bool openAudio(const ExportSettings& s, QString* error);
    bool writeFrame(AVFrame* frame, AVCodecContext* ctx, AVStream* stream, QString* error);
    bool drainEncoder(QString* error);

    ExportSettings m_settings;
    AVFormatContext* m_fmt = nullptr;
    AVCodecContext* m_vctx = nullptr;
    AVCodecContext* m_actx = nullptr;
    AVStream* m_vstream = nullptr;
    AVStream* m_astream = nullptr;
    AVFrame* m_vframe = nullptr;
    AVFrame* m_aframe = nullptr;
    AVPacket* m_packet = nullptr;
    SwsContext* m_sws = nullptr;
    SwrContext* m_swr = nullptr;
    int64_t m_framesWritten = 0;
    int64_t m_audioPts = 0;
    bool m_hw = false;
    QVector<float> m_pendingAudio;
};

} // namespace zedit
