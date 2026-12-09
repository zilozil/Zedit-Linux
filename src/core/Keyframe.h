#pragma once

#include <QColor>
#include <QJsonObject>
#include <QPointF>
#include <QString>
#include <QVariant>
#include <QVector>

#include <algorithm>

namespace zedit {

enum class EasingType {
    Linear,
    EaseIn,
    EaseOut,
    EaseInOut,
    Hold,
    CustomBezier,
};

struct BezierHandles {
    QPointF outControl{0.333333, 0.333333};
    QPointF inControl{0.666667, 0.666667};

    bool operator==(const BezierHandles&) const = default;
};

Q_NAMESPACE
extern const char* easingToString(EasingType type);
extern EasingType easingFromString(const QString& name);
extern const char* easingToUiName(EasingType type);

double easeValue(double t, EasingType type, const BezierHandles& handles);

struct Keyframe {
    double frame = 0.0;
    QVariant value;
    EasingType easing = EasingType::EaseInOut;
    BezierHandles handles;

    bool operator==(const Keyframe&) const = default;
};

class KeyframeTrack {
public:
    enum class Interp { Double, Color, Point, Bool, String };

    KeyframeTrack() = default;
    explicit KeyframeTrack(QVariant staticValue, Interp interp = Interp::Double)
        : m_staticValue(std::move(staticValue)), m_interp(interp) {}

    bool isEmpty() const { return m_keys.empty() && !m_staticValue.isValid() && m_expression.isEmpty(); }
    bool isAnimated() const { return !m_keys.empty(); }
    const QString& expression() const { return m_expression; }
    void setExpression(const QString& expr) { m_expression = expr; }
    bool hasExpression() const { return !m_expression.isEmpty(); }
    const QVector<Keyframe>& keyframes() const { return m_keys; }
    QVariant staticValue() const { return m_staticValue; }
    void setStaticValue(QVariant v) { m_staticValue = std::move(v); }
    Interp interp() const { return m_interp; }
    void setInterp(Interp i) { m_interp = i; }

    void setStatic(const QVariant& v) {
        m_keys.clear();
        m_staticValue = v;
    }

    void insertKey(double frame, QVariant value) {
        auto it = std::lower_bound(m_keys.begin(), m_keys.end(), frame,
            [](const Keyframe& k, double f) { return k.frame < f; });
        if (it != m_keys.end() && qFuzzyCompare(it->frame, frame)) {
            it->value = std::move(value);
            return;
        }
        Keyframe k;
        k.frame = frame;
        k.value = std::move(value);
        m_keys.insert(it, std::move(k));
    }

    bool removeKey(double frame) {
        auto it = std::lower_bound(m_keys.begin(), m_keys.end(), frame,
            [](const Keyframe& k, double f) { return k.frame < f; });
        if (it != m_keys.end() && qFuzzyCompare(it->frame, frame)) {
            if (m_keys.size() == 1)
                m_staticValue = it->value;
            m_keys.erase(it);
            return true;
        }
        return false;
    }

    bool hasKey(double frame) const {
        auto it = std::lower_bound(m_keys.begin(), m_keys.end(), frame,
            [](const Keyframe& k, double f) { return k.frame < f; });
        return it != m_keys.end() && qFuzzyCompare(it->frame, frame);
    }

    void setEasing(double frame, EasingType type, const BezierHandles& handles = {}) {
        auto it = std::lower_bound(m_keys.begin(), m_keys.end(), frame,
            [](const Keyframe& k, double f) { return k.frame < f; });
        if (it != m_keys.end() && qFuzzyCompare(it->frame, frame)) {
            it->easing = type;
            it->handles = handles;
        }
    }

    void clear() { m_keys.clear(); }

    QVariant sample(double frame) const;

    QJsonObject toJson() const;
    static KeyframeTrack fromJson(const QJsonObject& obj);

    bool operator==(const KeyframeTrack&) const = default;

private:
    QVector<Keyframe> m_keys;
    QVariant m_staticValue;
    Interp m_interp = Interp::Double;
    QString m_expression;
};

QColor interpolateColor(const QColor& a, const QColor& b, double t);
QVariant interpolateVariant(const QVariant& a, const QVariant& b, double t, KeyframeTrack::Interp interp);

} // namespace zedit
