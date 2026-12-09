#include "Document.h"

#include "Serialization.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QStandardPaths>

#include <algorithm>
#include <limits>

namespace zedit {

SnapshotCommand::SnapshotCommand(Document* doc, QString compId, QJsonObject before, QString label)
    : m_doc(doc), m_compId(std::move(compId)), m_before(std::move(before))
{
    setText(label);
}

void SnapshotCommand::undo()
{
    if (Composition* c = m_doc->comp(m_compId)) {
        if (!m_afterCaptured) {
            m_after = c->toJson();
            m_afterCaptured = true;
        }
        *c = Composition::fromJson(m_before);
        m_doc->markDirty();
        emit m_doc->compositionChanged(m_compId);
    }
}

void SnapshotCommand::redo()
{
    if (m_firstRedo) {
        m_firstRedo = false;
        return;
    }
    if (Composition* c = m_doc->comp(m_compId)) {
        *c = Composition::fromJson(m_after);
        m_doc->markDirty();
        emit m_doc->compositionChanged(m_compId);
    }
}

Document::Document(QObject* parent)
    : QObject(parent)
{
}

void Document::setMainCompositionId(const QString& id)
{
    m_project.mainCompositionId = id;
    emit projectChanged();
}

void Document::setName(const QString& name)
{
    m_project.name = name;
    markDirty();
    emit projectChanged();
}

int Document::nextLayerId() const
{
    return m_nextLayerId;
}

QString Document::addComposition(const Composition& c)
{
    Composition copy = c;
    copy.id.clear();
    const QString id = m_project.addComposition(copy);
    markDirty();
    emit projectChanged();
    return id;
}

void Document::addLayer(const QString& compId, const Layer& layer)
{
    Composition* c = compChecked(compId);
    if (!c)
        return;
    snapshotComposition(compId, QStringLiteral("Add %1").arg(layer.name.isEmpty() ? QStringLiteral("layer") : layer.name));
    Layer l = layer;
    l.id = m_nextLayerId++;
    if (!l.transform.contains(QStringLiteral("position")))
        l.prop(QStringLiteral("position")).setStaticValue(QPointF(c->width / 2.0, c->height / 2.0));
    l.ensureTransformProps();
    c->addLayer(std::move(l));
    markDirty();
    emit compositionChanged(compId);
}

void Document::removeLayers(const QString& compId, const QVector<int>& ids, bool ripple)
{
    Composition* c = compChecked(compId);
    if (!c || ids.isEmpty())
        return;
    snapshotComposition(compId, QStringLiteral("Delete %1 layer(s)").arg(ids.size()));
    double minStart = std::numeric_limits<double>::max();
    double minDuration = std::numeric_limits<double>::max();
    for (int id : ids) {
        if (Layer* l = c->layer(id)) {
            minStart = std::min(minStart, l->start);
            minDuration = std::min(minDuration, l->duration);
            c->removeLayer(id);
            for (Layer& other : c->layers)
                if (other.parentId == id)
                    other.parentId = 0;
        }
    }
    if (ripple) {
        for (Layer& l : c->layers) {
            if (l.start >= minStart + minDuration - 1e-9)
                l.start -= minDuration;
        }
    }
    markDirty();
    emit compositionChanged(compId);
}

void Document::splitLayersAt(const QString& compId, const QVector<int>& ids, double frame)
{
    Composition* c = compChecked(compId);
    if (!c || ids.isEmpty())
        return;
    snapshotComposition(compId, QStringLiteral("Split"));
    bool any = false;
    for (int id : ids) {
        Layer* l = c->layer(id);
        if (!l || l->locked || frame <= l->start + 1e-9 || frame >= l->outPoint() - 1e-9)
            continue;
        Layer right = *l;
        right.id = m_nextLayerId++;
        right.start = frame;
        right.duration = l->outPoint() - frame;
        right.inPoint = l->inPoint + (frame - l->start) * l->speed;
        l->duration = frame - l->start;
        c->layers.append(right);
        any = true;
    }
    if (any) {
        markDirty();
        emit compositionChanged(compId);
    }
}

void Document::duplicateLayers(const QString& compId, const QVector<int>& ids)
{
    Composition* c = compChecked(compId);
    if (!c || ids.isEmpty())
        return;
    snapshotComposition(compId, QStringLiteral("Duplicate"));
    for (int id : ids) {
        const Layer* src = c->layer(id);
        if (!src)
            continue;
        Layer copy = *src;
        copy.id = m_nextLayerId++;
        copy.name = src->name + QStringLiteral(" copy");
        c->layers.insert(c->layers.indexOf(*src), copy);
    }
    markDirty();
    emit compositionChanged(compId);
}

void Document::moveLayers(const QString& compId, const QVector<int>& ids, double deltaFrames, int rowDelta)
{
    Composition* c = compChecked(compId);
    if (!c || ids.isEmpty())
        return;
    snapshotComposition(compId, QStringLiteral("Move layers"));
    for (int id : ids)
        if (Layer* l = c->layer(id))
            if (!l->locked)
                l->start = std::max(0.0, l->start + deltaFrames);
    if (rowDelta != 0) {
        for (int id : ids) {
            int index = -1;
            for (int i = 0; i < c->layers.size(); ++i) {
                if (c->layers[i].id == id) {
                    index = i;
                    break;
                }
            }
            if (index < 0)
                continue;
            const int target = std::clamp(index - rowDelta, 0, int(c->layers.size()) - 1);
            if (target == index)
                continue;
            std::swap(c->layers[index], c->layers[target]);
        }
    }
    markDirty();
    emit compositionChanged(compId);
}

void Document::trimLayer(const QString& compId, int layerId, double newStart, double newDuration, double newInPoint)
{
    Composition* c = compChecked(compId);
    if (!c)
        return;
    Layer* l = c->layer(layerId);
    if (!l || l->locked)
        return;
    snapshotComposition(compId, QStringLiteral("Trim"));
    l->start = std::max(0.0, newStart);
    l->duration = std::max(0.1, newDuration);
    l->inPoint = std::max(0.0, newInPoint);
    markDirty();
    emit compositionChanged(compId);
}

void Document::reorderLayer(const QString& compId, int layerId, int newIndex)
{
    Composition* c = compChecked(compId);
    if (!c)
        return;
    int index = -1;
    for (int i = 0; i < c->layers.size(); ++i) {
        if (c->layers[i].id == layerId) {
            index = i;
            break;
        }
    }
    if (index < 0)
        return;
    snapshotComposition(compId, QStringLiteral("Reorder"));
    Layer l = c->layers.takeAt(index);
    c->layers.insert(std::clamp(newIndex, 0, int(c->layers.size())), l);
    markDirty();
    emit compositionChanged(compId);
}

void Document::setLayerParent(const QString& compId, int layerId, int parentId)
{
    Composition* c = compChecked(compId);
    if (!c)
        return;
    snapshotComposition(compId, QStringLiteral("Parent"));
    if (Layer* l = c->layer(layerId))
        l->parentId = parentId;
    markDirty();
    emit compositionChanged(compId);
}

void Document::setLayerProp(const QString& compId, int layerId, const QString& prop, const QVariant& value,
    double frame, bool addKey)
{
    Composition* c = compChecked(compId);
    if (!c)
        return;
    Layer* l = c->layer(layerId);
    if (!l || l->locked)
        return;
    l->ensureTransformProps();
    snapshotComposition(compId, QStringLiteral("Set %1").arg(prop));
    KeyframeTrack& t = l->prop(prop);
    if (addKey)
        t.insertKey(frame, value);
    else
        t.setStatic(value);
    markDirty();
    emit compositionChanged(compId);
}

void Document::setEffectParam(const QString& compId, int layerId, int effectIndex, const QString& param,
    const QVariant& value, double frame, bool addKey)
{
    Composition* c = compChecked(compId);
    if (!c)
        return;
    Layer* l = c->layer(layerId);
    if (!l || l->locked || effectIndex < 0 || effectIndex >= l->effects.size())
        return;
    snapshotComposition(compId, QStringLiteral("Effect param"));
    KeyframeTrack& t = l->effects[effectIndex].track(param);
    if (addKey)
        t.insertKey(frame, value);
    else
        t.setStatic(value);
    markDirty();
    emit compositionChanged(compId);
}

void Document::addEffect(const QString& compId, int layerId, const QString& effectId)
{
    Composition* c = compChecked(compId);
    if (!c)
        return;
    Layer* l = c->layer(layerId);
    if (!l || l->locked)
        return;
    snapshotComposition(compId, QStringLiteral("Add effect"));
    l->effects.append(EffectInstance(effectId));
    markDirty();
    emit compositionChanged(compId);
}

void Document::removeEffect(const QString& compId, int layerId, int effectIndex)
{
    Composition* c = compChecked(compId);
    if (!c)
        return;
    Layer* l = c->layer(layerId);
    if (!l || l->locked || effectIndex < 0 || effectIndex >= l->effects.size())
        return;
    snapshotComposition(compId, QStringLiteral("Remove effect"));
    l->effects.removeAt(effectIndex);
    markDirty();
    emit compositionChanged(compId);
}

void Document::moveEffect(const QString& compId, int layerId, int from, int to)
{
    Composition* c = compChecked(compId);
    if (!c)
        return;
    Layer* l = c->layer(layerId);
    if (!l || l->locked || from < 0 || from >= l->effects.size())
        return;
    snapshotComposition(compId, QStringLiteral("Reorder effect"));
    to = std::clamp(to, 0, int(l->effects.size()) - 1);
    l->effects.move(from, to);
    markDirty();
    emit compositionChanged(compId);
}

void Document::toggleKeyframe(const QString& compId, int layerId, const QString& prop, double frame,
    const QVariant& value)
{
    Composition* c = compChecked(compId);
    if (!c)
        return;
    Layer* l = c->layer(layerId);
    if (!l || l->locked)
        return;
    l->ensureTransformProps();
    snapshotComposition(compId, QStringLiteral("Keyframe"));
    KeyframeTrack& t = l->prop(prop);
    if (t.hasKey(frame))
        t.removeKey(frame);
    else
        t.insertKey(frame, value);
    markDirty();
    emit compositionChanged(compId);
}

void Document::addMarker(const QString& compId, double frame, const QString& label)
{
    Composition* c = compChecked(compId);
    if (!c)
        return;
    snapshotComposition(compId, QStringLiteral("Marker"));
    Marker m;
    m.frame = frame;
    m.label = label;
    c->markers.append(m);
    markDirty();
    emit compositionChanged(compId);
}

void Document::removeMarker(const QString& compId, double frame)
{
    Composition* c = compChecked(compId);
    if (!c)
        return;
    snapshotComposition(compId, QStringLiteral("Remove marker"));
    for (int i = 0; i < c->markers.size(); ++i) {
        if (qFuzzyCompare(c->markers[i].frame, frame)) {
            c->markers.removeAt(i);
            break;
        }
    }
    markDirty();
    emit compositionChanged(compId);
}

double Document::snapFrame(const QString& compId, double frame, const QVector<int>& excludeIds, double threshold) const
{
    const Composition* c = m_project.composition(compId);
    if (!c)
        return frame;
    QVector<double> candidates;
    candidates.append(0.0);
    candidates.append(c->duration);
    for (const Marker& m : c->markers)
        candidates.append(m.frame);
    for (const Layer& l : c->layers) {
        if (excludeIds.contains(l.id))
            continue;
        candidates.append(l.start);
        candidates.append(l.outPoint());
    }
    double best = frame;
    double bestDist = threshold;
    for (double cand : candidates) {
        const double dist = std::abs(cand - frame);
        if (dist < bestDist) {
            bestDist = dist;
            best = cand;
        }
    }
    return best;
}

void Document::pushSnapshot(const QString& label)
{
    Q_UNUSED(label);
    m_dirty = true;
    emit dirtyChanged();
}

void Document::markDirty()
{
    if (!m_dirty) {
        m_dirty = true;
        emit dirtyChanged();
    }
}

void Document::snapshotComposition(const QString& compId, const QString& label)
{
    Composition* c = compChecked(compId);
    if (!c)
        return;
    QJsonObject before = c->toJson();
    m_undo.push(new SnapshotCommand(this, compId, std::move(before), label));
    m_dirty = true;
}

Composition* Document::compChecked(const QString& compId)
{
    return m_project.composition(compId);
}

bool Document::save(const QString& path, QString* error)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error) *error = file.errorString();
        return false;
    }
    m_project.savePath = path;
    const QJsonDocument doc(m_project.toJson());
    file.write(doc.toJson(QJsonDocument::Indented));
    m_dirty = false;
    m_undo.setClean();
    emit dirtyChanged();
    return true;
}

bool Document::load(const QString& path, QString* error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) *error = file.errorString();
        return false;
    }
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        if (error) *error = parseError.errorString();
        return false;
    }
    if (!doc.isObject()) {
        if (error) *error = QStringLiteral("not a project file");
        return false;
    }
    m_project = Project::fromJson(doc.object());
    m_project.savePath = path;
    int maxId = 0;
    for (const Composition& c : m_project.compositions)
        for (const Layer& l : c.layers)
            maxId = std::max(maxId, l.id);
    m_nextLayerId = maxId + 1;
    m_undo.clear();
    m_dirty = false;
    emit projectChanged();
    emit dirtyChanged();
    return true;
}

QString Document::autosaveDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/autosave");
}

bool Document::saveAutosave(QString* error)
{
    const QString dir = autosaveDir();
    QDir().mkpath(dir);
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-hhmmss"));
    QFile file(dir + QStringLiteral("/zedit-autosave-%1.zedit.json").arg(stamp));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error) *error = file.errorString();
        return false;
    }
    file.write(QJsonDocument(m_project.toJson()).toJson(QJsonDocument::Indented));
    const auto entries = QDir(dir).entryList(
        {QStringLiteral("zedit-autosave-*.zedit.json")}, QDir::Files, QDir::Name | QDir::Reversed);
    for (int i = 10; i < entries.size(); ++i)
        QFile::remove(dir + QLatin1Char('/') + entries[i]);
    return true;
}

QStringList Document::recoveryCandidates() const
{
    QDir dir(autosaveDir());
    return dir.entryList({QStringLiteral("zedit-autosave-*.zedit.json")}, QDir::Files, QDir::Name | QDir::Reversed);
}

bool Document::loadRecovery(const QString& path, QString* error)
{
    return load(path, error);
}

Expressions makeExpressionContext(const Composition& comp, const Layer& layer, double frame)
{
    Expressions expr;
    expr.setTime(frame / comp.fps, frame, comp.fps);
    for (auto it = layer.transform.constBegin(); it != layer.transform.constEnd(); ++it) {
        const QVariant v = it->sample(frame);
        expr.setVariable(QStringLiteral("this.%1").arg(it.key()), v);
        if (v.metaType().id() == QMetaType::QPointF) {
            const QPointF p = v.toPointF();
            expr.setVariable(QStringLiteral("this.%1.x").arg(it.key()), p.x());
            expr.setVariable(QStringLiteral("this.%1.y").arg(it.key()), p.y());
        }
    }
    expr.setVariable(QStringLiteral("this.index"), layer.id);
    expr.setVariable(QStringLiteral("this.name"), layer.name);
    expr.setVariable(QStringLiteral("comp.width"), comp.width);
    expr.setVariable(QStringLiteral("comp.height"), comp.height);
    return expr;
}

Expressions Document::makeExpressionContext(const Composition& comp, const Layer& layer, double frame) const
{
    return zedit::makeExpressionContext(comp, layer, frame);
}

} // namespace zedit
