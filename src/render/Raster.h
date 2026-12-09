#pragma once

#include "core/Model.h"

#include <QImage>
#include <QPainterPath>
#include <QSize>
#include <QStringList>

namespace zedit {

struct LayerAnim {
    double scale = 100.0;
    double rotation = 0.0;
    QPointF position;
    QPointF anchor;
    double opacity = 100.0;
    double skew = 0.0;

    bool operator==(const LayerAnim&) const = default;
};

class TextRaster {
public:
    static QImage render(const TextStyleData& style, double frame, const LayerAnim& anim, QSize canvas,
        double scale = 1.0);
    static QStringList systemFonts();
};

class ShapeRaster {
public:
    static QPainterPath buildPath(const ShapeData& shape, double frame, const LayerAnim& anim);
    static QPainterPath combine(const QPainterPath& a, const QPainterPath& b, ShapeData::BooleanOp op);
    static QImage render(const ShapeData& shape, double frame, const LayerAnim& anim, QSize canvas,
        double scale = 1.0);
};

} // namespace zedit
