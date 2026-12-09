#pragma once

#include <QString>
#include <QVector>

namespace zedit {

struct Biquad {
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
    double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;

    void designPeaking(double freq, double q, double gainDb, int sampleRate);
    void designLowShelf(double freq, double q, double gainDb, int sampleRate);
    void designHighShelf(double freq, double q, double gainDb, int sampleRate);
    float process(float in);
};

struct AudioDsp {
    bool eqEnabled = false;
    double eqLowGainDb = 0.0;
    double eqMidGainDb = 0.0;
    double eqHighGainDb = 0.0;
    bool reverbEnabled = false;
    double reverbMix = 0.25;
    double reverbDecay = 0.6;
    bool compressorEnabled = false;
    double compressorThreshold = 0.5;
    double compressorRatio = 4.0;
    double compressorMakeup = 1.0;

    Biquad eqLow, eqMid, eqHigh;
    QVector<float> reverbBuffer;
    int reverbPos = 0;
    double compressorEnvelope = 0.0;

    void prepare(int sampleRate);
    void process(float* interleaved, int frames, int channels, int sampleRate);
};

struct AudioClipInput {
    QString path;
    double timelineStart = 0.0;
    double duration = 0.0;
    double inPoint = 0.0;
    double speed = 1.0;
    double gain = 1.0;
    double pan = 0.0;
    double fadeIn = 0.0;
    double fadeOut = 0.0;
    bool mute = false;
};

class AudioMixer {
public:
    AudioMixer();

    void setSampleRate(int rate) { m_sampleRate = rate; }
    int sampleRate() const { return m_sampleRate; }
    int channels() const { return 2; }

    void prepare(const QVector<AudioClipInput>& clips, double masterGain = 1.0,
        const AudioDsp& masterDsp = {});
    QVector<float> renderRange(double startTime, double duration) const;

    static QVector<float> decodeClipAudio(const QString& path, int sampleRate, int channels,
        double* outDuration = nullptr, QString* error = nullptr);

private:
    struct MixedClip {
        QVector<float> samples;
        double startSample = 0.0;
        double endSample = 0.0;
        double gain = 1.0;
        double pan = 0.0;
        double fadeInSamples = 0.0;
        double fadeOutSamples = 0.0;
        bool mute = false;
    };

    int m_sampleRate = 48000;
    QVector<MixedClip> m_clips;
    double m_masterGain = 1.0;
    AudioDsp m_masterDsp;
    mutable AudioDsp m_runtimeDsp;
};

} // namespace zedit
