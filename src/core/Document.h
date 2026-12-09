#pragma once

#include "Expressions.h"
#include "Model.h"

#include <QObject>
#include <QUndoStack>

namespace zedit {

class Document : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool dirty READ dirty NOTIFY dirtyChanged)
    Q_PROPERTY(QString name READ name WRITE setName NOTIFY projectChanged)
    Q_PROPERTY(QString mainCompositionId READ mainCompositionId WRITE setMainCompositionId NOTIFY projectChanged)

public:
    explicit Document(QObject* parent = nullptr);

    Project& project() { return m_project; }
    const Project& project() const { return m_project; }
    Composition* comp(const QString& id) { return m_project.composition(id); }
    QUndoStack& undoStack() { return m_undo; }
    bool dirty() const { return m_undo.isClean() ? m_dirty : true; }
    QString name() const { return m_project.name; }
    QString mainCompositionId() const { return m_project.mainCompositionId; }

    void setMainCompositionId(const QString& id);
    void setName(const QString& name);

    int nextLayerId() const;
    QString addComposition(const Composition& c = {});
    void addLayer(const QString& compId, const Layer& layer);
    void removeLayers(const QString& compId, const QVector<int>& ids, bool ripple = false);
    void splitLayersAt(const QString& compId, const QVector<int>& ids, double frame);
    void duplicateLayers(const QString& compId, const QVector<int>& ids);
    void moveLayers(const QString& compId, const QVector<int>& ids, double deltaFrames, int rowDelta);
    void trimLayer(const QString& compId, int layerId, double newStart, double newDuration, double newInPoint);
    void reorderLayer(const QString& compId, int layerId, int newIndex);
    void setLayerParent(const QString& compId, int layerId, int parentId);
    void setLayerProp(const QString& compId, int layerId, const QString& prop, const QVariant& value, double frame,
        bool addKey);
    void setEffectParam(const QString& compId, int layerId, int effectIndex, const QString& param,
        const QVariant& value, double frame, bool addKey);
    void addEffect(const QString& compId, int layerId, const QString& effectId);
    void removeEffect(const QString& compId, int layerId, int effectIndex);
    void moveEffect(const QString& compId, int layerId, int from, int to);
    void toggleKeyframe(const QString& compId, int layerId, const QString& prop, double frame, const QVariant& value);
    void addMarker(const QString& compId, double frame, const QString& label);
    void removeMarker(const QString& compId, double frame);

    double snapFrame(const QString& compId, double frame, const QVector<int>& excludeIds, double threshold) const;

    void pushSnapshot(const QString& label);
    void markDirty();

    bool save(const QString& path, QString* error = nullptr);
    bool load(const QString& path, QString* error = nullptr);
    bool saveAutosave(QString* error = nullptr);
    static QString autosaveDir();
    QStringList recoveryCandidates() const;
    bool loadRecovery(const QString& path, QString* error = nullptr);

    Expressions makeExpressionContext(const Composition& comp, const Layer& layer, double frame) const;

signals:
    void projectChanged();
    void compositionChanged(const QString& compId);
    void dirtyChanged();

private:
    void snapshotComposition(const QString& compId, const QString& label);
    Composition* compChecked(const QString& compId);

    Project m_project;
    QUndoStack m_undo;
    int m_nextLayerId = 1;
    bool m_dirty = false;
};

class SnapshotCommand : public QUndoCommand {
public:
    SnapshotCommand(Document* doc, QString compId, QJsonObject before, QString label);
    void undo() override;
    void redo() override;
    int id() const override { return 1; }
    bool mergeWith(const QUndoCommand*) override { return false; }

private:
    Document* m_doc;
    QString m_compId;
    QJsonObject m_before;
    QJsonObject m_after;
    bool m_firstRedo = true;
    bool m_afterCaptured = false;
};

Expressions makeExpressionContext(const Composition& comp, const Layer& layer, double frame);

} // namespace zedit
