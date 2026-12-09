#include "media/AudioMixer.h"
#include "media/Decoder.h"
#include "media/Encoder.h"
#include "render/Compositor.h"
#include "core/Model.h"

#include <QStandardPaths>
#include <QGuiApplication>

#include <algorithm>
#include <cmath>
#include <QTemporaryDir>
#include <QtTest>

using namespace zedit;

static Project syntheticProject()
{
    Project p;
    p.name = QStringLiteral("fixture");
    Composition comp;
    comp.id = QStringLiteral("main");
    comp.name = QStringLiteral("Main");
    comp.width = 160;
    comp.height = 120;
    comp.fps = 10.0;
    comp.duration = 10.0;
    comp.backgroundColor = QColor(20, 30, 40);

    Layer solid;
    solid.type = LayerType::Solid;
    solid.name = QStringLiteral("bg");
    solid.solidColor = QColor(200, 100, 50);
    solid.duration = 10.0;
    solid.prop(QStringLiteral("position")).setStaticValue(QPointF(80.0, 60.0));
    solid.prop(QStringLiteral("scale")).setStaticValue(100.0);
    solid.prop(QStringLiteral("opacity")).setStaticValue(100.0);
    solid.ensureTransformProps();
    comp.layers.append(solid);

    Layer text;
    text.type = LayerType::Text;
    text.name = QStringLiteral("title");
    text.textStyle.text = QStringLiteral("Zedit");
    text.textStyle.fontSize = 32.0;
    text.duration = 10.0;
    text.prop(QStringLiteral("position")).setStaticValue(QPointF(80.0, 60.0));
    text.prop(QStringLiteral("opacity")).setStaticValue(100.0);
    text.ensureTransformProps();
    comp.layers.append(text);

    p.compositions.append(comp);
    p.mainCompositionId = comp.id;
    return p;
}

class TestExport : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
    }

    void renderFrameThroughCompositor()
    {
        const Project p = syntheticProject();
        Compositor compositor(const_cast<Project*>(&p));
        const QImage frame = compositor.renderFrame(QStringLiteral("main"), 5.0, 1.0);
        QCOMPARE(frame.width(), 160);
        QCOMPARE(frame.height(), 120);
        QVERIFY(frame.pixelColor(10, 10).red() > 150);
    }

    void pngSequenceExportAndRoundTrip()
    {
        QTemporaryDir dir;
        const QString pattern = dir.filePath(QStringLiteral("frame.png"));

        ExportSettings es;
        es.format = OutputFormat::PngSequence;
        es.width = 160;
        es.height = 120;
        es.fps = 10.0;
        es.outputPath = pattern;
        QString error;
        Encoder encoder;
        QVERIFY2(encoder.open(es, &error), qPrintable(error));

        const Project p = syntheticProject();
        Compositor compositor(const_cast<Project*>(&p));
        for (double f = 0.0; f < 10.0; ++f) {
            const QImage frame = compositor.renderFrame(QStringLiteral("main"), f, 1.0);
            QVERIFY(encoder.writeVideoFrame(frame, f / 10.0));
        }
        QVERIFY2(encoder.finish(&error), qPrintable(error));

        const ProbeResult probe = probeMedia(dir.filePath(QStringLiteral("frame000000.png")));
        QVERIFY(probe.error.isEmpty());
        QCOMPARE(probe.width, 160);
        QCOMPARE(probe.height, 120);

        Decoder decoder;
        QVERIFY2(decoder.open(dir.filePath(QStringLiteral("frame000000.png")), &error), qPrintable(error));
        const DecodedVideoFrame decoded = decoder.nextVideoFrame();
        QVERIFY(!decoded.image.isNull());
        QCOMPARE(decoded.image.width(), 160);
    }

    void stillExport()
    {
        QTemporaryDir dir;
        ExportSettings es;
        es.format = OutputFormat::StillPng;
        es.width = 160;
        es.height = 120;
        es.fps = 10.0;
        es.outputPath = dir.filePath(QStringLiteral("still.png"));
        QString error;
        Encoder encoder;
        QVERIFY2(encoder.open(es, &error), qPrintable(error));
        const Project p = syntheticProject();
        Compositor compositor(const_cast<Project*>(&p));
        QVERIFY(encoder.writeVideoFrame(compositor.renderFrame(QStringLiteral("main"), 0.0, 1.0), 0.0));
        QVERIFY2(encoder.finish(&error), qPrintable(error));
        QVERIFY(QFile::exists(es.outputPath));
        const ProbeResult probe = probeMedia(es.outputPath);
        QCOMPARE(probe.width, 160);
        QCOMPARE(probe.height, 120);
    }

    void wavExportAndAudioMix()
    {
        QTemporaryDir dir;
        ExportSettings es;
        es.format = OutputFormat::Wav;
        es.fps = 10.0;
        es.includeAudio = true;
        es.outputPath = dir.filePath(QStringLiteral("out.wav"));
        QString error;
        Encoder encoder;
        QVERIFY2(encoder.open(es, &error), qPrintable(error));

        QVector<float> samples(48000 * 2, 0.0f);
        for (int i = 0; i < 48000; ++i) {
            const float v = std::sin(i * 0.01f) * 0.5f;
            samples[i * 2] = v;
            samples[i * 2 + 1] = v;
        }
        QVERIFY(encoder.writeAudioFrame(samples.constData(), 48000, 2, 48000, 0.0));
        QVERIFY2(encoder.finish(&error), qPrintable(error));

        const ProbeResult probe = probeMedia(es.outputPath);
        QVERIFY2(probe.error.isEmpty(), qPrintable(probe.error));
        QVERIFY(probe.hasAudio);
        QCOMPARE(probe.audioSampleRate, 48000);
        QVERIFY(probe.duration > 0.9);
    }

    void audioMixerSampleAccurateSilence()
    {
        AudioMixer mixer;
        mixer.setSampleRate(48000);
        mixer.prepare({});
        const QVector<float> silence = mixer.renderRange(0.0, 1.0);
        QCOMPARE(silence.size(), 48000 * 2);
        for (const float s : silence)
            QCOMPARE(s, 0.0f);
    }

    void audioMixerGainAndFade()
    {
        QTemporaryDir dir;
        const QString wav = dir.filePath(QStringLiteral("tone.wav"));
        {
            ExportSettings es;
            es.format = OutputFormat::Wav;
            es.outputPath = wav;
            QString error;
            Encoder encoder;
            QVERIFY2(encoder.open(es, &error), qPrintable(error));
            QVector<float> samples(48000 * 2, 0.0f);
            for (int i = 0; i < 48000; ++i) {
                samples[i * 2] = 0.8f;
                samples[i * 2 + 1] = 0.8f;
            }
            QVERIFY(encoder.writeAudioFrame(samples.constData(), 48000, 2, 48000, 0.0));
            QVERIFY2(encoder.finish(&error), qPrintable(error));
        }

        AudioClipInput clip;
        clip.path = wav;
        clip.timelineStart = 0.0;
        clip.duration = 1.0;
        clip.gain = 0.5;
        clip.fadeOut = 0.5;
        AudioMixer mixer;
        mixer.setSampleRate(48000);
        mixer.prepare({ clip });
        const QVector<float> mixed = mixer.renderRange(0.0, 1.0);
        QCOMPARE(mixed.size(), 48000 * 2);
        QVERIFY(qAbs(mixed[0] - 0.4f) < 0.05f);
        QVERIFY(qAbs(mixed[(48000 - 200) * 2]) < 0.1f);
    }
};

QTEST_MAIN(TestExport)
#include "tst_export.moc"
