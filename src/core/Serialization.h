#pragma once

#include <QColor>
#include <QJsonArray>
#include <QJsonObject>
#include <QPointF>
#include <QSizeF>
#include <QString>
#include <QVariant>

namespace zedit {

class Serialization {
public:
    static QJsonValue variantToJson(const QVariant& v);
    static QVariant variantFromJson(const QJsonValue& v);

    static QJsonValue colorToJson(const QColor& c);
    static QColor colorFromJson(const QJsonValue& v, const QColor& fallback = Qt::white);

    static QJsonValue pointToJson(const QPointF& p);
    static QPointF pointFromJson(const QJsonValue& v, const QPointF& fallback = {});

    static QJsonValue sizeToJson(const QSizeF& s);
    static QSizeF sizeFromJson(const QJsonValue& v, const QSizeF& fallback = {});
};

enum class BlendMode {
    Normal,
    Multiply,
    Screen,
    Overlay,
    Darken,
    Lighten,
    ColorDodge,
    ColorBurn,
    HardLight,
    SoftLight,
    Difference,
    Exclusion,
    Hue,
    Saturation,
    Color,
    Luminosity,
    Add,
};

extern const char* blendModeToString(BlendMode mode);
extern BlendMode blendModeFromString(const QString& name);

enum class MatteType { None, Alpha, AlphaInverted, Luma, LumaInverted };
extern const char* matteTypeToString(MatteType type);
extern MatteType matteTypeFromString(const QString& name);

} // namespace zedit
