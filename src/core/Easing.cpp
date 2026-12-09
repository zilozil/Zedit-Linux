#include "Easing.h"

#include <cmath>

namespace zedit::easing {

double cubicBezier(double t, double x1, double y1, double x2, double y2)
{
    auto bez = [](double s, double p0, double p1, double p2, double p3) {
        const double u = 1.0 - s;
        return u * u * u * p0 + 3.0 * u * u * s * p1 + 3.0 * u * s * s * p2 + s * s * s * p3;
    };
    if (t <= 0.0) return 0.0;
    if (t >= 1.0) return 1.0;
    double lo = 0.0, hi = 1.0, s = t;
    for (int i = 0; i < 32; ++i) {
        const double x = bez(s, 0.0, x1, x2, 1.0);
        if (std::abs(x - t) < 1e-9) break;
        if (x < t) lo = s;
        else hi = s;
        s = (lo + hi) / 2.0;
    }
    return bez(s, 0.0, y1, y2, 1.0);
}

double easeValueImpl(double t, EasingType type, const BezierHandles& h)
{
    switch (type) {
    case EasingType::Linear: return t;
    case EasingType::EaseIn: return cubicBezier(t, 0.42, 0.0, 1.0, 1.0);
    case EasingType::EaseOut: return cubicBezier(t, 0.0, 0.0, 0.58, 1.0);
    case EasingType::EaseInOut: return cubicBezier(t, 0.42, 0.0, 0.58, 1.0);
    case EasingType::Hold: return 0.0;
    case EasingType::CustomBezier:
        return cubicBezier(t, h.outControl.x(), h.outControl.y(), h.inControl.x(), h.inControl.y());
    }
    return t;
}

const QVector<Preset>& presets()
{
    static const QVector<Preset> p = {
        {"linear", EasingType::Linear, {}},
        {"ease-in", EasingType::EaseIn, {}},
        {"ease-out", EasingType::EaseOut, {}},
        {"ease-in-out", EasingType::EaseInOut, {}},
        {"hold", EasingType::Hold, {}},
        {"smooth-snap", EasingType::CustomBezier, {{0.2, 0.9}, {0.1, 1.0}}},
    };
    return p;
}

const QVector<Preset>& overshootPresets()
{
    static const QVector<Preset> p = {
        {"overshoot", EasingType::CustomBezier, {{0.175, 0.885}, {0.55, 1.1}}},
        {"bounce-out", EasingType::CustomBezier, {{0.6, -0.28}, {0.735, 0.045}}},
        {"elastic-out", EasingType::CustomBezier, {{0.19, 1.22}, {0.22, 1.0}}},
        {"back-in", EasingType::CustomBezier, {{0.6, -0.56}, {0.8, -0.2}}},
    };
    return p;
}

} // namespace zedit::easing

namespace zedit {

double easeValue(double t, EasingType type, const BezierHandles& handles)
{
    return easing::easeValueImpl(t, type, handles);
}

} // namespace zedit
