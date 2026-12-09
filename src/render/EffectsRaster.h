#pragma once

#include "core/Effect.h"

#include <QColor>
#include <QImage>
#include <QVector>

namespace zedit {

class EffectsRaster {
public:
    static QImage apply(const QImage& input, const EffectInstance& effect, double frame, QSize compSize,
        double timeSeconds = 0.0);

    static QImage gaussianBlur(const QImage& src, double radius, int iterations);
    static QImage motionBlur(const QImage& src, double angleDeg, double length);
    static QImage radialBlur(const QImage& src, double amount, QPointF centerPercent);
    static QImage glow(const QImage& src, double radius, double intensity, const QColor& tint);
    static QImage dropShadow(const QImage& src, QPointF offset, double radius, double strength, const QColor& color);
    static QImage strokeOutline(const QImage& src, double width, const QColor& color);
    static QImage colorCorrect(const QImage& src, double exposure, double contrast, double saturation,
        double vibrance, double temperature, double tint, double gamma);
    static QImage levels(const QImage& src, double inBlack, double inWhite, double gamma, double outBlack,
        double outWhite);
    static QImage curves(const QImage& src, double r0, double r1, double g0, double g1, double b0, double b1);
    static QImage applyLut(const QImage& src, const QString& cubePath, double intensity, QString* error = nullptr);
    static QImage chromaticAberration(const QImage& src, double amount, double angleDeg);
    static QImage glitch(const QImage& src, double intensity, double blockSize, int seed, double timeSeconds);
    static QImage vhs(const QImage& src, double aberration, double noise, double scanlines, double jitter,
        double timeSeconds);
    static QImage pixelate(const QImage& src, int cell);
    static QImage halftone(const QImage& src, double cell, double angleDeg);
    static QImage noiseGrain(const QImage& src, double amount, double size, bool monochrome, double timeSeconds);
    static QImage wave(const QImage& src, double amplitude, double wavelength, double speed, bool vertical,
        double timeSeconds);
    static QImage twist(const QImage& src, double angleDeg, double radiusPercent);
    static QImage bulge(const QImage& src, double amount, QPointF centerPercent, double radiusPercent);
    static QImage lensDistortion(const QImage& src, double k1, double k2);
    static QImage wipe(const QImage& src, double progress, double angleDeg, double softness);
};

class Lut3D {
public:
    bool load(const QString& path, QString* error = nullptr);
    QColor apply(const QColor& in, double intensity) const;
    bool isValid() const { return m_size > 0; }

private:
    QColor sample(int r, int g, int b) const;
    int m_size = 0;
    QVector<QRgb> m_table;
};

} // namespace zedit
