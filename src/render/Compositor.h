#pragma once

#include "core/Model.h"
#include "render/FrameCache.h"
#include "render/MediaPool.h"
#include "render/Raster.h"

#include <QImage>
#include <QTransform>

#include <cstdint>

namespace zedit {

class Compositor {
public:
    explicit Compositor(Project* project = nullptr);

    void setProject(Project* project);
    void setCacheLimit(int64_t bytes);

    QImage renderComposition(const Composition& comp, double frame, double scale = 1.0) const;
    QImage renderFrame(const QString& compId, double frame, double scale = 1.0);

    MediaPool& mediaPool() { return m_mediaPool; }

private:
    struct LayerRender {
        QImage image;
        bool valid = false;
    };

    QSize canvasSize(const Composition& comp, double scale) const;
    LayerAnim evaluateAnim(const Layer& layer, double frame, const Composition& comp) const;
    double sampleNumber(const Layer& layer, const QString& prop, double frame, const Composition& comp,
        double fallback) const;
    QPointF samplePoint(const Layer& layer, const QString& prop, double frame, const Composition& comp,
        const QPointF& fallback) const;
    QTransform localTransform(const LayerAnim& anim) const;
    QTransform absoluteTransform(const Composition& comp, const Layer& layer, double frame, double scale,
        int depth) const;
    QTransform cameraTransform(const Composition& comp, double frame, double scale) const;
    QImage renderSource(const Layer& layer, double frame, const Composition& comp, double scale) const;
    void applyEffects(QImage& img, const Layer& layer, double frame, const Composition& comp, double scale) const;
    QImage drawLayerToCanvas(const Layer& layer, double frame, const Composition& comp, double scale,
        const QTransform& camera) const;
    QImage layerImage(const Layer& layer, double frame, const Composition& comp, double scale,
        const QTransform& camera) const;
    LayerRender renderLayerWithMatte(const Composition& comp, int index, double frame, double scale,
        const QTransform& camera) const;
    QImage accumulateMotionBlur(const Layer& layer, double frame, const Composition& comp, double scale,
        const QTransform& camera) const;
    QImage applyMatte(const QImage& layerImg, const QImage& matteImg, MatteType type) const;
    void composite(QImage& base, const QImage& top, BlendMode mode) const;

    Project* m_project = nullptr;
    mutable MediaPool m_mediaPool;
    mutable FrameCache m_cache;
};

} // namespace zedit
