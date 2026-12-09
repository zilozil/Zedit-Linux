#include "AppController.h"

#include "FrameProvider.h"
#include "core/Effect.h"
#include "core/Model.h"
#include "core/Serialization.h"
#include "media/AudioMixer.h"
#include "media/Decoder.h"
#include "media/Encoder.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMetaObject>
#include <QUrl>

#include <algorithm>

namespace zedit {

namespace {

QVariantMap defaultShortcuts()
{
    QVariantMap map;
    map.insert(QStringLiteral("playPause"), QStringLiteral("Space"));
    map.insert(QStringLiteral("nextFrame"), QStringLiteral("Right"));
    map.insert(QStringLiteral("prevFrame"), QStringLiteral("Left"));
    map.insert(QStringLiteral("split"), QStringLiteral("Ctrl+Shift+S"));
    map.insert(QStringLiteral("duplicate"), QStringLiteral("Ctrl+D"));
    map.insert(QStringLiteral("deleteSelection"), QStringLiteral("Del"));
    map.insert(QStringLiteral("undo"), QStringLiteral("Ctrl+Z"));
    map.insert(QStringLiteral("redo"), QStringLiteral("Ctrl+Shift+Z"));
    map.insert(QStringLiteral("save"), QStringLiteral("Ctrl+S"));
    map.insert(QStringLiteral("open"), QStringLiteral("Ctrl+O"));
    map.insert(QStringLiteral("newProject"), QStringLiteral("Ctrl+N"));
    map.insert(QStringLiteral("addMarker"), QStringLiteral("M"));
    map.insert(QStringLiteral("zoomIn"), QStringLiteral("+"));
    map.insert(QStringLiteral("zoomOut"), QStringLiteral("-"));
    map.insert(QStringLiteral("fitFrame"), QStringLiteral("Shift+Z"));
    map.insert(QStringLiteral("toggleGrid"), QStringLiteral("Ctrl+G"));
    map.insert(QStringLiteral("toggleSafeArea"), QStringLiteral("Ctrl+Shift+G"));
    map.insert(QStringLiteral("toggleOnionSkin"), QStringLiteral("Ctrl+Shift+O"));
    return map;
}

QColor colorFromVariant(const QVariant& v, const QColor& fallback)
{
    if (v.metaType().id() == QMetaType::QColor)
        return v.value<QColor>();
    const QString s = v.toString();
    if (!s.isEmpty())
        return QColor(s);
    return fallback;
}

QVariantMap trackToMap(const KeyframeTrack& track, double frame)
{
    QVariantMap m;
    m.insert(QStringLiteral("animated"), track.isAnimated());
    m.insert(QStringLiteral("expression"), track.expression());
    const QVariant v = track.sample(frame);
    if (v.metaType().id() == QMetaType::QPointF) {
        const QPointF p = v.toPointF();
        m.insert(QStringLiteral("x"), p.x());
        m.insert(QStringLiteral("y"), p.y());
        m.insert(QStringLiteral("value"), p);
    } else {
        m.insert(QStringLiteral("value"), v);
    }
    m.insert(QStringLiteral("hasKey"), track.hasKey(frame));
    QVariantList keys;
    for (const Keyframe& k : track.keyframes()) {
        QVariantMap km;
        km.insert(QStringLiteral("frame"), k.frame);
        if (k.value.metaType().id() == QMetaType::QPointF) {
            const QPointF p = k.value.toPointF();
            km.insert(QStringLiteral("x"), p.x());
            km.insert(QStringLiteral("y"), p.y());
        } else {
            km.insert(QStringLiteral("value"), k.value);
        }
        km.insert(QStringLiteral("easing"), QString::fromLatin1(easingToString(k.easing)));
        keys.append(km);
    }
    m.insert(QStringLiteral("keys"), keys);
    return m;
}

} // namespace

FrameWorker::FrameWorker(QObject* parent)
    : QObject(parent)
{
}

void FrameWorker::render(zedit::Project project, const QString& compId, double frame, double scale, int requestId)
{
    Compositor compositor(&project);
    const Composition* comp = project.composition(compId);
    if (!comp)
        return;
    const QImage img = compositor.renderComposition(*comp, frame, scale);
    emit rendered(img, requestId, frame);
}

AppController::AppController(QObject* parent)
    : QObject(parent)
    , m_settings(QSettings::UserScope, QStringLiteral("zedit"), QStringLiteral("zedit"))
{
    EffectRegistry::instance();
    qRegisterMetaType<zedit::Project>("zedit::Project");

    m_provider = new FrameProvider();
    m_worker = new FrameWorker();
    m_worker->moveToThread(&m_frameThread);
    connect(&m_frameThread, &QThread::finished, m_worker, &QObject::deleteLater);
    connect(m_worker, &FrameWorker::rendered, this, &AppController::onFrameRendered);
    m_frameThread.start();

    Composition comp;
    comp.id = QStringLiteral("main");
    comp.name = QStringLiteral("Main Composition");
    m_document.project().addComposition(comp);
    m_document.project().mainCompositionId = QStringLiteral("main");
    m_compId = QStringLiteral("main");

    m_playTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_playTimer, &QTimer::timeout, this, [this]() {
        const Composition* comp = m_document.project().composition(m_compId);
        if (!comp)
            return;
        double next = m_frame + 1.0;
        if (next >= comp->duration)
            next = 0.0;
        setCurrentFrame(next);
        requestFrameInternal();
    });

    loadShortcuts();
    setupAutosave();
    connectDocument();
}

AppController::~AppController()
{
    m_frameThread.quit();
    m_frameThread.wait(5000);
}

void AppController::connectDocument()
{
    connect(&m_document, &Document::projectChanged, this, [this]() {
        emit projectChanged();
        emitTimelineChanged();
        requestFrameInternal();
    });
    connect(&m_document, &Document::compositionChanged, this, [this](const QString&) {
        emitTimelineChanged();
        requestFrameInternal();
    });
    connect(&m_document, &Document::dirtyChanged, this, &AppController::dirtyChanged);
}

void AppController::setupAutosave()
{
    const int seconds = m_settings.value(QStringLiteral("autosaveSeconds"), 60).toInt();
    m_autosaveTimer.setInterval(std::max(10, seconds) * 1000);
    connect(&m_autosaveTimer, &QTimer::timeout, this, [this]() {
        if (m_document.dirty())
            m_document.saveAutosave();
    });
    m_autosaveTimer.start();
}

bool AppController::dirty() const
{
    return m_document.dirty();
}

QString AppController::projectName() const
{
    return m_document.name();
}

void AppController::setProjectName(const QString& name)
{
    m_document.setName(name);
}

void AppController::setCurrentFrame(double frame)
{
    const Composition* comp = m_document.project().composition(m_compId);
    const double clamped = comp ? std::clamp(frame, 0.0, std::max(0.0, comp->duration)) : std::max(0.0, frame);
    if (qFuzzyCompare(clamped, m_frame))
        return;
    m_frame = clamped;
    emit currentFrameChanged();
}

void AppController::setCurrentCompId(const QString& id)
{
    if (!m_document.project().composition(id) || m_compId == id)
        return;
    m_compId = id;
    m_frame = 0.0;
    emit currentCompChanged();
    emit currentFrameChanged();
    requestFrameInternal();
}

void AppController::setPreviewScale(double s)
{
    if (qFuzzyCompare(s, m_previewScale))
        return;
    m_previewScale = std::clamp(s, 0.1, 4.0);
    emit previewScaleChanged();
    requestFrameInternal();
}

void AppController::setGridVisible(bool v)
{
    if (m_grid == v)
        return;
    m_grid = v;
    emit overlaysChanged();
}

void AppController::setSafeAreaVisible(bool v)
{
    if (m_safeArea == v)
        return;
    m_safeArea = v;
    emit overlaysChanged();
}

void AppController::setSymmetryVisible(bool v)
{
    if (m_symmetry == v)
        return;
    m_symmetry = v;
    emit overlaysChanged();
}

void AppController::setOnionSkin(bool v)
{
    if (m_onion == v)
        return;
    m_onion = v;
    emit overlaysChanged();
}

QString AppController::theme() const
{
    return m_settings.value(QStringLiteral("theme"), QStringLiteral("dark")).toString();
}

void AppController::setTheme(const QString& theme)
{
    if (theme == this->theme())
        return;
    m_settings.setValue(QStringLiteral("theme"), theme);
    emit themeChanged();
}

bool AppController::newProject(const QString& name, int width, int height, double fps, double duration)
{
    m_document.undoStack().clear();
    m_document.project() = Project();
    m_document.setName(name.isEmpty() ? QStringLiteral("Untitled Project") : name);

    Composition comp;
    comp.name = QStringLiteral("Main Composition");
    comp.width = width;
    comp.height = height;
    comp.fps = fps;
    comp.duration = duration;
    const QString id = m_document.project().addComposition(comp);
    m_document.project().mainCompositionId = id;
    m_compId = id;
    m_frame = 0.0;
    emit projectChanged();
    emit currentCompChanged();
    emit currentFrameChanged();
    requestFrameInternal();
    return true;
}

bool AppController::openProject(const QString& path)
{
    QString error;
    if (!m_document.load(path, &error)) {
        qWarning() << "Failed to open project:" << error;
        return false;
    }
    m_compId = m_document.mainCompositionId();
    if (m_compId.isEmpty() && !m_document.project().compositions.isEmpty())
        m_compId = m_document.project().compositions.first().id;
    m_frame = 0.0;
    emit projectChanged();
    emit currentCompChanged();
    emit currentFrameChanged();
    requestFrameInternal();
    return true;
}

bool AppController::saveProjectAs(const QString& path)
{
    QString error;
    const bool ok = m_document.save(path, &error);
    if (!ok)
        qWarning() << "Failed to save project:" << error;
    return ok;
}

bool AppController::saveProject()
{
    if (m_document.project().savePath.isEmpty())
        return false;
    return saveProjectAs(m_document.project().savePath);
}

QString AppController::projectPath() const
{
    return m_document.project().savePath;
}

void AppController::undo()
{
    m_document.undoStack().undo();
    emitTimelineChanged();
    requestFrameInternal();
}

void AppController::redo()
{
    m_document.undoStack().redo();
    emitTimelineChanged();
    requestFrameInternal();
}

QVariantList AppController::compositions()
{
    QVariantList out;
    for (const Composition& c : m_document.project().compositions) {
        QVariantMap m;
        m.insert(QStringLiteral("id"), c.id);
        m.insert(QStringLiteral("name"), c.name);
        m.insert(QStringLiteral("width"), c.width);
        m.insert(QStringLiteral("height"), c.height);
        m.insert(QStringLiteral("fps"), c.fps);
        m.insert(QStringLiteral("duration"), c.duration);
        out.append(m);
    }
    return out;
}

QString AppController::addComposition(const QString& name, int width, int height, double fps, double duration)
{
    Composition comp;
    comp.name = name;
    comp.width = width;
    comp.height = height;
    comp.fps = fps;
    comp.duration = duration;
    return m_document.addComposition(comp);
}

QVariantMap AppController::compositionInfo(const QString& compId)
{
    const Composition* comp = m_document.project().composition(compId);
    if (!comp)
        return {};
    QVariantMap m;
    m.insert(QStringLiteral("id"), comp->id);
    m.insert(QStringLiteral("name"), comp->name);
    m.insert(QStringLiteral("width"), comp->width);
    m.insert(QStringLiteral("height"), comp->height);
    m.insert(QStringLiteral("fps"), comp->fps);
    m.insert(QStringLiteral("duration"), comp->duration);
    m.insert(QStringLiteral("motionBlur"), comp->motionBlur.enabled);
    m.insert(QStringLiteral("shutterAngle"), comp->motionBlur.shutterAngle);
    m.insert(QStringLiteral("mbSamples"), comp->motionBlur.samples);
    return m;
}

Composition* AppController::compChecked(const QString& compId)
{
    return m_document.project().composition(compId);
}

Layer* AppController::layerChecked(const QString& compId, int layerId)
{
    Composition* comp = compChecked(compId);
    return comp ? comp->layer(layerId) : nullptr;
}

void AppController::emitTimelineChanged()
{
    emit timelineChanged();
}

QVariantMap AppController::layerToMap(const Layer& layer) const
{
    QVariantMap m;
    m.insert(QStringLiteral("id"), layer.id);
    m.insert(QStringLiteral("name"), layer.name);
    m.insert(QStringLiteral("type"), QString::fromLatin1(layerTypeToString(layer.type)));
    m.insert(QStringLiteral("start"), layer.start);
    m.insert(QStringLiteral("duration"), layer.duration);
    m.insert(QStringLiteral("inPoint"), layer.inPoint);
    m.insert(QStringLiteral("parentId"), layer.parentId);
    m.insert(QStringLiteral("blend"), QString::fromLatin1(blendModeToString(layer.blend)));
    m.insert(QStringLiteral("matte"), QString::fromLatin1(matteTypeToString(layer.matte)));
    m.insert(QStringLiteral("visible"), layer.visible);
    m.insert(QStringLiteral("locked"), layer.locked);
    m.insert(QStringLiteral("solo"), layer.solo);
    m.insert(QStringLiteral("sourcePath"), layer.sourcePath);
    return m;
}

QVariantList AppController::layers(const QString& compId)
{
    QVariantList out;
    const Composition* comp = m_document.project().composition(compId);
    if (!comp)
        return out;
    for (const Layer& layer : comp->layers)
        out.append(layerToMap(layer));
    return out;
}

QStringList AppController::layerTypes()
{
    return { QStringLiteral("video"), QStringLiteral("image"), QStringLiteral("audio"),
        QStringLiteral("text"), QStringLiteral("shape"), QStringLiteral("solid"),
        QStringLiteral("adjustment"), QStringLiteral("camera"), QStringLiteral("precomp") };
}

void AppController::addLayer(const QString& compId, const QString& type)
{
    Layer layer;
    layer.type = layerTypeFromString(type);
    layer.ensureTransformProps();
    const Composition* comp = compChecked(compId);
    if (comp) {
        layer.start = m_frame;
        layer.duration = std::max(1.0, comp->duration - m_frame);
    }
    m_document.addLayer(compId, layer);
}

void AppController::removeLayers(const QString& compId, const QVariantList& ids, bool ripple)
{
    QVector<int> v;
    for (const QVariant& id : ids)
        v.append(id.toInt());
    m_document.removeLayers(compId, v, ripple);
}

void AppController::splitLayersAt(const QString& compId, const QVariantList& ids, double frame)
{
    QVector<int> v;
    for (const QVariant& id : ids)
        v.append(id.toInt());
    m_document.splitLayersAt(compId, v, frame);
}

void AppController::duplicateLayers(const QString& compId, const QVariantList& ids)
{
    QVector<int> v;
    for (const QVariant& id : ids)
        v.append(id.toInt());
    m_document.duplicateLayers(compId, v);
}

void AppController::moveLayers(const QString& compId, const QVariantList& ids, double deltaFrames, int rowDelta)
{
    QVector<int> v;
    for (const QVariant& id : ids)
        v.append(id.toInt());
    m_document.moveLayers(compId, v, deltaFrames, rowDelta);
}

void AppController::trimLayer(const QString& compId, int layerId, const QString& edge, double deltaFrame)
{
    Layer* layer = layerChecked(compId, layerId);
    if (!layer)
        return;
    const bool atStart = edge == QLatin1String("start");
    const double start = atStart ? layer->start + deltaFrame : layer->start;
    const double dur = atStart ? layer->duration - deltaFrame : layer->duration + deltaFrame;
    const double in = atStart ? layer->inPoint + deltaFrame * layer->speed : layer->inPoint;
    if (dur <= 0.05 || start < 0)
        return;
    m_document.trimLayer(compId, layerId, start, dur, in);
}

void AppController::reorderLayer(const QString& compId, int layerId, int row)
{
    m_document.reorderLayer(compId, layerId, row);
}

void AppController::setLayerParent(const QString& compId, int layerId, int parentId)
{
    m_document.setLayerParent(compId, layerId, parentId);
}

void AppController::setLayerFlag(const QString& compId, int layerId, const QString& flag, bool value)
{
    Layer* layer = layerChecked(compId, layerId);
    if (!layer)
        return;
    m_document.pushSnapshot(QStringLiteral("layer flag"));
    if (flag == QLatin1String("visible"))
        layer->visible = value;
    else if (flag == QLatin1String("locked"))
        layer->locked = value;
    else if (flag == QLatin1String("solo"))
        layer->solo = value;
    emitTimelineChanged();
    requestFrameInternal();
}

void AppController::setLayerBlend(const QString& compId, int layerId, const QString& blend)
{
    Layer* layer = layerChecked(compId, layerId);
    if (!layer)
        return;
    m_document.pushSnapshot(QStringLiteral("blend mode"));
    layer->blend = blendModeFromString(blend);
    emitTimelineChanged();
    requestFrameInternal();
}

void AppController::setLayerMatte(const QString& compId, int layerId, const QString& matte)
{
    Layer* layer = layerChecked(compId, layerId);
    if (!layer)
        return;
    m_document.pushSnapshot(QStringLiteral("track matte"));
    layer->matte = matteTypeFromString(matte);
    emitTimelineChanged();
    requestFrameInternal();
}

QVariantMap AppController::layerProps(const QString& compId, int layerId)
{
    const Layer* layer = layerChecked(compId, layerId);
    if (!layer)
        return {};
    QVariantMap props;
    props.insert(QStringLiteral("name"), layer->name);
    props.insert(QStringLiteral("type"), QString::fromLatin1(layerTypeToString(layer->type)));
    props.insert(QStringLiteral("visible"), layer->visible);
    props.insert(QStringLiteral("solo"), layer->solo);
    props.insert(QStringLiteral("locked"), layer->locked);
    props.insert(QStringLiteral("parentId"), layer->parentId);
    props.insert(QStringLiteral("blend"), QString::fromLatin1(blendModeToString(layer->blend)));
    props.insert(QStringLiteral("matte"), QString::fromLatin1(matteTypeToString(layer->matte)));
    const QStringList names = { QStringLiteral("position"), QStringLiteral("scale"),
        QStringLiteral("rotation"), QStringLiteral("anchor"), QStringLiteral("opacity"),
        QStringLiteral("skew"), QStringLiteral("zoom") };
    for (const QString& name : names) {
        const KeyframeTrack* track = layer->findProp(name);
        if (!track)
            continue;
        props.insert(name, trackToMap(*track, m_frame));
    }
    return props;
}

void AppController::setProp(const QString& compId, int layerId, const QString& prop, const QVariant& value,
    bool addKey)
{
    m_document.setLayerProp(compId, layerId, prop, value, m_frame, addKey);
    requestFrameInternal();
}

QVariantList AppController::propKeyframes(const QString& compId, int layerId, const QString& prop)
{
    const Layer* layer = layerChecked(compId, layerId);
    if (!layer)
        return {};
    const KeyframeTrack* track = layer->findProp(prop);
    if (!track)
        return {};
    QVariantList out;
    for (const Keyframe& k : track->keyframes()) {
        QVariantMap m;
        m.insert(QStringLiteral("frame"), k.frame);
        if (k.value.metaType().id() == QMetaType::QPointF) {
            const QPointF p = k.value.toPointF();
            m.insert(QStringLiteral("valueX"), p.x());
            m.insert(QStringLiteral("valueY"), p.y());
        } else {
            m.insert(QStringLiteral("value"), k.value);
        }
        m.insert(QStringLiteral("easing"), QString::fromLatin1(easingToString(k.easing)));
        out.append(m);
    }
    return out;
}

void AppController::toggleKeyframe(const QString& compId, int layerId, const QString& prop, const QVariant& value)
{
    m_document.toggleKeyframe(compId, layerId, prop, m_frame, value);
    requestFrameInternal();
}

void AppController::removeKeyframe(const QString& compId, int layerId, const QString& prop, double frame)
{
    Layer* layer = layerChecked(compId, layerId);
    if (!layer)
        return;
    const auto it = layer->transform.find(prop);
    if (it == layer->transform.end())
        return;
    KeyframeTrack* track = &it.value();
    m_document.pushSnapshot(QStringLiteral("remove keyframe"));
    track->removeKey(frame);
    emitTimelineChanged();
    requestFrameInternal();
}

void AppController::setKeyframeEasing(const QString& compId, int layerId, const QString& prop, double frame,
    const QString& easing)
{
    Layer* layer = layerChecked(compId, layerId);
    if (!layer)
        return;
    const auto it = layer->transform.find(prop);
    if (it == layer->transform.end())
        return;
    KeyframeTrack* track = &it.value();
    m_document.pushSnapshot(QStringLiteral("easing"));
    track->setEasing(frame, easingFromString(easing));
    emitTimelineChanged();
    requestFrameInternal();
}

void AppController::setKeyframeHandles(const QString& compId, int layerId, const QString& prop, double frame,
    double outX, double outY, double inX, double inY)
{
    Layer* layer = layerChecked(compId, layerId);
    if (!layer)
        return;
    const auto it = layer->transform.find(prop);
    if (it == layer->transform.end())
        return;
    KeyframeTrack* track = &it.value();
    m_document.pushSnapshot(QStringLiteral("bezier handles"));
    BezierHandles handles;
    handles.outControl = QPointF(outX, outY);
    handles.inControl = QPointF(inX, inY);
    it.value().setEasing(frame, EasingType::CustomBezier, handles);
    emitTimelineChanged();
    requestFrameInternal();
}

QString AppController::propExpression(const QString& compId, int layerId, const QString& prop)
{
    const Layer* layer = layerChecked(compId, layerId);
    if (!layer)
        return {};
    const KeyframeTrack* track = layer->findProp(prop);
    return track ? track->expression() : QString();
}

void AppController::setPropExpression(const QString& compId, int layerId, const QString& prop,
    const QString& expression)
{
    Layer* layer = layerChecked(compId, layerId);
    if (!layer)
        return;
    const auto it = layer->transform.find(prop);
    if (it == layer->transform.end())
        return;
    KeyframeTrack* track = &it.value();
    m_document.pushSnapshot(QStringLiteral("expression"));
    track->setExpression(expression);
    emitTimelineChanged();
    requestFrameInternal();
}

QStringList AppController::easingNames()
{
    return { QStringLiteral("linear"), QStringLiteral("ease-in"), QStringLiteral("ease-out"),
        QStringLiteral("ease-in-out"), QStringLiteral("hold"), QStringLiteral("custom-bezier"),
        QStringLiteral("bounce-out"), QStringLiteral("elastic-out"), QStringLiteral("back-in") };
}

QVariantMap AppController::textStyle(const QString& compId, int layerId)
{
    const Layer* layer = layerChecked(compId, layerId);
    if (!layer)
        return {};
    const TextStyleData& ts = layer->textStyle;
    QVariantMap m;
    m.insert(QStringLiteral("text"), ts.text);
    m.insert(QStringLiteral("fontFamily"), ts.fontFamily);
    m.insert(QStringLiteral("fontSize"), ts.fontSize);
    m.insert(QStringLiteral("bold"), ts.bold);
    m.insert(QStringLiteral("italic"), ts.italic);
    m.insert(QStringLiteral("tracking"), ts.tracking);
    m.insert(QStringLiteral("lineHeight"), ts.lineHeight);
    m.insert(QStringLiteral("fillColor"), ts.fillColor.name(QColor::HexArgb));
    m.insert(QStringLiteral("strokeColor"), ts.strokeColor.name(QColor::HexArgb));
    m.insert(QStringLiteral("strokeWidth"), ts.strokeWidth);
    m.insert(QStringLiteral("shadow"), ts.shadow);
    m.insert(QStringLiteral("shadowColor"), ts.shadowColor.name(QColor::HexArgb));
    m.insert(QStringLiteral("shadowBlur"), ts.shadowBlur);
    m.insert(QStringLiteral("gradientFill"), ts.gradientFill);
    m.insert(QStringLiteral("gradientStart"), ts.gradientStart.name(QColor::HexArgb));
    m.insert(QStringLiteral("gradientEnd"), ts.gradientEnd.name(QColor::HexArgb));
    m.insert(QStringLiteral("perCharPosition"), ts.perCharPosition);
    m.insert(QStringLiteral("perCharOpacity"), ts.perCharOpacity);
    m.insert(QStringLiteral("perCharRotation"), ts.perCharRotation);
    m.insert(QStringLiteral("stagger"), ts.stagger);
    return m;
}

void AppController::setTextStyle(const QString& compId, int layerId, const QVariantMap& style)
{
    Layer* layer = layerChecked(compId, layerId);
    if (!layer)
        return;
    m_document.pushSnapshot(QStringLiteral("text style"));
    TextStyleData& ts = layer->textStyle;
    if (style.contains(QStringLiteral("text")))
        ts.text = style.value(QStringLiteral("text")).toString();
    if (style.contains(QStringLiteral("fontFamily")))
        ts.fontFamily = style.value(QStringLiteral("fontFamily")).toString();
    if (style.contains(QStringLiteral("fontSize")))
        ts.fontSize = style.value(QStringLiteral("fontSize")).toDouble();
    if (style.contains(QStringLiteral("bold")))
        ts.bold = style.value(QStringLiteral("bold")).toBool();
    if (style.contains(QStringLiteral("italic")))
        ts.italic = style.value(QStringLiteral("italic")).toBool();
    if (style.contains(QStringLiteral("tracking")))
        ts.tracking = style.value(QStringLiteral("tracking")).toDouble();
    if (style.contains(QStringLiteral("lineHeight")))
        ts.lineHeight = style.value(QStringLiteral("lineHeight")).toDouble();
    if (style.contains(QStringLiteral("fillColor")))
        ts.fillColor = colorFromVariant(style.value(QStringLiteral("fillColor")), ts.fillColor);
    if (style.contains(QStringLiteral("strokeColor")))
        ts.strokeColor = colorFromVariant(style.value(QStringLiteral("strokeColor")), ts.strokeColor);
    if (style.contains(QStringLiteral("strokeWidth")))
        ts.strokeWidth = style.value(QStringLiteral("strokeWidth")).toDouble();
    if (style.contains(QStringLiteral("shadow")))
        ts.shadow = style.value(QStringLiteral("shadow")).toBool();
    if (style.contains(QStringLiteral("shadowColor")))
        ts.shadowColor = colorFromVariant(style.value(QStringLiteral("shadowColor")), ts.shadowColor);
    if (style.contains(QStringLiteral("shadowBlur")))
        ts.shadowBlur = style.value(QStringLiteral("shadowBlur")).toDouble();
    if (style.contains(QStringLiteral("gradientFill")))
        ts.gradientFill = style.value(QStringLiteral("gradientFill")).toBool();
    if (style.contains(QStringLiteral("gradientStart")))
        ts.gradientStart = colorFromVariant(style.value(QStringLiteral("gradientStart")), ts.gradientStart);
    if (style.contains(QStringLiteral("gradientEnd")))
        ts.gradientEnd = colorFromVariant(style.value(QStringLiteral("gradientEnd")), ts.gradientEnd);
    if (style.contains(QStringLiteral("perCharPosition")))
        ts.perCharPosition = style.value(QStringLiteral("perCharPosition")).toDouble();
    if (style.contains(QStringLiteral("perCharOpacity")))
        ts.perCharOpacity = style.value(QStringLiteral("perCharOpacity")).toDouble();
    if (style.contains(QStringLiteral("perCharRotation")))
        ts.perCharRotation = style.value(QStringLiteral("perCharRotation")).toDouble();
    if (style.contains(QStringLiteral("stagger")))
        ts.stagger = style.value(QStringLiteral("stagger")).toDouble();
    emitTimelineChanged();
    requestFrameInternal();
}

QStringList AppController::systemFonts()
{
    return TextRaster::systemFonts();
}

QVariantMap AppController::shapeData(const QString& compId, int layerId)
{
    const Layer* layer = layerChecked(compId, layerId);
    if (!layer)
        return {};
    const ShapeData& sd = layer->shape;
    QVariantMap m;
    m.insert(QStringLiteral("kind"), static_cast<int>(sd.kind));
    m.insert(QStringLiteral("width"), sd.size.width());
    m.insert(QStringLiteral("height"), sd.size.height());
    m.insert(QStringLiteral("cornerRadius"), sd.cornerRadius);
    m.insert(QStringLiteral("sides"), sd.sides);
    m.insert(QStringLiteral("innerRadius"), sd.innerRadius);
    m.insert(QStringLiteral("penPath"), sd.penPath);
    m.insert(QStringLiteral("fillKind"), static_cast<int>(sd.fillKind));
    m.insert(QStringLiteral("fillColor"), sd.fillColor.name(QColor::HexArgb));
    m.insert(QStringLiteral("gradientStart"), sd.gradientStart.name(QColor::HexArgb));
    m.insert(QStringLiteral("gradientEnd"), sd.gradientEnd.name(QColor::HexArgb));
    m.insert(QStringLiteral("stroke"), sd.stroke);
    m.insert(QStringLiteral("strokeColor"), sd.strokeColor.name(QColor::HexArgb));
    return m;
}

void AppController::setShapeData(const QString& compId, int layerId, const QVariantMap& shape)
{
    Layer* layer = layerChecked(compId, layerId);
    if (!layer)
        return;
    m_document.pushSnapshot(QStringLiteral("shape"));
    ShapeData& sd = layer->shape;
    if (shape.contains(QStringLiteral("kind")))
        sd.kind = static_cast<ShapeData::Kind>(shape.value(QStringLiteral("kind")).toInt());
    if (shape.contains(QStringLiteral("width")) || shape.contains(QStringLiteral("height"))) {
        const double w = shape.contains(QStringLiteral("width"))
            ? shape.value(QStringLiteral("width")).toDouble()
            : sd.size.width();
        const double h = shape.contains(QStringLiteral("height"))
            ? shape.value(QStringLiteral("height")).toDouble()
            : sd.size.height();
        sd.size = QSizeF(w, h);
    }
    if (shape.contains(QStringLiteral("cornerRadius")))
        sd.cornerRadius = shape.value(QStringLiteral("cornerRadius")).toDouble();
    if (shape.contains(QStringLiteral("sides")))
        sd.sides = shape.value(QStringLiteral("sides")).toInt();
    if (shape.contains(QStringLiteral("innerRadius")))
        sd.innerRadius = shape.value(QStringLiteral("innerRadius")).toDouble();
    if (shape.contains(QStringLiteral("penPath")))
        sd.penPath = shape.value(QStringLiteral("penPath")).toString();
    if (shape.contains(QStringLiteral("fillKind")))
        sd.fillKind = static_cast<ShapeData::FillKind>(shape.value(QStringLiteral("fillKind")).toInt());
    if (shape.contains(QStringLiteral("fillColor")))
        sd.fillColor = colorFromVariant(shape.value(QStringLiteral("fillColor")), sd.fillColor);
    if (shape.contains(QStringLiteral("gradientStart")))
        sd.gradientStart = colorFromVariant(shape.value(QStringLiteral("gradientStart")), sd.gradientStart);
    if (shape.contains(QStringLiteral("gradientEnd")))
        sd.gradientEnd = colorFromVariant(shape.value(QStringLiteral("gradientEnd")), sd.gradientEnd);
    if (shape.contains(QStringLiteral("stroke")))
        sd.stroke = shape.value(QStringLiteral("stroke")).toDouble();
    if (shape.contains(QStringLiteral("strokeColor")))
        sd.strokeColor = colorFromVariant(shape.value(QStringLiteral("strokeColor")), sd.strokeColor);
    emitTimelineChanged();
    requestFrameInternal();
}

QVariantMap AppController::audioProps(const QString& compId, int layerId)
{
    const Layer* layer = layerChecked(compId, layerId);
    if (!layer)
        return {};
    const AudioProperties& ap = layer->audio;
    QVariantMap m;
    m.insert(QStringLiteral("volume"), ap.volume);
    m.insert(QStringLiteral("pan"), ap.pan);
    m.insert(QStringLiteral("fadeIn"), ap.fadeIn);
    m.insert(QStringLiteral("fadeOut"), ap.fadeOut);
    m.insert(QStringLiteral("mute"), ap.mute);
    return m;
}

void AppController::setAudioProps(const QString& compId, int layerId, const QVariantMap& props)
{
    Layer* layer = layerChecked(compId, layerId);
    if (!layer)
        return;
    m_document.pushSnapshot(QStringLiteral("audio"));
    AudioProperties& ap = layer->audio;
    if (props.contains(QStringLiteral("volume")))
        ap.volume = props.value(QStringLiteral("volume")).toDouble();
    if (props.contains(QStringLiteral("pan")))
        ap.pan = props.value(QStringLiteral("pan")).toDouble();
    if (props.contains(QStringLiteral("fadeIn")))
        ap.fadeIn = props.value(QStringLiteral("fadeIn")).toDouble();
    if (props.contains(QStringLiteral("fadeOut")))
        ap.fadeOut = props.value(QStringLiteral("fadeOut")).toDouble();
    if (props.contains(QStringLiteral("mute")))
        ap.mute = props.value(QStringLiteral("mute")).toBool();
    emitTimelineChanged();
}

QVariantList AppController::layerEffects(const QString& compId, int layerId)
{
    const Layer* layer = layerChecked(compId, layerId);
    if (!layer)
        return {};
    QVariantList out;
    int index = 0;
    for (const EffectInstance& effect : layer->effects) {
        const EffectDef* def = effect.def();
        QVariantMap m;
        m.insert(QStringLiteral("index"), index++);
        m.insert(QStringLiteral("id"), effect.defId);
        m.insert(QStringLiteral("label"), def ? def->label : effect.defId);
        m.insert(QStringLiteral("enabled"), effect.enabled);
        out.append(m);
    }
    return out;
}

QVariantList AppController::effectCatalog()
{
    QVariantList out;
    for (const EffectDef& def : EffectRegistry::instance().all()) {
        QVariantMap m;
        m.insert(QStringLiteral("id"), def.id);
        m.insert(QStringLiteral("label"), def.label);
        m.insert(QStringLiteral("category"), def.category);
        out.append(m);
    }
    return out;
}

void AppController::addEffect(const QString& compId, int layerId, const QString& effectId)
{
    m_document.addEffect(compId, layerId, effectId);
    requestFrameInternal();
}

void AppController::removeEffect(const QString& compId, int layerId, int index)
{
    m_document.removeEffect(compId, layerId, index);
    requestFrameInternal();
}

void AppController::moveEffect(const QString& compId, int layerId, int from, int to)
{
    m_document.moveEffect(compId, layerId, from, to);
    requestFrameInternal();
}

QVariantMap AppController::effectParams(const QString& compId, int layerId, int index)
{
    const Layer* layer = layerChecked(compId, layerId);
    if (!layer || index < 0 || index >= layer->effects.size())
        return {};
    const EffectInstance& effect = layer->effects[index];
    const EffectDef* def = effect.def();
    if (!def)
        return {};
    QVariantMap out;
    for (const ParamDef& p : def->params) {
        const KeyframeTrack* track = effect.findTrack(p.name);
        QVariantMap pm;
        pm.insert(QStringLiteral("type"), static_cast<int>(p.type));
        pm.insert(QStringLiteral("min"), p.min);
        pm.insert(QStringLiteral("max"), p.max);
        pm.insert(QStringLiteral("keyframable"), p.keyframable);
        if (p.type == ParamType::Color) {
            pm.insert(QStringLiteral("value"),
                track ? track->sample(m_frame).value<QColor>().name(QColor::HexArgb) : p.defaultColor);
        } else if (p.type == ParamType::Point) {
            const QPointF v = track ? track->sample(m_frame).toPointF()
                                    : QPointF(p.defaultValue, p.defaultValue);
            pm.insert(QStringLiteral("valueX"), v.x());
            pm.insert(QStringLiteral("valueY"), v.y());
        } else if (p.type == ParamType::Enum) {
            pm.insert(QStringLiteral("enumValues"), p.enumValues);
            pm.insert(QStringLiteral("value"), track ? track->sample(m_frame).toString()
                                                     : p.enumValues.value(0));
        } else if (p.type == ParamType::Bool) {
            pm.insert(QStringLiteral("value"), track ? track->sample(m_frame).toBool() : p.defaultValue > 0.5);
        } else {
            pm.insert(QStringLiteral("value"), track ? track->sample(m_frame).toDouble() : p.defaultValue);
        }
        out.insert(p.name, pm);
    }
    return out;
}

void AppController::setEffectParam(const QString& compId, int layerId, int index, const QString& param,
    const QVariant& value, bool addKey)
{
    m_document.setEffectParam(compId, layerId, index, param, value, m_frame, addKey);
    requestFrameInternal();
}

QVariantList AppController::effectKeyframes(const QString& compId, int layerId, int index, const QString& param)
{
    const Layer* layer = layerChecked(compId, layerId);
    if (!layer || index < 0 || index >= layer->effects.size())
        return {};
    const KeyframeTrack* track = layer->effects[index].findTrack(param);
    if (!track)
        return {};
    QVariantList out;
    for (const Keyframe& k : track->keyframes()) {
        QVariantMap m;
        m.insert(QStringLiteral("frame"), k.frame);
        m.insert(QStringLiteral("value"), k.value);
        m.insert(QStringLiteral("easing"), QString::fromLatin1(easingToString(k.easing)));
        out.append(m);
    }
    return out;
}

void AppController::toggleEffectKeyframe(const QString& compId, int layerId, int index, const QString& param,
    const QVariant& value)
{
    Layer* layer = layerChecked(compId, layerId);
    if (!layer || index < 0 || index >= layer->effects.size())
        return;
    m_document.pushSnapshot(QStringLiteral("effect keyframe"));
    KeyframeTrack& track = layer->effects[index].track(param);
    if (track.hasKey(m_frame))
        track.removeKey(m_frame);
    else
        track.insertKey(m_frame, value);
    emitTimelineChanged();
    requestFrameInternal();
}

bool AppController::saveEffectPreset(const QString& path, const QString& compId, int layerId)
{
    const Layer* layer = layerChecked(compId, layerId);
    if (!layer || layer->effects.isEmpty())
        return false;
    EffectPreset preset;
    preset.name = QFileInfo(path).completeBaseName();
    preset.effects = layer->effects;
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    file.write(QJsonDocument(preset.toJson()).toJson());
    return true;
}

bool AppController::loadEffectPreset(const QString& path, const QString& compId, int layerId)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject())
        return false;
    const EffectPreset preset = EffectPreset::fromJson(doc.object());
    Layer* layer = layerChecked(compId, layerId);
    if (!layer)
        return false;
    m_document.pushSnapshot(QStringLiteral("load preset"));
    for (const EffectInstance& effect : preset.effects)
        layer->effects.append(effect);
    emitTimelineChanged();
    requestFrameInternal();
    return true;
}

QVariantList AppController::mediaBin()
{
    QVariantList list;
    for (const ClipMedia& clip : m_document.project().media) {
        QVariantMap map;
        map.insert(QStringLiteral("name"), clip.name);
        map.insert(QStringLiteral("path"), clip.path);
        map.insert(QStringLiteral("type"), clip.type);
        map.insert(QStringLiteral("duration"), clip.duration);
        map.insert(QStringLiteral("width"), clip.width);
        map.insert(QStringLiteral("height"), clip.height);
        map.insert(QStringLiteral("fps"), clip.fps);
        map.insert(QStringLiteral("hasAudio"), clip.hasAudio);
        map.insert(QStringLiteral("hasVideo"), clip.hasVideo);
        list.append(map);
    }
    return list;
}

QStringList AppController::importMedia(const QList<QUrl>& urls)
{
    QStringList imported;
    for (const QUrl& url : urls) {
        const QString path = url.isLocalFile() ? url.toLocalFile() : url.toString();
        if (!QFileInfo::exists(path))
            continue;
        bool exists = false;
        for (const ClipMedia& clip : m_document.project().media) {
            if (clip.path == path)
                exists = true;
        }
        if (exists)
            continue;
        ProbeResult probe = probeMedia(path);
        ClipMedia clip;
        clip.path = path;
        clip.name = QFileInfo(path).fileName();
        const QString suffix = QFileInfo(path).suffix().toLower();
        static const QStringList audioExt = { QStringLiteral("wav"), QStringLiteral("mp3"),
            QStringLiteral("aac"), QStringLiteral("m4a"), QStringLiteral("ogg"), QStringLiteral("flac") };
        static const QStringList imageExt = { QStringLiteral("png"), QStringLiteral("jpg"),
            QStringLiteral("jpeg"), QStringLiteral("webp"), QStringLiteral("gif"),
            QStringLiteral("svg") };
        if (audioExt.contains(suffix) || (!probe.hasVideo && probe.hasAudio)) {
            clip.type = QStringLiteral("audio");
        } else if (imageExt.contains(suffix) || (probe.hasVideo && probe.duration <= 0.0)) {
            clip.type = QStringLiteral("image");
        } else {
            clip.type = QStringLiteral("video");
        }
        clip.duration = probe.duration;
        clip.width = probe.width;
        clip.height = probe.height;
        clip.fps = probe.fps;
        clip.hasAudio = probe.hasAudio;
        clip.hasVideo = probe.hasVideo || clip.type != QStringLiteral("audio");
        m_document.project().media.append(clip);
        imported.append(clip.name);
    }
    if (!imported.isEmpty()) {
        emit projectChanged();
        emitTimelineChanged();
    }
    return imported;
}

void AppController::addMediaLayer(const QString& compId, const QString& mediaName)
{
    Composition* comp = compChecked(compId);
    const auto found = std::find_if(m_document.project().media.cbegin(), m_document.project().media.cend(),
        [&mediaName](const ClipMedia& c) { return c.name == mediaName; });
    if (!comp || found == m_document.project().media.cend())
        return;
    Layer layer;
    layer.name = found->name;
    layer.sourcePath = found->path;
    if (found->type == QStringLiteral("audio")) {
        layer.type = LayerType::Audio;
    } else {
        layer.type = LayerType::Video;
    }
    layer.duration = found->duration > 0.0 ? found->duration * comp->fps : comp->duration;
    if (layer.duration <= 0.0)
        layer.duration = comp->duration;
    if (found->height > 0 && comp->height > 0) {
        const double fit = static_cast<double>(comp->width) / found->width;
        layer.prop(QStringLiteral("scale")).setStaticValue(QPointF(fit * 100.0, fit * 100.0));
    }
    layer.ensureTransformProps();
    m_document.addLayer(comp->id, layer);
    emitTimelineChanged();
    requestFrameInternal();
}

QVariantList AppController::markers(const QString& compId)
{
    Composition* comp = compChecked(compId);
    QVariantList list;
    if (!comp)
        return list;
    for (const Marker& marker : comp->markers) {
        QVariantMap map;
        map.insert(QStringLiteral("frame"), marker.frame);
        map.insert(QStringLiteral("label"), marker.label);
        map.insert(QStringLiteral("color"), marker.color.name());
        list.append(map);
    }
    return list;
}

void AppController::addMarker(const QString& compId, double frame, const QString& label)
{
    Composition* comp = compChecked(compId);
    if (!comp)
        return;
    Marker marker;
    marker.frame = frame;
    marker.label = label;
    comp->markers.append(marker);
    emitTimelineChanged();
}

void AppController::removeMarker(const QString& compId, double frame)
{
    Composition* comp = compChecked(compId);
    if (!comp)
        return;
    comp->markers.erase(std::remove_if(comp->markers.begin(), comp->markers.end(),
                            [frame](const Marker& m) { return qFuzzyCompare(m.frame, frame); }),
        comp->markers.end());
    emitTimelineChanged();
}

double AppController::snapFrame(const QString& compId, double frame)
{
    Composition* comp = compChecked(compId);
    if (!comp)
        return frame;
    return m_document.snapFrame(compId, frame, {}, 0.5 / std::max(comp->fps, 1.0));
}

void AppController::setMotionBlur(const QString& compId, bool enabled, double shutterAngle, int samples)
{
    Composition* comp = compChecked(compId);
    if (!comp)
        return;
    comp->motionBlur.enabled = enabled;
    comp->motionBlur.shutterAngle = shutterAngle;
    comp->motionBlur.samples = std::clamp(samples, 1, 64);
    emitTimelineChanged();
    requestFrameInternal();
}

void AppController::play()
{
    if (m_playing)
        return;
    m_playing = true;
    emit playingChanged();
    m_playTimer.start();
}

void AppController::pause()
{
    if (!m_playing)
        return;
    m_playing = false;
    emit playingChanged();
    m_playTimer.stop();
}

void AppController::togglePlay()
{
    if (m_playing)
        pause();
    else
        play();
}

void AppController::bumpFrameVersion()
{
    ++m_frameVersion;
    emit frameAvailable(m_frameVersion);
}

void AppController::requestFrameInternal()
{
    if (!m_worker)
        return;
    if (m_renderBusy) {
        m_framePending = true;
        return;
    }
    m_renderBusy = true;
    ++m_requestId;
    QMetaObject::invokeMethod(m_worker, "render", Qt::QueuedConnection,
        Q_ARG(zedit::Project, m_document.project()), Q_ARG(QString, m_compId), Q_ARG(double, m_frame),
        Q_ARG(double, m_previewScale), Q_ARG(int, m_requestId));
}

void AppController::requestFrame()
{
    requestFrameInternal();
}

void AppController::onFrameRendered(QImage image, int requestId, double frame)
{
    Q_UNUSED(frame);
    if (requestId != m_requestId) {
        m_renderBusy = false;
        if (m_framePending) {
            m_framePending = false;
            requestFrameInternal();
        }
        return;
    }
    if (m_provider)
        m_provider->setImage(image);
    m_renderBusy = false;
    bumpFrameVersion();
    if (m_framePending) {
        m_framePending = false;
        requestFrameInternal();
    }
}

QImage AppController::cachedFrame() const
{
    return m_provider ? m_provider->image() : QImage();
}

int AppController::enqueueRender(const QString& compId, const QVariantMap& settings)
{
    Composition* comp = compChecked(compId);
    if (!comp)
        return -1;

    ExportSettings es;
    const QString format = settings.value(QStringLiteral("format"), QStringLiteral("mp4-h264")).toString();
    if (format == QLatin1String("mp4-h264"))
        es.format = OutputFormat::Mp4H264;
    else if (format == QLatin1String("mp4-h265"))
        es.format = OutputFormat::Mp4H265;
    else if (format == QLatin1String("webm-vp9"))
        es.format = OutputFormat::WebmVp9;
    else if (format == QLatin1String("prores422"))
        es.format = OutputFormat::ProRes422;
    else if (format == QLatin1String("prores4444"))
        es.format = OutputFormat::ProRes4444;
    else if (format == QLatin1String("gif"))
        es.format = OutputFormat::Gif;
    else if (format == QLatin1String("png-sequence"))
        es.format = OutputFormat::PngSequence;
    else if (format == QLatin1String("jpg-sequence"))
        es.format = OutputFormat::JpgSequence;
    else if (format == QLatin1String("still-png"))
        es.format = OutputFormat::StillPng;
    else if (format == QLatin1String("still-jpg"))
        es.format = OutputFormat::StillJpg;
    else if (format == QLatin1String("wav"))
        es.format = OutputFormat::Wav;
    es.width = settings.value(QStringLiteral("width"), comp->width).toInt();
    es.height = settings.value(QStringLiteral("height"), comp->height).toInt();
    es.fps = settings.value(QStringLiteral("fps"), comp->fps).toDouble();
    es.videoBitrate = settings.value(QStringLiteral("videoBitrate"), es.videoBitrate).toInt();
    es.cbr = settings.value(QStringLiteral("cbr"), es.cbr).toBool();
    es.alpha = settings.value(QStringLiteral("alpha"), es.alpha).toBool();
    es.hardware = settings.value(QStringLiteral("hardware"), es.hardware).toBool();
    es.audioCodec = settings.value(QStringLiteral("audioCodec"), es.audioCodec).toString();
    es.audioBitrate = settings.value(QStringLiteral("audioBitrate"), es.audioBitrate).toInt();
    es.includeAudio = settings.value(QStringLiteral("includeAudio"), false).toBool();
    es.outputPath = settings.value(QStringLiteral("outputPath")).toString();
    if (es.outputPath.isEmpty())
        return -1;

    const Project project = m_document.project();
    const double frameScale = comp->width > 0 ? static_cast<double>(es.width) / comp->width : 1.0;
    const double durationFrames = comp->duration;

    RenderQueue::Job job;
    job.id = 0;
    job.name = QStringLiteral("%1 → %2").arg(comp->name, QFileInfo(es.outputPath).fileName());
    job.settings = es;
    job.duration = durationFrames;
    job.renderFrame = [project, compId, frameScale](double frame) {
        Compositor compositor(const_cast<Project*>(&project));
        return compositor.renderFrame(compId, frame, frameScale);
    };
    job.renderAudio = [project, compId](double startTime, double dur) {
        const Composition* c = project.composition(compId);
        if (!c)
            return QVector<float>();
        QVector<AudioClipInput> clips;
        for (const Layer& layer : c->layers) {
            if (layer.type != LayerType::Audio && layer.type != LayerType::Video)
                continue;
            if (!layer.isActiveAt(startTime) || layer.sourcePath.isEmpty())
                continue;
            AudioClipInput input;
            input.path = layer.sourcePath;
            input.timelineStart = layer.start;
            input.duration = layer.duration;
            input.inPoint = layer.inPoint;
            input.speed = layer.speed;
            input.gain = layer.audio.volume;
            input.pan = layer.audio.pan;
            input.fadeIn = layer.audio.fadeIn;
            input.fadeOut = layer.audio.fadeOut;
            input.mute = layer.audio.mute || !layer.visible;
            clips.append(input);
        }
        AudioMixer mixer;
        mixer.setSampleRate(48000);
        mixer.prepare(clips);
        return mixer.renderRange(startTime, dur);
    };

    const int id = m_queue.enqueue(job);
    emit renderJobsChanged();
    return id;
}

QVariantList AppController::renderJobs()
{
    QVariantList list;
    for (const RenderQueue::JobState& state : m_queue.jobs()) {
        QVariantMap map;
        map.insert(QStringLiteral("id"), state.id);
        map.insert(QStringLiteral("name"), state.name);
        map.insert(QStringLiteral("status"), state.status);
        map.insert(QStringLiteral("progress"), state.progress);
        map.insert(QStringLiteral("error"), state.error);
        list.append(map);
    }
    return list;
}

void AppController::pauseRender(int jobId)
{
    m_queue.pause(jobId);
    emit renderJobsChanged();
}

void AppController::resumeRender(int jobId)
{
    m_queue.resume(jobId);
    emit renderJobsChanged();
}

void AppController::cancelRender(int jobId)
{
    m_queue.cancel(jobId);
    emit renderJobsChanged();
}

void AppController::loadShortcuts()
{
    m_shortcuts = defaultShortcuts();
    const QVariantMap stored = m_settings.value(QStringLiteral("shortcuts")).toMap();
    for (auto it = stored.constBegin(); it != stored.constEnd(); ++it)
        m_shortcuts.insert(it.key(), it.value());
}

void AppController::storeShortcuts()
{
    m_settings.setValue(QStringLiteral("shortcuts"), m_shortcuts);
}

QVariantMap AppController::shortcuts()
{
    return m_shortcuts;
}

void AppController::setShortcut(const QString& name, const QString& sequence)
{
    m_shortcuts.insert(name, sequence);
    storeShortcuts();
}

void AppController::resetShortcuts()
{
    m_shortcuts = defaultShortcuts();
    storeShortcuts();
}

QStringList AppController::recoveryCandidates()
{
    return m_document.recoveryCandidates();
}

bool AppController::loadRecovery(const QString& path)
{
    QString error;
    if (!m_document.loadRecovery(path, &error))
        return false;
    connectDocument();
    m_compId = m_document.project().mainCompositionId;
    m_frame = 0.0;
    emit projectChanged();
    emitTimelineChanged();
    requestFrameInternal();
    return true;
}

} // namespace zedit
