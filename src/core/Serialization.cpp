#include "Serialization.h"

#include <QHash>

namespace zedit {

QJsonValue Serialization::variantToJson(const QVariant& v)
{
    if (!v.isValid()) return QJsonValue::Null;
    switch (v.metaType().id()) {
    case QMetaType::Bool: return v.toBool();
    case QMetaType::Int: return v.toInt();
    case QMetaType::Double: return v.toDouble();
    case QMetaType::QString: return v.toString();
    case QMetaType::QColor: return colorToJson(v.value<QColor>());
    case QMetaType::QPointF: return pointToJson(v.toPointF());
    case QMetaType::QPoint: return pointToJson(QPointF(v.toPoint()));
    default: return v.toString();
    }
}

QVariant Serialization::variantFromJson(const QJsonValue& v)
{
    if (v.isNull() || v.isUndefined()) return {};
    if (v.isBool()) return v.toBool();
    if (v.isDouble()) return v.toDouble();
    if (v.isString()) {
        const QString s = v.toString();
        if (s.startsWith(u'#')) {
            QColor c(s);
            if (c.isValid()) return c;
        }
        return s;
    }
    if (v.isArray()) {
        const auto arr = v.toArray();
        if (arr.size() >= 2) return QPointF(arr.at(0).toDouble(), arr.at(1).toDouble());
    }
    if (v.isObject()) {
        const QJsonObject o = v.toObject();
        if (o.contains(QStringLiteral("color"))) return colorFromJson(o.value("color"));
        if (o.contains(QStringLiteral("x")) && o.contains(QStringLiteral("y")))
            return QPointF(o.value("x").toDouble(), o.value("y").toDouble());
    }
    return {};
}

QJsonValue Serialization::colorToJson(const QColor& c)
{
    return QStringLiteral("#%1%2%3%4")
        .arg(c.red(), 2, 16, QChar('0'))
        .arg(c.green(), 2, 16, QChar('0'))
        .arg(c.blue(), 2, 16, QChar('0'))
        .arg(c.alpha(), 2, 16, QChar('0'));
}

QColor Serialization::colorFromJson(const QJsonValue& v, const QColor& fallback)
{
    if (v.isArray()) {
        const auto arr = v.toArray();
        if (arr.size() >= 3)
            return QColor::fromRgbF(arr.at(0).toDouble(), arr.at(1).toDouble(),
                arr.at(2).toDouble(), arr.size() > 3 ? arr.at(3).toDouble() : 1.0);
        return fallback;
    }
    QColor c(v.toString());
    return c.isValid() ? c : fallback;
}

QJsonValue Serialization::pointToJson(const QPointF& p)
{
    return QJsonArray{p.x(), p.y()};
}

QPointF Serialization::pointFromJson(const QJsonValue& v, const QPointF& fallback)
{
    if (v.isArray()) {
        const auto arr = v.toArray();
        if (arr.size() >= 2) return {arr.at(0).toDouble(), arr.at(1).toDouble()};
        return fallback;
    }
    const QJsonObject o = v.toObject();
    if (o.contains("x") && o.contains("y"))
        return {o.value("x").toDouble(), o.value("y").toDouble()};
    return fallback;
}

QJsonValue Serialization::sizeToJson(const QSizeF& s)
{
    return QJsonArray{s.width(), s.height()};
}

QSizeF Serialization::sizeFromJson(const QJsonValue& v, const QSizeF& fallback)
{
    if (v.isArray()) {
        const auto arr = v.toArray();
        if (arr.size() >= 2) return {arr.at(0).toDouble(), arr.at(1).toDouble()};
        return fallback;
    }
    return fallback;
}

const char* blendModeToString(BlendMode mode)
{
    switch (mode) {
    case BlendMode::Normal: return "normal";
    case BlendMode::Multiply: return "multiply";
    case BlendMode::Screen: return "screen";
    case BlendMode::Overlay: return "overlay";
    case BlendMode::Darken: return "darken";
    case BlendMode::Lighten: return "lighten";
    case BlendMode::ColorDodge: return "color-dodge";
    case BlendMode::ColorBurn: return "color-burn";
    case BlendMode::HardLight: return "hard-light";
    case BlendMode::SoftLight: return "soft-light";
    case BlendMode::Difference: return "difference";
    case BlendMode::Exclusion: return "exclusion";
    case BlendMode::Hue: return "hue";
    case BlendMode::Saturation: return "saturation";
    case BlendMode::Color: return "color";
    case BlendMode::Luminosity: return "luminosity";
    case BlendMode::Add: return "add";
    }
    return "normal";
}

BlendMode blendModeFromString(const QString& name)
{
    static const QHash<QString, BlendMode> map = {
        {QStringLiteral("normal"), BlendMode::Normal},
        {QStringLiteral("multiply"), BlendMode::Multiply},
        {QStringLiteral("screen"), BlendMode::Screen},
        {QStringLiteral("overlay"), BlendMode::Overlay},
        {QStringLiteral("darken"), BlendMode::Darken},
        {QStringLiteral("lighten"), BlendMode::Lighten},
        {QStringLiteral("color-dodge"), BlendMode::ColorDodge},
        {QStringLiteral("color-burn"), BlendMode::ColorBurn},
        {QStringLiteral("hard-light"), BlendMode::HardLight},
        {QStringLiteral("soft-light"), BlendMode::SoftLight},
        {QStringLiteral("difference"), BlendMode::Difference},
        {QStringLiteral("exclusion"), BlendMode::Exclusion},
        {QStringLiteral("hue"), BlendMode::Hue},
        {QStringLiteral("saturation"), BlendMode::Saturation},
        {QStringLiteral("color"), BlendMode::Color},
        {QStringLiteral("luminosity"), BlendMode::Luminosity},
        {QStringLiteral("add"), BlendMode::Add},
    };
    return map.value(name, BlendMode::Normal);
}

const char* matteTypeToString(MatteType type)
{
    switch (type) {
    case MatteType::None: return "none";
    case MatteType::Alpha: return "alpha";
    case MatteType::AlphaInverted: return "alpha-inverted";
    case MatteType::Luma: return "luma";
    case MatteType::LumaInverted: return "luma-inverted";
    }
    return "none";
}

MatteType matteTypeFromString(const QString& name)
{
    if (name == QLatin1String("alpha")) return MatteType::Alpha;
    if (name == QLatin1String("alpha-inverted")) return MatteType::AlphaInverted;
    if (name == QLatin1String("luma")) return MatteType::Luma;
    if (name == QLatin1String("luma-inverted")) return MatteType::LumaInverted;
    return MatteType::None;
}

} // namespace zedit
