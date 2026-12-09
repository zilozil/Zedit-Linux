#include "Keyframe.h"

#include "Easing.h"
#include "Serialization.h"

namespace zedit {

const char* easingToString(EasingType type)
{
    switch (type) {
    case EasingType::Linear: return "linear";
    case EasingType::EaseIn: return "ease-in";
    case EasingType::EaseOut: return "ease-out";
    case EasingType::EaseInOut: return "ease-in-out";
    case EasingType::Hold: return "hold";
    case EasingType::CustomBezier: return "bezier";
    }
    return "linear";
}

EasingType easingFromString(const QString& name)
{
    if (name == QLatin1String("linear")) return EasingType::Linear;
    if (name == QLatin1String("ease-in")) return EasingType::EaseIn;
    if (name == QLatin1String("ease-out")) return EasingType::EaseOut;
    if (name == QLatin1String("hold")) return EasingType::Hold;
    if (name == QLatin1String("bezier")) return EasingType::CustomBezier;
    return EasingType::EaseInOut;
}

const char* easingToUiName(EasingType type)
{
    switch (type) {
    case EasingType::Linear: return "Linear";
    case EasingType::EaseIn: return "Ease In";
    case EasingType::EaseOut: return "Ease Out";
    case EasingType::EaseInOut: return "Ease In Out";
    case EasingType::Hold: return "Hold";
    case EasingType::CustomBezier: return "Custom Bezier";
    }
    return "Linear";
}

QColor interpolateColor(const QColor& a, const QColor& b, double t)
{
    return QColor::fromRgbF(
        a.redF() + (b.redF() - a.redF()) * t,
        a.greenF() + (b.greenF() - a.greenF()) * t,
        a.blueF() + (b.blueF() - a.blueF()) * t,
        a.alphaF() + (b.alphaF() - a.alphaF()) * t);
}

QVariant interpolateVariant(const QVariant& a, const QVariant& b, double t, KeyframeTrack::Interp interp)
{
    if (interp == KeyframeTrack::Interp::Color) {
        QColor ca = a.value<QColor>().isValid() ? a.value<QColor>() : QColor(Qt::white);
        QColor cb = b.value<QColor>().isValid() ? b.value<QColor>() : QColor(Qt::white);
        return interpolateColor(ca, cb, t);
    }
    if (interp == KeyframeTrack::Interp::Point) {
        QPointF pa = a.toPointF();
        QPointF pb = b.toPointF();
        return pa + (pb - pa) * t;
    }
    if (interp == KeyframeTrack::Interp::Bool)
        return t < 0.5 ? a.toBool() : b.toBool();
    if (interp == KeyframeTrack::Interp::String)
        return t < 0.5 ? a.toString() : b.toString();
    double da = a.toDouble();
    double db = b.toDouble();
    return da + (db - da) * t;
}

QVariant KeyframeTrack::sample(double frame) const
{
    if (m_keys.empty())
        return m_staticValue;
    if (m_keys.size() == 1 || frame <= m_keys.first().frame) {
        return m_keys.first().value;
    }
    if (frame >= m_keys.last().frame)
        return m_keys.last().value;

    auto it = std::upper_bound(m_keys.begin(), m_keys.end(), frame,
        [](double f, const Keyframe& k) { return f < k.frame; });
    const Keyframe& next = *it;
    const Keyframe& prev = *(it - 1);

    if (prev.easing == EasingType::Hold)
        return prev.value;

    double span = next.frame - prev.frame;
    if (span <= 0.0)
        return next.value;
    double rawT = (frame - prev.frame) / span;
    double t = easeValue(rawT, prev.easing, prev.handles);
    return interpolateVariant(prev.value, next.value, t, m_interp);
}

QJsonObject KeyframeTrack::toJson() const
{
    QJsonObject obj;
    obj.insert(QStringLiteral("static"), Serialization::variantToJson(m_staticValue));
    if (m_interp == Interp::Color) obj.insert("interp", "color");
    else if (m_interp == Interp::Point) obj.insert("interp", "point");
    else if (m_interp == Interp::Bool) obj.insert("interp", "bool");
    else if (m_interp == Interp::String) obj.insert("interp", "string");
    QJsonArray keys;
    for (const Keyframe& k : m_keys) {
        QJsonObject ko;
        ko.insert("frame", k.frame);
        ko.insert("value", Serialization::variantToJson(k.value));
        ko.insert("easing", easingToString(k.easing));
        if (k.easing == EasingType::CustomBezier) {
            ko.insert("hOut", QJsonArray{k.handles.outControl.x(), k.handles.outControl.y()});
            ko.insert("hIn", QJsonArray{k.handles.inControl.x(), k.handles.inControl.y()});
        }
        keys.append(ko);
    }
    obj.insert("keys", keys);
    if (!m_expression.isEmpty())
        obj.insert(QStringLiteral("expression"), m_expression);
    return obj;
}

KeyframeTrack KeyframeTrack::fromJson(const QJsonObject& obj)
{
    KeyframeTrack track;
    track.m_staticValue = Serialization::variantFromJson(obj.value("static"));
    track.m_expression = obj.value("expression").toString();
    const QString interp = obj.value("interp").toString();
    if (interp == QLatin1String("color")) track.m_interp = Interp::Color;
    else if (interp == QLatin1String("point")) track.m_interp = Interp::Point;
    else if (interp == QLatin1String("bool")) track.m_interp = Interp::Bool;
    else if (interp == QLatin1String("string")) track.m_interp = Interp::String;

    const auto keys = obj.value("keys").toArray();
    for (const auto& v : keys) {
        const QJsonObject ko = v.toObject();
        Keyframe k;
        k.frame = ko.value("frame").toDouble();
        k.value = Serialization::variantFromJson(ko.value("value"));
        k.easing = easingFromString(ko.value("easing").toString());
        const auto hOut = ko.value("hOut").toArray();
        const auto hIn = ko.value("hIn").toArray();
        if (hOut.size() == 2) k.handles.outControl = {hOut.at(0).toDouble(), hOut.at(1).toDouble()};
        if (hIn.size() == 2) k.handles.inControl = {hIn.at(0).toDouble(), hIn.at(1).toDouble()};
        track.m_keys.append(std::move(k));
    }
    std::stable_sort(track.m_keys.begin(), track.m_keys.end(),
        [](const Keyframe& a, const Keyframe& b) { return a.frame < b.frame; });
    return track;
}

} // namespace zedit
