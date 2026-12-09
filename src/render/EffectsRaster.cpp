#include "EffectsRaster.h"

#include <QFile>
#include <QPainter>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QTextStream>

#include <algorithm>
#include <cmath>
#include <functional>

namespace zedit {

namespace {

inline int wrapIndex(int v, int n)
{
    return std::clamp(v, 0, n - 1);
}

QImage boxBlurPass(const QImage& src, int radius, bool horizontal)
{
    QImage dst(src.size(), QImage::Format_RGBA8888_Premultiplied);
    const int w = src.width(), h = src.height();
    const int span = radius * 2 + 1;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            int r = 0, g = 0, b = 0, a = 0;
            for (int k = -radius; k <= radius; ++k) {
                const int sx = horizontal ? wrapIndex(x + k, w) : x;
                const int sy = horizontal ? y : wrapIndex(y + k, h);
                const QRgb p = src.pixel(sx, sy);
                r += qRed(p);
                g += qGreen(p);
                b += qBlue(p);
                a += qAlpha(p);
            }
            dst.setPixel(x, y, qRgba(r / span, g / span, b / span, a / span));
        }
    }
    return dst;
}

QImage remap(const QImage& src, const std::function<QPointF(double, double)>& map)
{
    QImage dst(src.size(), QImage::Format_RGBA8888_Premultiplied);
    dst.fill(Qt::transparent);
    const int w = src.width(), h = src.height();
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const QPointF s = map(x + 0.5, y + 0.5);
            const int sx = int(std::floor(s.x()));
            const int sy = int(std::floor(s.y()));
            const double fx = s.x() - sx;
            const double fy = s.y() - sy;
            if (sx < -1 || sy < -1 || sx >= w || sy >= h)
                continue;
            const QRgb p00 = src.pixel(wrapIndex(sx, w), wrapIndex(sy, h));
            const QRgb p10 = src.pixel(wrapIndex(sx + 1, w), wrapIndex(sy, h));
            const QRgb p01 = src.pixel(wrapIndex(sx, w), wrapIndex(sy + 1, h));
            const QRgb p11 = src.pixel(wrapIndex(sx + 1, w), wrapIndex(sy + 1, h));
            auto lerp = [fx, fy](int c00, int c10, int c01, int c11) {
                return int(c00 * (1 - fx) * (1 - fy) + c10 * fx * (1 - fy)
                    + c01 * (1 - fx) * fy + c11 * fx * fy);
            };
            dst.setPixel(x, y, qRgba(
                lerp(qRed(p00), qRed(p10), qRed(p01), qRed(p11)),
                lerp(qGreen(p00), qGreen(p10), qGreen(p01), qGreen(p11)),
                lerp(qBlue(p00), qBlue(p10), qBlue(p01), qBlue(p11)),
                lerp(qAlpha(p00), qAlpha(p10), qAlpha(p01), qAlpha(p11))));
        }
    }
    return dst;
}

QImage perPixel(const QImage& src, const std::function<void(int&, int&, int&, int&)>& fn)
{
    QImage dst = src.convertToFormat(QImage::Format_RGBA8888_Premultiplied);
    for (int y = 0; y < dst.height(); ++y) {
        QRgb* line = reinterpret_cast<QRgb*>(dst.scanLine(y));
        for (int x = 0; x < dst.width(); ++x) {
            int r = qRed(line[x]), g = qGreen(line[x]), b = qBlue(line[x]), a = qAlpha(line[x]);
            fn(r, g, b, a);
            line[x] = qRgba(std::clamp(r, 0, 255), std::clamp(g, 0, 255), std::clamp(b, 0, 255),
                std::clamp(a, 0, 255));
        }
    }
    return dst;
}

} // namespace

QImage EffectsRaster::gaussianBlur(const QImage& src, double radius, int iterations)
{
    if (radius < 0.5)
        return src;
    QImage img = src.convertToFormat(QImage::Format_RGBA8888_Premultiplied);
    const int r = std::max(1, int(radius / 2.0));
    const int passes = std::clamp(iterations, 1, 4);
    for (int i = 0; i < passes; ++i) {
        img = boxBlurPass(img, r, true);
        img = boxBlurPass(img, r, false);
    }
    return img;
}

QImage EffectsRaster::motionBlur(const QImage& src, double angleDeg, double length)
{
    if (length < 1)
        return src;
    QImage img = src.convertToFormat(QImage::Format_RGBA8888_Premultiplied);
    QImage acc(img.size(), QImage::Format_RGBA8888_Premultiplied);
    acc.fill(Qt::transparent);
    const int steps = std::clamp(int(length), 2, 48);
    const double rad = qDegreesToRadians(angleDeg);
    const double dx = std::cos(rad), dy = std::sin(rad);
    QPainter p(&acc);
    p.setOpacity(1.0 / steps);
    for (int i = 0; i < steps; ++i) {
        const double t = (i / double(steps - 1) - 0.5) * length;
        p.drawImage(dx * t, dy * t, img);
    }
    p.end();
    return acc;
}

QImage EffectsRaster::radialBlur(const QImage& src, double amount, QPointF centerPercent)
{
    if (amount < 1)
        return src;
    QImage img = src.convertToFormat(QImage::Format_RGBA8888_Premultiplied);
    QImage acc(img.size(), QImage::Format_RGBA8888_Premultiplied);
    acc.fill(Qt::transparent);
    const int steps = std::clamp(int(amount), 2, 32);
    const QPointF c(centerPercent.x() / 100.0 * img.width(), centerPercent.y() / 100.0 * img.height());
    QPainter p(&acc);
    p.setOpacity(1.0 / steps);
    for (int i = 0; i < steps; ++i) {
        const double t = (i / double(steps - 1) - 0.5) * amount * 0.02;
        p.save();
        p.translate(c);
        p.rotate(t * 5.0);
        p.scale(1.0 - t * 0.05, 1.0 - t * 0.05);
        p.translate(-c);
        p.drawImage(0, 0, img);
        p.restore();
    }
    p.end();
    return acc;
}

QImage EffectsRaster::glow(const QImage& src, double radius, double intensity, const QColor& tint)
{
    QImage blurred = gaussianBlur(src, radius, 2);
    QImage out(src.size(), QImage::Format_RGBA8888_Premultiplied);
    out.fill(Qt::transparent);
    QPainter p(&out);
    p.setCompositionMode(QPainter::CompositionMode_Lighten);
    p.setOpacity(std::clamp(intensity * 0.5, 0.0, 1.0));
    if (tint.isValid() && tint != QColor(Qt::white)) {
        QImage tinted(blurred.size(), QImage::Format_RGBA8888_Premultiplied);
        tinted.fill(tint);
        QPainter tp(&tinted);
        tp.setCompositionMode(QPainter::CompositionMode_Multiply);
        tp.drawImage(0, 0, blurred);
        tp.end();
        p.drawImage(0, 0, tinted);
    } else {
        p.drawImage(0, 0, blurred);
    }
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    p.setOpacity(1.0);
    p.drawImage(0, 0, src);
    p.end();
    return out;
}

QImage EffectsRaster::dropShadow(const QImage& src, QPointF offset, double radius, double strength,
    const QColor& color)
{
    QImage alphaMask(src.size(), QImage::Format_RGBA8888_Premultiplied);
    alphaMask.fill(Qt::transparent);
    QPainter mp(&alphaMask);
    mp.drawImage(0, 0, src);
    mp.setCompositionMode(QPainter::CompositionMode_SourceIn);
    mp.fillRect(alphaMask.rect(), color);
    mp.end();
    QImage shadow = gaussianBlur(alphaMask, radius, 2);
    QImage out(src.size(), QImage::Format_RGBA8888_Premultiplied);
    out.fill(Qt::transparent);
    QPainter p(&out);
    p.setOpacity(std::clamp(strength, 0.0, 3.0));
    p.drawImage(offset, shadow);
    p.setOpacity(1.0);
    p.drawImage(0, 0, src);
    p.end();
    return out;
}

QImage EffectsRaster::strokeOutline(const QImage& src, double width, const QColor& color)
{
    if (width < 1)
        return src;
    QImage out(src.size(), QImage::Format_RGBA8888_Premultiplied);
    out.fill(Qt::transparent);
    QPainter p(&out);
    const int r = std::max(1, int(width));
    for (int dy = -r; dy <= r; ++dy) {
        for (int dx = -r; dx <= r; ++dx) {
            if (dx * dx + dy * dy > r * r)
                continue;
            p.save();
            p.translate(dx, dy);
            p.drawImage(0, 0, src);
            p.restore();
        }
    }
    p.setCompositionMode(QPainter::CompositionMode_SourceIn);
    p.fillRect(out.rect(), color);
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    p.drawImage(0, 0, src);
    p.end();
    return out;
}

QImage EffectsRaster::colorCorrect(const QImage& src, double exposure, double contrast, double saturation,
    double vibrance, double temperature, double tint, double gamma)
{
    const double expFactor = std::pow(2.0, exposure);
    const double c = 1.0 + contrast / 100.0;
    const double s = 1.0 + saturation / 100.0;
    const double v = vibrance / 100.0;
    const double temp = temperature / 100.0;
    const double tintAmt = tint / 100.0;
    const double invGamma = 1.0 / std::max(0.05, gamma);
    return perPixel(src, [&](int& r, int& g, int& b, int&) {
        double rf = (r / 255.0) * expFactor * (1.0 + temp * 0.2);
        double gf = (g / 255.0) * expFactor * (1.0 + tintAmt * 0.15);
        double bf = (b / 255.0) * expFactor * (1.0 - temp * 0.2);
        rf = (rf - 0.5) * c + 0.5;
        gf = (gf - 0.5) * c + 0.5;
        bf = (bf - 0.5) * c + 0.5;
        const double l = 0.2126 * rf + 0.7152 * gf + 0.0722 * bf;
        rf = l + (rf - l) * s;
        gf = l + (gf - l) * s;
        bf = l + (bf - l) * s;
        if (v != 0.0) {
            const double mx = std::max({rf, gf, bf});
            const double mn = std::min({rf, gf, bf});
            const double sat = mx - mn;
            const double vib = v * (1.0 - sat);
            rf = l + (rf - l) * (1.0 + vib);
            gf = l + (gf - l) * (1.0 + vib);
            bf = l + (bf - l) * (1.0 + vib);
        }
        r = int(std::pow(std::clamp(rf, 0.0, 1.0), invGamma) * 255.0);
        g = int(std::pow(std::clamp(gf, 0.0, 1.0), invGamma) * 255.0);
        b = int(std::pow(std::clamp(bf, 0.0, 1.0), invGamma) * 255.0);
    });
}

QImage EffectsRaster::levels(const QImage& src, double inBlack, double inWhite, double gamma, double outBlack,
    double outWhite)
{
    const double span = std::max(1.0, inWhite - inBlack);
    return perPixel(src, [&](int& r, int& g, int& b, int&) {
        auto map = [&](int c) {
            double v = (c - inBlack) / span;
            v = std::clamp(v, 0.0, 1.0);
            v = std::pow(v, 1.0 / std::max(0.05, gamma));
            return int(outBlack + v * (outWhite - outBlack));
        };
        r = map(r);
        g = map(g);
        b = map(b);
    });
}

QImage EffectsRaster::curves(const QImage& src, double r0, double r1, double g0, double g1, double b0, double b1)
{
    return perPixel(src, [&](int& r, int& g, int& b, int&) {
        r = int(std::clamp((r - r0) * 255.0 / std::max(1.0, r1 - r0), 0.0, 255.0));
        g = int(std::clamp((g - g0) * 255.0 / std::max(1.0, g1 - g0), 0.0, 255.0));
        b = int(std::clamp((b - b0) * 255.0 / std::max(1.0, b1 - b0), 0.0, 255.0));
    });
}

bool Lut3D::load(const QString& path, QString* error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (error) *error = file.errorString();
        return false;
    }
    m_table.clear();
    m_size = 0;
    QTextStream in(&file);
    static const QRegularExpression ws(QStringLiteral("\\s+"));
    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (line.isEmpty() || line.startsWith(u'#') || line.startsWith(u"TITLE"))
            continue;
        const QStringList parts = line.split(ws, Qt::SkipEmptyParts);
        if (parts.isEmpty())
            continue;
        if (parts[0] == QLatin1String("LUT_3D_SIZE")) {
            m_size = parts.value(1).toInt();
            if (m_size < 2 || m_size > 256) {
                if (error) *error = QStringLiteral("bad LUT_3D_SIZE");
                m_size = 0;
                return false;
            }
            m_table.reserve(m_size * m_size * m_size);
            continue;
        }
        if (parts[0] == QLatin1String("LUT_1D_SIZE") || parts[0] == QLatin1String("DOMAIN_MIN")
            || parts[0] == QLatin1String("DOMAIN_MAX"))
            continue;
        bool okR = false, okG = false, okB = false;
        const double r = parts.value(0).toDouble(&okR);
        const double g = parts.value(1).toDouble(&okG);
        const double b = parts.value(2).toDouble(&okB);
        if (!okR || !okG || !okB)
            continue;
        m_table.append(qRgb(int(std::clamp(r, 0.0, 1.0) * 255.0),
            int(std::clamp(g, 0.0, 1.0) * 255.0),
            int(std::clamp(b, 0.0, 1.0) * 255.0)));
    }
    if (m_size <= 0 || m_table.isEmpty()) {
        if (error) *error = QStringLiteral("no LUT data");
        m_size = 0;
        return false;
    }
    return true;
}

QColor Lut3D::sample(int r, int g, int b) const
{
    const int idx = r + g * m_size + b * m_size * m_size;
    if (idx < 0 || idx >= m_table.size())
        return QColor(r, g, b);
    return QColor(m_table[idx]);
}

QColor Lut3D::apply(const QColor& in, double intensity) const
{
    if (!isValid())
        return in;
    const int r = std::clamp(int(in.redF() * (m_size - 1) + 0.5), 0, m_size - 1);
    const int g = std::clamp(int(in.greenF() * (m_size - 1) + 0.5), 0, m_size - 1);
    const int b = std::clamp(int(in.blueF() * (m_size - 1) + 0.5), 0, m_size - 1);
    const QColor mapped = sample(r, g, b);
    return QColor::fromRgbF(
        in.redF() + (mapped.redF() - in.redF()) * intensity,
        in.greenF() + (mapped.greenF() - in.greenF()) * intensity,
        in.blueF() + (mapped.blueF() - in.blueF()) * intensity,
        in.alphaF());
}

QImage EffectsRaster::applyLut(const QImage& src, const QString& cubePath, double intensity, QString* error)
{
    Lut3D lut;
    if (!lut.load(cubePath, error))
        return src;
    const double k = std::clamp(intensity / 100.0, 0.0, 1.0);
    return perPixel(src, [&](int& r, int& g, int& b, int&) {
        const QColor out = lut.apply(QColor(r, g, b), k);
        r = out.red();
        g = out.green();
        b = out.blue();
    });
}

QImage EffectsRaster::chromaticAberration(const QImage& src, double amount, double angleDeg)
{
    if (amount < 0.5)
        return src;
    const double rad = qDegreesToRadians(angleDeg);
    const double dx = std::cos(rad) * amount;
    const double dy = std::sin(rad) * amount;
    QImage out(src.size(), QImage::Format_RGBA8888_Premultiplied);
    out.fill(Qt::transparent);
    auto channelPlane = [&](double ox, double oy, const QColor& mask) {
        QImage plane(src.size(), QImage::Format_RGBA8888_Premultiplied);
        plane.fill(Qt::transparent);
        QPainter pp(&plane);
        pp.drawImage(ox, oy, src);
        pp.setCompositionMode(QPainter::CompositionMode_SourceIn);
        pp.fillRect(plane.rect(), mask);
        pp.end();
        return plane;
    };
    const QImage rPlane = channelPlane(-dx, -dy, QColor(255, 0, 0, 255));
    const QImage gPlane = channelPlane(0, 0, QColor(0, 255, 0, 255));
    const QImage bPlane = channelPlane(dx, dy, QColor(0, 0, 255, 255));
    QPainter po(&out);
    po.setOpacity(1.0 / 3.0);
    po.drawImage(0, 0, rPlane);
    po.drawImage(0, 0, gPlane);
    po.drawImage(0, 0, bPlane);
    po.end();
    return out;
}

QImage EffectsRaster::glitch(const QImage& src, double intensity, double blockSize, int seed, double timeSeconds)
{
    QImage out = src.convertToFormat(QImage::Format_RGBA8888_Premultiplied);
    const int w = out.width(), h = out.height();
    const int block = std::max(2, int(blockSize));
    QRandomGenerator rng(quint32(seed) + quint32(timeSeconds * 60.0));
    const int bands = int(h / block);
    const int maxShift = int(intensity / 100.0 * w * 0.2);
    for (int band = 0; band < bands; ++band) {
        if (rng.generateDouble() > intensity / 100.0 * 0.6)
            continue;
        const int y = band * block;
        const int shift = int((rng.generateDouble() - 0.5) * 2 * maxShift);
        for (int yy = y; yy < std::min(h, y + block); ++yy) {
            QRgb* line = reinterpret_cast<QRgb*>(out.scanLine(yy));
            QVector<QRgb> copy(w);
            for (int x = 0; x < w; ++x)
                copy[x] = line[x];
            for (int x = 0; x < w; ++x)
                line[x] = copy[wrapIndex(x - shift, w)];
        }
    }
    return out;
}

QImage EffectsRaster::vhs(const QImage& src, double aberration, double noise, double scanlines, double jitter,
    double timeSeconds)
{
    QImage img = chromaticAberration(src, aberration, 0.0);
    const int w = img.width(), h = img.height();
    const int jitterPx = int(jitter / 100.0 * w * 0.01 * (std::sin(timeSeconds * 8.0) + 1.0));
    if (jitterPx != 0) {
        QImage shifted(img.size(), QImage::Format_RGBA8888_Premultiplied);
        QPainter p(&shifted);
        p.drawImage(jitterPx, 0, img);
        p.end();
        img = shifted;
    }
    QImage out = img;
    QPainter p(&out);
    if (scanlines > 0) {
        p.setOpacity(scanlines / 100.0 * 0.4);
        p.setPen(Qt::black);
        for (int y = 0; y < h; y += 2)
            p.drawLine(0, y, w, y);
        p.setOpacity(1.0);
    }
    if (noise > 0) {
        QRandomGenerator rng(quint32(timeSeconds * 1000.0));
        p.setOpacity(noise / 100.0 * 0.3);
        const int dots = int(w * h * 0.002 * (noise / 100.0));
        for (int i = 0; i < dots; ++i) {
            const int x = int(rng.generateDouble() * w);
            const int y = int(rng.generateDouble() * h);
            const int v = int(rng.generateDouble() * 255);
            p.setPen(QColor(v, v, v));
            p.drawPoint(x, y);
        }
        p.setOpacity(1.0);
    }
    p.end();
    return out;
}

QImage EffectsRaster::pixelate(const QImage& src, int cell)
{
    const int c = std::max(1, cell);
    QImage small = src.scaled(std::max(1, src.width() / c), std::max(1, src.height() / c),
        Qt::IgnoreAspectRatio, Qt::FastTransformation);
    return small.scaled(src.size(), Qt::IgnoreAspectRatio, Qt::FastTransformation);
}

QImage EffectsRaster::halftone(const QImage& src, double cell, double angleDeg)
{
    const double c = std::max(2.0, cell);
    QImage gray = src.convertToFormat(QImage::Format_Grayscale8);
    QImage out(src.size(), QImage::Format_RGBA8888_Premultiplied);
    out.fill(Qt::transparent);
    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(out.rect().center());
    p.rotate(angleDeg);
    p.translate(-out.rect().center());
    const double r = c / 2.0;
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 255));
    for (double y = 0; y < out.height() + c; y += c) {
        for (double x = 0; x < out.width() + c; x += c) {
            const int sx = std::clamp(int(x), 0, gray.width() - 1);
            const int sy = std::clamp(int(y), 0, gray.height() - 1);
            const double lum = 1.0 - gray.constBits()[size_t(sy) * gray.bytesPerLine() + sx] / 255.0;
            if (lum < 0.05)
                continue;
            p.drawEllipse(QPointF(x, y), r * lum, r * lum);
        }
    }
    p.end();
    return out;
}

QImage EffectsRaster::noiseGrain(const QImage& src, double amount, double size, bool monochrome, double timeSeconds)
{
    const double k = amount / 100.0;
    if (k <= 0)
        return src;
    QRandomGenerator rng(quint32(timeSeconds * 1000.0) ^ 0x9e3779b9u);
    const int s = std::max(1, int(size));
    QImage out = src.convertToFormat(QImage::Format_RGBA8888_Premultiplied);
    for (int y = 0; y < out.height(); y += s) {
        for (int x = 0; x < out.width(); x += s) {
            const double n = (rng.generateDouble() - 0.5) * 2.0 * k * 255.0;
            const int endY = std::min(y + s, out.height());
            const int endX = std::min(x + s, out.width());
            for (int yy = y; yy < endY; ++yy) {
                QRgb* line = reinterpret_cast<QRgb*>(out.scanLine(yy));
                for (int xx = x; xx < endX; ++xx) {
                    int r = qRed(line[xx]), g = qGreen(line[xx]), b = qBlue(line[xx]);
                    if (monochrome) {
                        r = int(std::clamp(r + n, 0.0, 255.0));
                        g = int(std::clamp(g + n, 0.0, 255.0));
                        b = int(std::clamp(b + n, 0.0, 255.0));
                    } else {
                        r = int(std::clamp(r + n, 0.0, 255.0));
                        g = int(std::clamp(g + n * 0.7, 0.0, 255.0));
                        b = int(std::clamp(b - n * 0.7, 0.0, 255.0));
                    }
                    line[xx] = qRgba(r, g, b, qAlpha(line[xx]));
                }
            }
        }
    }
    return out;
}

QImage EffectsRaster::wave(const QImage& src, double amplitude, double wavelength, double speed, bool vertical,
    double timeSeconds)
{
    const double phase = timeSeconds * speed;
    const double wl = std::max(2.0, wavelength);
    return remap(src.convertToFormat(QImage::Format_RGBA8888_Premultiplied),
        [&](double x, double y) -> QPointF {
            if (vertical)
                return {x + std::sin((y / wl + phase) * 2.0 * M_PI) * amplitude, y};
            return {x, y + std::sin((x / wl + phase) * 2.0 * M_PI) * amplitude};
        });
}

QImage EffectsRaster::twist(const QImage& src, double angleDeg, double radiusPercent)
{
    const int w = src.width(), h = src.height();
    const QPointF c(w / 2.0, h / 2.0);
    const double radius = std::min(w, h) * radiusPercent / 100.0;
    const double angle = qDegreesToRadians(angleDeg);
    return remap(src.convertToFormat(QImage::Format_RGBA8888_Premultiplied),
        [&](double x, double y) -> QPointF {
            const double dx = x - c.x(), dy = y - c.y();
            const double dist = std::hypot(dx, dy);
            if (dist > radius)
                return QPointF{x, y};
            const double t = 1.0 - dist / radius;
            const double a = angle * t * t;
            const double cs = std::cos(a), sn = std::sin(a);
            return {c.x() + dx * cs - dy * sn, c.y() + dx * sn + dy * cs};
        });
}

QImage EffectsRaster::bulge(const QImage& src, double amount, QPointF centerPercent, double radiusPercent)
{
    const int w = src.width(), h = src.height();
    const QPointF c(centerPercent.x() / 100.0 * w, centerPercent.y() / 100.0 * h);
    const double radius = std::min(w, h) * radiusPercent / 100.0;
    const double k = amount / 100.0;
    return remap(src.convertToFormat(QImage::Format_RGBA8888_Premultiplied),
        [&](double x, double y) -> QPointF {
            const double dx = x - c.x(), dy = y - c.y();
            const double dist = std::hypot(dx, dy);
            if (dist > radius || dist < 1e-6)
                return QPointF{x, y};
            const double t = dist / radius;
            const double scale = 1.0 - k * (1.0 - t * t);
            return {c.x() + dx * scale, c.y() + dy * scale};
        });
}

QImage EffectsRaster::lensDistortion(const QImage& src, double k1, double k2)
{
    const int w = src.width(), h = src.height();
    const QPointF c(w / 2.0, h / 2.0);
    const double maxDist = std::hypot(c.x(), c.y());
    const double k1v = k1 / 100.0;
    const double k2v = k2 / 100.0;
    return remap(src.convertToFormat(QImage::Format_RGBA8888_Premultiplied),
        [&](double x, double y) -> QPointF {
            const double dx = (x - c.x()) / maxDist;
            const double dy = (y - c.y()) / maxDist;
            const double r2 = dx * dx + dy * dy;
            const double f = 1.0 + k1v * r2 + k2v * r2 * r2;
            return {c.x() + dx * maxDist * f, c.y() + dy * maxDist * f};
        });
}

QImage EffectsRaster::wipe(const QImage& src, double progress, double angleDeg, double softness)
{
    if (progress >= 100.0)
        return QImage();
    if (progress <= 0.0)
        return src;
    const int w = src.width(), h = src.height();
    const double rad = qDegreesToRadians(angleDeg);
    const double nx = std::cos(rad), ny = std::sin(rad);
    QImage out = src.convertToFormat(QImage::Format_RGBA8888_Premultiplied);
    const double edge = std::max(1.0, softness / 100.0 * std::min(w, h) * 0.2);
    const double threshold = progress / 100.0 * (std::abs(nx) * w + std::abs(ny) * h);
    for (int y = 0; y < h; ++y) {
        QRgb* line = reinterpret_cast<QRgb*>(out.scanLine(y));
        for (int x = 0; x < w; ++x) {
            const double d = nx * x + ny * y;
            const double alpha = std::clamp((threshold - d) / edge, 0.0, 1.0);
            line[x] = qRgba(qRed(line[x]), qGreen(line[x]), qBlue(line[x]),
                int(qAlpha(line[x]) * alpha));
        }
    }
    return out;
}

QImage EffectsRaster::apply(const QImage& input, const EffectInstance& effect, double frame, QSize compSize,
    double timeSeconds)
{
    if (!effect.enabled)
        return input;
    const QString id = effect.defId;
    auto num = [&](const QString& p) { return effect.value(p, frame).toDouble(); };
    auto pt = [&](const QString& p) { return effect.value(p, frame).toPointF(); };
    auto col = [&](const QString& p) { return effect.value(p, frame).value<QColor>(); };
    auto str = [&](const QString& p) { return effect.value(p, frame).toString(); };
    auto boolean = [&](const QString& p) { return effect.value(p, frame).toBool(); };

    QImage img = input;
    if (id == QLatin1String("blur-gaussian"))
        img = gaussianBlur(img, num("radius"), int(num("iterations")));
    else if (id == QLatin1String("blur-motion"))
        img = motionBlur(img, num("angle"), num("length"));
    else if (id == QLatin1String("blur-radial"))
        img = radialBlur(img, num("amount"), pt("center"));
    else if (id == QLatin1String("glow"))
        img = glow(img, num("radius"), num("intensity"), col("color"));
    else if (id == QLatin1String("drop-shadow"))
        img = dropShadow(img, pt("offset"), num("radius"), num("strength"), col("color"));
    else if (id == QLatin1String("stroke"))
        img = strokeOutline(img, num("width"), col("color"));
    else if (id == QLatin1String("color-correct"))
        img = colorCorrect(img, num("exposure"), num("contrast"), num("saturation"), num("vibrance"),
            num("temperature"), num("tint"), num("gamma"));
    else if (id == QLatin1String("levels"))
        img = levels(img, num("inBlack"), num("inWhite"), num("gamma"), num("outBlack"), num("outWhite"));
    else if (id == QLatin1String("curves"))
        img = curves(img, num("r0"), num("r1"), num("g0"), num("g1"), num("b0"), num("b1"));
    else if (id == QLatin1String("lut"))
        img = applyLut(img, str("file"), num("intensity"));
    else if (id == QLatin1String("chromatic-aberration"))
        img = chromaticAberration(img, num("amount"), num("angle"));
    else if (id == QLatin1String("glitch"))
        img = glitch(img, num("intensity"), num("blockSize"), int(num("seed")), timeSeconds);
    else if (id == QLatin1String("vhs"))
        img = vhs(img, num("aberration"), num("noise"), num("scanlines"), num("jitter"), timeSeconds);
    else if (id == QLatin1String("pixelate"))
        img = pixelate(img, int(num("size")));
    else if (id == QLatin1String("halftone"))
        img = halftone(img, num("size"), num("angle"));
    else if (id == QLatin1String("noise-grain"))
        img = noiseGrain(img, num("amount"), num("size"), boolean("monochrome"), timeSeconds);
    else if (id == QLatin1String("wave"))
        img = wave(img, num("amplitude"), num("wavelength"), num("speed"),
            str("direction") == QLatin1String("vertical"), timeSeconds);
    else if (id == QLatin1String("twist"))
        img = twist(img, num("angle"), num("radius"));
    else if (id == QLatin1String("bulge"))
        img = bulge(img, num("amount"), pt("center"), num("radius"));
    else if (id == QLatin1String("lens-distortion"))
        img = lensDistortion(img, num("k1"), num("k2"));
    else if (id == QLatin1String("wipe"))
        img = wipe(img, num("progress"), num("angle"), num("softness"));
    Q_UNUSED(compSize);
    return img;
}

} // namespace zedit
