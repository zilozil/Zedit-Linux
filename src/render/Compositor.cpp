#include "Compositor.h"

#include "core/Document.h"
#include "core/Expressions.h"
#include "render/EffectsRaster.h"

#include <QPainter>
#include <QtMath>

#include <algorithm>
#include <cmath>

namespace zedit {

Compositor::Compositor(Project* project)
    : m_project(project)
{
}

void Compositor::setProject(Project* project)
{
    m_project = project;
}

void Compositor::setCacheLimit(int64_t bytes)
{
    m_cache.setMaxBytes(bytes);
    m_mediaPool.setCacheLimit(bytes);
}

QSize Compositor::canvasSize(const Composition& comp, double scale) const
{
    return QSize(std::max(1, qRound(comp.width * scale)), std::max(1, qRound(comp.height * scale)));
}

double Compositor::sampleNumber(const Layer& layer, const QString& prop, double frame,
    const Composition& comp, double fallback) const
{
    const KeyframeTrack* t = layer.findProp(prop);
    if (!t)
        return fallback;
    if (t->hasExpression()) {
        const Expressions ctx = zedit::makeExpressionContext(comp, layer, frame);
        bool ok = false;
        const QVariant v = ctx.evaluate(t->expression(), &ok);
        if (ok)
            return v.toDouble();
    }
    return t->sample(frame).toDouble();
}

QPointF Compositor::samplePoint(const Layer& layer, const QString& prop, double frame,
    const Composition& comp, const QPointF& fallback) const
{
    const KeyframeTrack* t = layer.findProp(prop);
    if (!t)
        return fallback;
    if (t->hasExpression()) {
        const Expressions ctx = zedit::makeExpressionContext(comp, layer, frame);
        bool ok = false;
        const QVariant v = ctx.evaluate(t->expression(), &ok);
        if (ok && v.metaType().id() == QMetaType::QPointF)
            return v.toPointF();
        if (ok)
            return QPointF(v.toDouble(), v.toDouble());
    }
    return t->sample(frame).toPointF();
}

LayerAnim Compositor::evaluateAnim(const Layer& layer, double frame, const Composition& comp) const
{
    LayerAnim anim;
    anim.position = samplePoint(layer, QStringLiteral("position"), frame, comp,
        QPointF(comp.width / 2.0, comp.height / 2.0));
    anim.scale = sampleNumber(layer, QStringLiteral("scale"), frame, comp, 100.0);
    anim.rotation = sampleNumber(layer, QStringLiteral("rotation"), frame, comp, 0.0);
    anim.anchor = samplePoint(layer, QStringLiteral("anchor"), frame, comp, QPointF(0, 0));
    anim.opacity = sampleNumber(layer, QStringLiteral("opacity"), frame, comp, 100.0);
    anim.skew = sampleNumber(layer, QStringLiteral("skew"), frame, comp, 0.0);

    for (const EffectInstance& effect : layer.effects) {
        if (!effect.enabled || effect.defId != QLatin1String("transform"))
            continue;
        anim.position += effect.value(QStringLiteral("position"), frame).toPointF();
        anim.scale *= effect.value(QStringLiteral("scale"), frame).toDouble() / 100.0;
        anim.rotation += effect.value(QStringLiteral("rotation"), frame).toDouble();
        anim.anchor += effect.value(QStringLiteral("anchor"), frame).toPointF();
        anim.skew += effect.value(QStringLiteral("skew"), frame).toDouble();
        anim.opacity *= effect.value(QStringLiteral("opacity"), frame).toDouble() / 100.0;
    }

    anim.opacity = std::clamp(anim.opacity, 0.0, 100.0);
    anim.scale = std::max(0.0001, anim.scale);
    return anim;
}

QTransform Compositor::localTransform(const LayerAnim& anim) const
{
    QTransform t;
    t.translate(anim.position.x(), anim.position.y());
    t.rotate(anim.rotation);
    const double s = anim.scale / 100.0;
    t.scale(s, s);
    t.shear(std::tan(qDegreesToRadians(anim.skew)), 0.0);
    t.translate(-anim.anchor.x(), -anim.anchor.y());
    return t;
}

QTransform Compositor::absoluteTransform(const Composition& comp, const Layer& layer, double frame,
    double scale, int depth) const
{
    const QTransform local = localTransform(evaluateAnim(layer, frame, comp));
    if (layer.parentId == 0 || depth > 16)
        return local;
    const Layer* parent = comp.layer(layer.parentId);
    if (!parent)
        return local;
    return absoluteTransform(comp, *parent, frame, scale, depth + 1) * local;
}

QTransform Compositor::cameraTransform(const Composition& comp, double frame, double scale) const
{
    for (const Layer& layer : comp.layers) {
        if (layer.type != LayerType::Camera || !layer.isActiveAt(frame))
            continue;
        const QPointF pos = samplePoint(layer, QStringLiteral("position"), frame, comp,
            QPointF(comp.width / 2.0, comp.height / 2.0));
        const double rotation = sampleNumber(layer, QStringLiteral("rotation"), frame, comp, 0.0);
        const double zoom = std::max(1.0, sampleNumber(layer, QStringLiteral("zoom"), frame, comp, 100.0));
        QTransform t;
        t.translate(comp.width * scale / 2.0, comp.height * scale / 2.0);
        t.rotate(-rotation);
        const double z = 100.0 / zoom;
        t.scale(z, z);
        t.translate(-pos.x() * scale, -pos.y() * scale);
        return t;
    }
    return QTransform();
}

QImage Compositor::renderSource(const Layer& layer, double frame, const Composition& comp, double scale) const
{
    const QSize canvas(comp.width, comp.height);
    const double local = layer.localTime(frame);

    switch (layer.type) {
    case LayerType::Video:
    case LayerType::Image: {
        if (layer.sourcePath.isEmpty())
            return QImage();
        const double seconds = local / std::max(0.01, comp.fps);
        return m_mediaPool.frameFor(layer.sourcePath, seconds, 0);
    }
    case LayerType::Text:
        return TextRaster::render(layer.textStyle, local, evaluateAnim(layer, frame, comp), canvas, scale);
    case LayerType::Shape:
        return ShapeRaster::render(layer.shape, local, evaluateAnim(layer, frame, comp), canvas, scale);
    case LayerType::Solid: {
        QImage img(canvasSize(comp, scale), QImage::Format_ARGB32_Premultiplied);
        img.fill(layer.solidColor);
        return img;
    }
    case LayerType::PreComp: {
        if (!m_project)
            return QImage();
        const Composition* sub = m_project->composition(layer.preCompId);
        if (!sub)
            return QImage();
        const QString key = QStringLiteral("precomp:%1:%2:%3").arg(layer.preCompId).arg(local).arg(scale);
        QImage cached = m_cache.get(key);
        if (!cached.isNull())
            return cached;
        QImage rendered = renderComposition(*sub, local, scale);
        if (!rendered.isNull())
            m_cache.put(key, rendered);
        return rendered;
    }
    case LayerType::Adjustment:
    case LayerType::Camera:
    case LayerType::Audio:
        return QImage();
    }
    return QImage();
}

void Compositor::applyEffects(QImage& img, const Layer& layer, double frame, const Composition& comp,
    double scale) const
{
    if (img.isNull())
        return;
    const double timeSeconds = frame / std::max(0.01, comp.fps);
    for (const EffectInstance& effect : layer.effects) {
        if (!effect.enabled || effect.defId == QLatin1String("transform"))
            continue;
        img = EffectsRaster::apply(img, effect, frame, canvasSize(comp, scale), timeSeconds);
    }
}

QImage Compositor::drawLayerToCanvas(const Layer& layer, double frame, const Composition& comp, double scale,
    const QTransform& camera) const
{
    const QSize canvas = canvasSize(comp, scale);
    QImage source = renderSource(layer, frame, comp, scale);
    if (source.isNull())
        return QImage();
    if (source.format() != QImage::Format_ARGB32_Premultiplied)
        source = source.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    applyEffects(source, layer, frame, comp, scale);

    const LayerAnim anim = evaluateAnim(layer, frame, comp);
    QTransform xf = camera * absoluteTransform(comp, layer, frame, scale, 0);

    QImage out(canvas, QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.setTransform(xf);
    p.setOpacity(anim.opacity / 100.0);
    p.drawImage(QPointF(-source.width() / 2.0, -source.height() / 2.0), source);
    p.end();
    return out;
}

QImage Compositor::accumulateMotionBlur(const Layer& layer, double frame, const Composition& comp,
    double scale, const QTransform& camera) const
{
    const int samples = std::clamp(comp.motionBlur.samples, 2, 32);
    const double shutter = std::clamp(comp.motionBlur.shutterAngle, 1.0, 360.0) / 360.0;
    const double step = shutter / (samples - 1);
    const double start = frame - shutter / 2.0;

    QImage acc = drawLayerToCanvas(layer, start, comp, scale, camera);
    if (acc.isNull())
        return acc;

    QPainter p(&acc);
    p.setCompositionMode(QPainter::CompositionMode_Plus);
    p.setOpacity(1.0 / samples);
    for (int s = 1; s < samples; ++s) {
        QImage sample = drawLayerToCanvas(layer, start + s * step, comp, scale, camera);
        if (!sample.isNull())
            p.drawImage(0, 0, sample);
    }
    p.end();
    return acc;
}

QImage Compositor::applyMatte(const QImage& layerImg, const QImage& matteImg, MatteType type) const
{
    if (layerImg.isNull() || matteImg.isNull())
        return layerImg;

    QImage mask(matteImg.size(), QImage::Format_ARGB32_Premultiplied);
    if (type == MatteType::Alpha || type == MatteType::AlphaInverted) {
        mask = matteImg.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    } else {
        mask.fill(Qt::transparent);
        QImage src = matteImg.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        for (int y = 0; y < src.height(); ++y) {
            const QRgb* srcRow = reinterpret_cast<const QRgb*>(src.constScanLine(y));
            QRgb* dstRow = reinterpret_cast<QRgb*>(mask.scanLine(y));
            for (int x = 0; x < src.width(); ++x) {
                const QRgb px = srcRow[x];
                double luma = 0.2126 * qRed(px) + 0.7152 * qGreen(px) + 0.0722 * qBlue(px);
                luma *= qAlpha(px) / 255.0;
                if (type == MatteType::LumaInverted)
                    luma = 255.0 - luma;
                const int a = std::clamp(qRound(luma), 0, 255);
                dstRow[x] = qRgba(a, a, a, a);
            }
        }
    }

    QImage result = layerImg.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    QPainter p(&result);
    p.setCompositionMode(type == MatteType::AlphaInverted ? QPainter::CompositionMode_DestinationOut
                                                          : QPainter::CompositionMode_DestinationIn);
    p.drawImage(0, 0, mask);
    p.end();
    return result;
}

namespace {

QPainter::CompositionMode painterMode(BlendMode mode)
{
    switch (mode) {
    case BlendMode::Multiply:
        return QPainter::CompositionMode_Multiply;
    case BlendMode::Screen:
        return QPainter::CompositionMode_Screen;
    case BlendMode::Overlay:
        return QPainter::CompositionMode_Overlay;
    case BlendMode::Darken:
        return QPainter::CompositionMode_Darken;
    case BlendMode::Lighten:
        return QPainter::CompositionMode_Lighten;
    case BlendMode::ColorDodge:
        return QPainter::CompositionMode_ColorDodge;
    case BlendMode::ColorBurn:
        return QPainter::CompositionMode_ColorBurn;
    case BlendMode::HardLight:
        return QPainter::CompositionMode_HardLight;
    case BlendMode::SoftLight:
        return QPainter::CompositionMode_SoftLight;
    case BlendMode::Difference:
        return QPainter::CompositionMode_Difference;
    case BlendMode::Exclusion:
        return QPainter::CompositionMode_Exclusion;
    case BlendMode::Add:
        return QPainter::CompositionMode_Plus;
    default:
        return QPainter::CompositionMode_SourceOver;
    }
}

struct Hsl {
    float h = 0.0f;
    float s = 0.0f;
    float l = 0.0f;
};

Hsl toHsl(const QColor& c)
{
    Hsl out;
    c.getHslF(&out.h, &out.s, &out.l);
    return out;
}

QColor fromHsl(float h, float s, float l, int alpha)
{
    QColor c;
    c.setHslF(std::clamp(h, 0.0f, 1.0f), std::clamp(s, 0.0f, 1.0f), std::clamp(l, 0.0f, 1.0f));
    c.setAlpha(alpha);
    return c;
}

} // namespace

void Compositor::composite(QImage& base, const QImage& top, BlendMode mode) const
{
    if (top.isNull())
        return;

    switch (mode) {
    case BlendMode::Hue:
    case BlendMode::Saturation:
    case BlendMode::Color:
    case BlendMode::Luminosity:
        break;
    default: {
        QPainter p(&base);
        p.setCompositionMode(painterMode(mode));
        p.drawImage(0, 0, top);
        p.end();
        return;
    }
    }

    QImage src = top.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    QImage dst = base.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const int w = std::min(src.width(), dst.width());
    const int h = std::min(src.height(), dst.height());
    for (int y = 0; y < h; ++y) {
        const QRgb* sRow = reinterpret_cast<const QRgb*>(src.constScanLine(y));
        QRgb* dRow = reinterpret_cast<QRgb*>(dst.scanLine(y));
        for (int x = 0; x < w; ++x) {
            const QRgb s = sRow[x];
            QRgb d = dRow[x];
            const int sa = qAlpha(s);
            if (sa == 0)
                continue;
            const Hsl sh = toHsl(QColor(s));
            const Hsl dh = toHsl(QColor(d));
            QColor out;
            switch (mode) {
            case BlendMode::Hue:
                out = fromHsl(sh.h, dh.s, dh.l, sa);
                break;
            case BlendMode::Saturation:
                out = fromHsl(dh.h, sh.s, dh.l, sa);
                break;
            case BlendMode::Color:
                out = fromHsl(sh.h, sh.s, dh.l, sa);
                break;
            case BlendMode::Luminosity:
                out = fromHsl(dh.h, dh.s, sh.l, sa);
                break;
            default:
                break;
            }
            const double a = sa / 255.0;
            const int r = qRound(dh.l == sh.l ? out.red() : out.red() * a + qRed(d) * (1.0 - a));
            const int g = qRound(out.green() * a + qGreen(d) * (1.0 - a));
            const int b = qRound(out.blue() * a + qBlue(d) * (1.0 - a));
            const int alpha = qRound(sa + qAlpha(d) * (1.0 - a));
            dRow[x] = qRgba(std::clamp(r, 0, 255), std::clamp(g, 0, 255), std::clamp(b, 0, 255),
                std::clamp(alpha, 0, 255));
        }
    }
    base = dst;
}

QImage Compositor::layerImage(const Layer& layer, double frame, const Composition& comp, double scale,
    const QTransform& camera) const
{
    if (comp.motionBlur.enabled)
        return accumulateMotionBlur(layer, frame, comp, scale, camera);
    return drawLayerToCanvas(layer, frame, comp, scale, camera);
}

Compositor::LayerRender Compositor::renderLayerWithMatte(const Composition& comp, int index, double frame, double scale,
    const QTransform& camera) const
{
    const Layer& layer = comp.layers[index];
    LayerRender result;
    if (layer.matte == MatteType::None || index == 0) {
        result.image = layerImage(layer, frame, comp, scale, camera);
        result.valid = !result.image.isNull();
        return result;
    }
    const Layer& matteLayer = comp.layers[index - 1];
    const QImage layerImg = layerImage(layer, frame, comp, scale, camera);
    if (layerImg.isNull()) {
        result.valid = false;
        return result;
    }
    const QImage matteImg = layerImage(matteLayer, frame, comp, scale, camera);
    if (matteImg.isNull()) {
        result.image = layerImg;
        result.valid = true;
        return result;
    }
    result.image = applyMatte(layerImg, matteImg, layer.matte);
    result.valid = true;
    return result;
}

QImage Compositor::renderComposition(const Composition& comp, double frame, double scale) const
{
    const QSize canvas = canvasSize(comp, scale);
    QImage out(canvas, QImage::Format_ARGB32_Premultiplied);
    out.fill(comp.backgroundColor);

    const QTransform camera = cameraTransform(comp, frame, scale);

    QSet<int> consumedAsMatte;
    for (int i = 1; i < comp.layers.size(); ++i) {
        if (comp.layers[i].matte != MatteType::None)
            consumedAsMatte.insert(comp.layers[i - 1].id);
    }
    bool anySolo = false;
    for (const Layer& layer : comp.layers) {
        if (layer.solo && layer.isActiveAt(frame)) {
            anySolo = true;
            break;
        }
    }

    for (int i = comp.layers.size() - 1; i >= 0; --i) {
        const Layer& layer = comp.layers[i];
        if (!layer.isActiveAt(frame))
            continue;
        if (consumedAsMatte.contains(layer.id))
            continue;
        if (layer.type == LayerType::Audio || layer.type == LayerType::Camera)
            continue;
        if (anySolo && !layer.solo)
            continue;
        if (layer.type == LayerType::Adjustment) {
            applyEffects(out, layer, frame, comp, scale);
            continue;
        }
        const LayerRender rendered = renderLayerWithMatte(comp, i, frame, scale, camera);
        if (!rendered.valid)
            continue;
        composite(out, rendered.image, layer.blend);
    }

    return out;
}

QImage Compositor::renderFrame(const QString& compId, double frame, double scale)
{
    if (!m_project)
        return QImage();
    const Composition* comp = m_project->composition(compId);
    if (!comp)
        return QImage();
    return renderComposition(*comp, frame, scale);
}

} // namespace zedit
