#pragma once

#include "Keyframe.h"

namespace zedit::easing {

double cubicBezier(double t, double x1, double y1, double x2, double y2);

struct Preset {
    const char* id;
    EasingType type;
    BezierHandles handles;
};

const QVector<Preset>& presets();
const QVector<Preset>& overshootPresets();

} // namespace zedit::easing
