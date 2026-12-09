#include "Raster.h"

#include "render/EffectsRaster.h"

#include <QFontDatabase>
#include <QFontMetricsF>
#include <QLinearGradient>
#include <QPainter>
#include <QRadialGradient>
#include <algorithm>

namespace zedit {

namespace {

double charWeight(double frame, int index, double stagger)
{
    if (frame <= 0.0 || stagger == 0.0)
        return 1.0;
    return std::clamp(frame - index * stagger, 0.0, 1.0);
}

struct GlyphRun {
    QChar ch;
    double x = 0.0;
    double advance = 0.0;
    int index = 0;
};

} // namespace

QImage TextRaster::render(const TextStyleData& style, double frame, const LayerAnim& anim, QSize canvas,
    double scale)
{
    Q_UNUSED(anim);
    const double s = std::max(0.05, scale);
    const int imgW = std::max(1, qRound(canvas.width() * s));
    const int imgH = std::max(1, qRound(canvas.height() * s));

    QFont font(style.fontFamily);
    font.setPixelSize(std::max(1, qRound(style.fontSize * s)));
    font.setBold(style.bold);
    font.setItalic(style.italic);
    const QFontMetricsF fm(font);

    QStringList lines = style.text.split(QLatin1Char('\n'));
    const double lineSpacing = style.fontSize * s * style.lineHeight;
    double maxWidth = 0.0;
    QVector<QVector<GlyphRun>> runs;
    runs.reserve(lines.size());

    int globalIndex = 0;
    for (const QString& line : lines) {
        QVector<GlyphRun> row;
        double x = 0.0;
        for (const QChar ch : line) {
            GlyphRun g;
            g.ch = ch;
            g.advance = fm.horizontalAdvance(ch) + style.tracking * s;
            g.x = x;
            g.index = globalIndex++;
            x += g.advance;
            row.append(g);
        }
        maxWidth = std::max(maxWidth, x);
        runs.append(row);
    }

    const double blockW = maxWidth;
    const double blockH = lineSpacing * std::max(1, static_cast<int>(lines.size()));
    const double originX = (imgW - blockW) / 2.0;
    const double originY = (imgH - blockH) / 2.0 + fm.ascent();

    QImage textImg(imgW, imgH, QImage::Format_ARGB32_Premultiplied);
    textImg.fill(Qt::transparent);
    QImage shadowImg;
    if (style.shadow) {
        shadowImg = QImage(imgW, imgH, QImage::Format_ARGB32_Premultiplied);
        shadowImg.fill(Qt::transparent);
    }

    QBrush fillBrush(style.fillColor);
    if (style.gradientFill) {
        QLinearGradient grad(style.gradientStartPoint * s, style.gradientEndPoint * s);
        grad.setColorAt(0.0, style.gradientStart);
        grad.setColorAt(1.0, style.gradientEnd);
        grad.setCoordinateMode(QGradient::ObjectBoundingMode);
        fillBrush = QBrush(grad);
    }

    const double strokeWidth = style.strokeWidth * s;
    QPen strokePen(style.strokeColor, strokeWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    strokePen.setJoinStyle(Qt::RoundJoin);

    auto paintRun = [&](QImage& target, const QBrush& brush, const QColor& strokeColor, double applyStroke,
                        double offsetX, double offsetY) {
        QPainter p(&target);
        p.setRenderHint(QPainter::Antialiasing);
        for (const QVector<GlyphRun>& row : runs) {
            for (const GlyphRun& g : row) {
                const double w = charWeight(frame, g.index, style.stagger);
                const double inv = 1.0 - w;
                const double charOpacity = std::clamp(100.0 - style.perCharOpacity * inv, 0.0, 100.0);
                if (charOpacity <= 0.0)
                    continue;
                QPainterPath glyph;
                glyph.addText(QPointF(0, 0), font, g.ch);
                const double cx = originX + g.x + g.advance / 2.0 + offsetX;
                const double cy = originY + offsetY;
                p.save();
                p.translate(cx + style.perCharPosition * s * inv, cy);
                p.rotate(style.perCharRotation * inv);
                p.setOpacity(charOpacity / 100.0);
                p.translate(-g.advance / 2.0, 0);
                p.fillPath(glyph, brush);
                if (applyStroke > 0.0 && strokeWidth > 0.0)
                    p.strokePath(glyph, strokePen);
                p.restore();
            }
        }
    };

    paintRun(textImg, fillBrush, style.strokeColor, 1.0, 0.0, 0.0);

    if (style.shadow) {
        const QColor shadowFill(style.shadowColor.red(), style.shadowColor.green(), style.shadowColor.blue(), 255);
        paintRun(shadowImg, shadowFill, shadowFill, 0.0, style.shadowOffset.x() * s,
            style.shadowOffset.y() * s);
        shadowImg = EffectsRaster::gaussianBlur(shadowImg, style.shadowBlur * s, 2);
        for (int y = 0; y < shadowImg.height(); ++y) {
            QRgb* row = reinterpret_cast<QRgb*>(shadowImg.scanLine(y));
            for (int x = 0; x < shadowImg.width(); ++x) {
                QRgb& px = row[x];
                const int a = qAlpha(px) * style.shadowColor.alphaF();
                px = qRgba(style.shadowColor.red(), style.shadowColor.green(), style.shadowColor.blue(),
                    qRound(static_cast<double>(a)));
            }
        }
        QImage out(imgW, imgH, QImage::Format_ARGB32_Premultiplied);
        out.fill(Qt::transparent);
        QPainter composer(&out);
        composer.drawImage(0, 0, shadowImg);
        composer.drawImage(0, 0, textImg);
        composer.end();
        return out;
    }

    return textImg;
}

QStringList TextRaster::systemFonts()
{
    return QFontDatabase::families();
}

QPainterPath ShapeRaster::buildPath(const ShapeData& shape, double frame, const LayerAnim& anim)
{
    Q_UNUSED(frame);
    Q_UNUSED(anim);
    QPainterPath path;
    const double w = shape.size.width();
    const double h = shape.size.height();

    switch (shape.kind) {
    case ShapeData::Kind::Rectangle:
        path.addRoundedRect(QRectF(-w / 2.0, -h / 2.0, w, h), shape.cornerRadius, shape.cornerRadius);
        break;
    case ShapeData::Kind::Ellipse:
        path.addEllipse(QPointF(0, 0), w / 2.0, h / 2.0);
        break;
    case ShapeData::Kind::Polygon: {
        const int n = std::max(3, shape.sides);
        for (int i = 0; i < n; ++i) {
            const double a = 2.0 * M_PI * i / n - M_PI / 2.0;
            const QPointF pt(w / 2.0 * std::cos(a), h / 2.0 * std::sin(a));
            if (i == 0)
                path.moveTo(pt);
            else
                path.lineTo(pt);
        }
        path.closeSubpath();
        break;
    }
    case ShapeData::Kind::Star: {
        const int points = std::max(3, shape.sides);
        const double inner = std::clamp(shape.innerRadius / 100.0, 0.02, 1.0);
        for (int i = 0; i < points * 2; ++i) {
            const double frac = (i % 2 == 0) ? 1.0 : inner;
            const double a = M_PI * i / points - M_PI / 2.0;
            const QPointF pt(w / 2.0 * frac * std::cos(a), h / 2.0 * frac * std::sin(a));
            if (i == 0)
                path.moveTo(pt);
            else
                path.lineTo(pt);
        }
        path.closeSubpath();
        break;
    }
    case ShapeData::Kind::Pen: {
        const QStringList tokens = shape.penPath.split(QLatin1Char(';'), Qt::SkipEmptyParts);
        bool started = false;
        QPointF prev;
        for (const QString& token : tokens) {
            const QStringList parts = token.split(QLatin1Char(','), Qt::KeepEmptyParts);
            if (parts.size() < 2)
                continue;
            bool okX = false;
            bool okY = false;
            const QPointF pt(parts.at(0).toDouble(&okX), parts.at(1).toDouble(&okY));
            if (!okX || !okY)
                continue;
            const QChar cmd = parts.size() >= 3 && !parts.at(2).isEmpty() ? parts.at(2).at(0) : QChar(u'l');
            switch (cmd.unicode()) {
            case u'm':
                path.moveTo(pt);
                started = true;
                break;
            case u'c':
                if (!started) {
                    path.moveTo(pt);
                    started = true;
                } else {
                    path.cubicTo(prev, pt, pt);
                }
                break;
            case u'q':
                if (!started) {
                    path.moveTo(pt);
                    started = true;
                } else {
                    path.quadTo(prev, pt);
                }
                break;
            default:
                if (!started) {
                    path.moveTo(pt);
                    started = true;
                } else {
                    path.lineTo(pt);
                }
                break;
            }
            prev = pt;
        }
        break;
    }
    }

    return path;
}

QPainterPath ShapeRaster::combine(const QPainterPath& a, const QPainterPath& b, ShapeData::BooleanOp op)
{
    switch (op) {
    case ShapeData::BooleanOp::Union:
        return a.united(b);
    case ShapeData::BooleanOp::Subtract:
        return a.subtracted(b);
    case ShapeData::BooleanOp::Intersect:
        return a.intersected(b);
    case ShapeData::BooleanOp::Difference:
        return a.subtracted(b).united(b.subtracted(a));
    case ShapeData::BooleanOp::None:
        break;
    }
    return a;
}

QImage ShapeRaster::render(const ShapeData& shape, double frame, const LayerAnim& anim, QSize canvas,
    double scale)
{
    const double s = std::max(0.05, scale);
    const int imgW = std::max(1, qRound(canvas.width() * s));
    const int imgH = std::max(1, qRound(canvas.height() * s));

    QImage img(imgW, imgH, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);

    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(imgW / 2.0, imgH / 2.0);
    p.scale(s, s);

    const QPainterPath path = buildPath(shape, frame, anim);

    QBrush brush(shape.fillColor);
    if (shape.fillKind == ShapeData::FillKind::LinearGradient) {
        QLinearGradient grad(shape.gradientStartPoint, shape.gradientEndPoint);
        grad.setColorAt(0.0, shape.gradientStart);
        grad.setColorAt(1.0, shape.gradientEnd);
        brush = QBrush(grad);
    } else if (shape.fillKind == ShapeData::FillKind::RadialGradient) {
        QRadialGradient grad(shape.gradientStartPoint, std::max(1.0, shape.gradientEndPoint.x()));
        grad.setColorAt(0.0, shape.gradientStart);
        grad.setColorAt(1.0, shape.gradientEnd);
        brush = QBrush(grad);
    }
    p.fillPath(path, brush);

    if (shape.stroke > 0.0) {
        QPen pen(shape.strokeColor, shape.stroke, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        p.strokePath(path, pen);
    }
    p.end();

    return img;
}

} // namespace zedit
