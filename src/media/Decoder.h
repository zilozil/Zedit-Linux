#pragma once

#include <QImage>
#include <QString>
#include <QVector>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
}

namespace zedit {

struct ProbeResult {
    double duration = 0.0;
    double fps = 0.0;
    int width = 0;
    int height = 0;
    bool hasVideo = false;
    bool hasAudio = false;
    int audioSampleRate = 0;
    int audioChannels = 0;
    QString codecName;
    QString error;
};

ProbeResult probeMedia(const QString& path);

struct AudioFrame {
    QVector<float> samples;
    int channels = 2;
    int sampleRate = 48000;
    double pts = 0.0;
};

struct DecodedVideoFrame {
    QImage image;
    double pts = 0.0;
    int frameIndex = 0;
};

class Decoder {
public:
    Decoder();
    ~Decoder();

    bool open(const QString& path, QString* error = nullptr);
    void close();
    bool isOpen() const { return m_fmt != nullptr; }
    const ProbeResult& info() const { return m_info; }
    QString path() const { return m_path; }

    bool seek(double seconds);
    DecodedVideoFrame nextVideoFrame();
    AudioFrame nextAudioChunk(int maxSamples = 48000);
    bool atVideoEnd() const { return m_videoEof; }
    bool atAudioEnd() const { return m_audioEof; }

private:
    void drainPackets();
    QString m_path;
    AVFormatContext* m_fmt = nullptr;
    AVCodecContext* m_vctx = nullptr;
    AVCodecContext* m_actx = nullptr;
    SwsContext* m_sws = nullptr;
    SwrContext* m_swr = nullptr;
    AVPacket* m_packet = nullptr;
    AVFrame* m_frame = nullptr;
    int m_vstream = -1;
    int m_astream = -1;
    bool m_videoEof = false;
    bool m_audioEof = false;
    ProbeResult m_info;
};

} // namespace zedit
