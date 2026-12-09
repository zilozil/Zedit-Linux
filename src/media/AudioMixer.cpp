#include "AudioMixer.h"

#include "Decoder.h"

#include <algorithm>
#include <cmath>

namespace zedit {

namespace {

double shelfCoeffs(double freq, double q, double gainDb, int sampleRate,
    double& b0, double& b1, double& b2, double& a1, double& a2, bool low)
{
    const double A = std::pow(10.0, gainDb / 40.0);
    const double w0 = 2.0 * M_PI * std::clamp(freq, 10.0, sampleRate / 2.0 - 100.0) / sampleRate;
    const double cw = std::cos(w0);
    const double sw = std::sin(w0);
    const double alpha = sw / (2.0 * std::max(0.1, q));
    const double sqA = 2.0 * std::sqrt(A) * alpha;
    double b0v, b1v, b2v, a0v, a1v, a2v;
    if (low) {
        b0v = A * ((A + 1.0) - (A - 1.0) * cw + sqA);
        b1v = 2.0 * A * ((A - 1.0) - (A + 1.0) * cw);
        b2v = A * ((A + 1.0) - (A - 1.0) * cw - sqA);
        a0v = (A + 1.0) + (A - 1.0) * cw + sqA;
        a1v = -2.0 * ((A - 1.0) + (A + 1.0) * cw);
        a2v = (A + 1.0) + (A - 1.0) * cw - sqA;
    } else {
        b0v = A * ((A + 1.0) + (A - 1.0) * cw + sqA);
        b1v = -2.0 * A * ((A - 1.0) + (A + 1.0) * cw);
        b2v = A * ((A + 1.0) + (A - 1.0) * cw - sqA);
        a0v = (A + 1.0) - (A - 1.0) * cw + sqA;
        a1v = 2.0 * ((A - 1.0) - (A + 1.0) * cw);
        a2v = (A + 1.0) - (A - 1.0) * cw - sqA;
    }
    b0 = b0v / a0v;
    b1 = b1v / a0v;
    b2 = b2v / a0v;
    a1 = a1v / a0v;
    a2 = a2v / a0v;
    return A;
}

} // namespace

void Biquad::designPeaking(double freq, double q, double gainDb, int sampleRate)
{
    const double A = std::pow(10.0, gainDb / 40.0);
    const double w0 = 2.0 * M_PI * std::clamp(freq, 10.0, sampleRate / 2.0 - 100.0) / sampleRate;
    const double cw = std::cos(w0);
    const double sw = std::sin(w0);
    const double alpha = sw / (2.0 * std::max(0.1, q));
    const double sqA = 2.0 * std::sqrt(A) * alpha;
    const double b0v = 1.0 + alpha * A;
    const double b1v = -2.0 * cw;
    const double b2v = 1.0 - alpha * A;
    const double a0v = 1.0 + alpha / A;
    const double a1v = -2.0 * cw;
    const double a2v = 1.0 - alpha / A;
    b0 = b0v / a0v;
    b1 = b1v / a0v;
    b2 = b2v / a0v;
    a1 = a1v / a0v;
    a2 = a2v / a0v;
    x1 = x2 = y1 = y2 = 0.0;
}

void Biquad::designLowShelf(double freq, double q, double gainDb, int sampleRate)
{
    shelfCoeffs(freq, q, gainDb, sampleRate, b0, b1, b2, a1, a2, true);
    x1 = x2 = y1 = y2 = 0.0;
}

void Biquad::designHighShelf(double freq, double q, double gainDb, int sampleRate)
{
    shelfCoeffs(freq, q, gainDb, sampleRate, b0, b1, b2, a1, a2, false);
    x1 = x2 = y1 = y2 = 0.0;
}

float Biquad::process(float in)
{
    const double x = in;
    const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
    x2 = x1;
    x1 = x;
    y2 = y1;
    y1 = y;
    return float(y);
}

void AudioDsp::prepare(int sampleRate)
{
    eqLow.designLowShelf(180.0, 0.7, eqLowGainDb, sampleRate);
    eqMid.designPeaking(1200.0, 0.9, eqMidGainDb, sampleRate);
    eqHigh.designHighShelf(6500.0, 0.7, eqHighGainDb, sampleRate);
    const int reverbLen = int(sampleRate * 0.18);
    reverbBuffer.assign(size_t(reverbLen), 0.0f);
    reverbPos = 0;
    compressorEnvelope = 0.0;
}

void AudioDsp::process(float* interleaved, int frames, int channels, int sampleRate)
{
    Q_UNUSED(sampleRate);
    for (int i = 0; i < frames; ++i) {
        float l = interleaved[i * channels];
        float r = channels > 1 ? interleaved[i * channels + 1] : l;
        if (eqEnabled) {
            l = eqLow.process(l);
            r = eqLow.process(r);
            l = eqMid.process(l);
            r = eqMid.process(r);
            l = eqHigh.process(l);
            r = eqHigh.process(r);
        }
        if (reverbEnabled && !reverbBuffer.isEmpty()) {
            const float delayed = reverbBuffer[reverbPos];
            const float dryL = l;
            const float dryR = r;
            l = dryL * float(1.0 - reverbMix) + delayed * float(reverbMix);
            r = dryR * float(1.0 - reverbMix) + delayed * float(reverbMix);
            reverbBuffer[reverbPos] = float((dryL * 0.5 + dryR * 0.5) * reverbDecay + delayed * 0.15);
            reverbPos = (reverbPos + 1) % reverbBuffer.size();
        }
        if (compressorEnabled) {
            const double level = std::max(std::abs(double(l)), std::abs(double(r)));
            const double alpha = level > compressorEnvelope ? 0.4 : 0.05;
            compressorEnvelope += (level - compressorEnvelope) * alpha;
            if (compressorEnvelope > compressorThreshold) {
                const double excess = compressorEnvelope - compressorThreshold;
                const double gr = compressorThreshold + excess / compressorRatio;
                const double gain = gr / std::max(compressorEnvelope, 1e-9);
                l = float(l * gain * compressorMakeup);
                r = float(r * gain * compressorMakeup);
            }
        }
        interleaved[i * channels] = std::clamp(l, -1.0f, 1.0f);
        if (channels > 1)
            interleaved[i * channels + 1] = std::clamp(r, -1.0f, 1.0f);
    }
}

AudioMixer::AudioMixer() = default;

QVector<float> AudioMixer::decodeClipAudio(const QString& path, int sampleRate, int channels,
    double* outDuration, QString* error)
{
    Q_UNUSED(channels);
    Decoder dec;
    if (!dec.open(path, error)) {
        if (outDuration) *outDuration = 0.0;
        return {};
    }
    if (outDuration)
        *outDuration = dec.info().duration;
    QVector<float> mono;
    const int estimate = int(std::max(1.0, dec.info().duration) * sampleRate);
    mono.reserve(estimate);
    while (!dec.atAudioEnd()) {
        AudioFrame chunk = dec.nextAudioChunk(sampleRate * 4);
        if (chunk.samples.isEmpty())
            break;
        const int ch = std::max(1, chunk.channels);
        const int frames = chunk.samples.size() / ch;
        for (int i = 0; i < frames; ++i) {
            double acc = 0.0;
            for (int c = 0; c < ch; ++c)
                acc += chunk.samples[size_t(i) * ch + c];
            mono.append(float(acc / ch));
        }
    }
    return mono;
}

void AudioMixer::prepare(const QVector<AudioClipInput>& clips, double masterGain, const AudioDsp& masterDsp)
{
    m_clips.clear();
    m_masterGain = masterGain;
    m_masterDsp = masterDsp;
    m_runtimeDsp = masterDsp;
    m_runtimeDsp.prepare(m_sampleRate);

    for (const AudioClipInput& in : clips) {
        if (in.mute || in.path.isEmpty())
            continue;
        double dur = 0.0;
        QString err;
        QVector<float> mono = decodeClipAudio(in.path, m_sampleRate, 2, &dur, &err);
        if (mono.isEmpty())
            continue;
        MixedClip clip;
        clip.samples = std::move(mono);
        clip.startSample = in.timelineStart * m_sampleRate;
        const double sourceFrames = clip.samples.size();
        const double playFrames = in.duration > 0.0
            ? std::min(sourceFrames, in.duration * m_sampleRate * std::max(0.01, in.speed))
            : sourceFrames;
        clip.endSample = clip.startSample + playFrames;
        clip.gain = in.gain;
        clip.pan = std::clamp(in.pan, -1.0, 1.0);
        clip.fadeInSamples = in.fadeIn * m_sampleRate;
        clip.fadeOutSamples = in.fadeOut * m_sampleRate;
        m_clips.append(std::move(clip));
    }
}

QVector<float> AudioMixer::renderRange(double startTime, double duration) const
{
    const int channels = 2;
    const int frames = std::max(0, int(duration * m_sampleRate));
    QVector<float> out(size_t(frames) * channels, 0.0f);
    if (frames == 0)
        return out;

    const double startSample = startTime * m_sampleRate;
    for (const MixedClip& clip : m_clips) {
        const double clipLen = std::max(1.0, clip.endSample - clip.startSample);
        const double srcToTimeline = clip.samples.size() / clipLen;
        for (int i = 0; i < frames; ++i) {
            const double rel = startSample + i - clip.startSample;
            if (rel < 0.0 || rel >= clipLen)
                continue;
            const int srcIdx = std::clamp(int(rel * srcToTimeline), 0, int(clip.samples.size()) - 1);
            float s = clip.samples[size_t(srcIdx)];
            const double absSample = rel;
            if (clip.fadeInSamples > 0.0 && absSample < clip.fadeInSamples)
                s *= float(absSample / clip.fadeInSamples);
            const double fromEnd = clipLen - absSample;
            if (clip.fadeOutSamples > 0.0 && fromEnd < clip.fadeOutSamples)
                s *= float(std::max(0.0, fromEnd) / clip.fadeOutSamples);
            const double panL = clip.pan <= 0 ? 1.0 : 1.0 - clip.pan;
            const double panR = clip.pan >= 0 ? 1.0 : 1.0 + clip.pan;
            out[size_t(i) * channels] += s * float(clip.gain * panL);
            out[size_t(i) * channels + 1] += s * float(clip.gain * panR);
        }
    }

    const float master = float(m_masterGain);
    for (int i = 0; i < frames * channels; ++i)
        out[i] = std::clamp(out[i] * master, -1.0f, 1.0f);
    m_runtimeDsp.process(out.data(), frames, channels, m_sampleRate);
    return out;
}

} // namespace zedit
