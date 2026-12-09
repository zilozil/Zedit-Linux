#pragma once

#include "core/Document.h"
#include "media/RenderQueue.h"
#include "render/Compositor.h"

#include <QImage>
#include <QObject>
#include <QSettings>
#include <QTimer>
#include <QThread>
#include <QVariantList>
#include <QVariantMap>

#include <QMetaType>

namespace zedit {

class FrameProvider;

class FrameWorker : public QObject {
    Q_OBJECT
public:
    explicit FrameWorker(QObject* parent = nullptr);

public slots:
    void render(zedit::Project project, const QString& compId, double frame, double scale, int requestId);

signals:
    void rendered(QImage image, int requestId, double frame);
};

class AppController : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool dirty READ dirty NOTIFY dirtyChanged)
    Q_PROPERTY(QString projectName READ projectName WRITE setProjectName NOTIFY projectChanged)
    Q_PROPERTY(double currentFrame READ currentFrame WRITE setCurrentFrame NOTIFY currentFrameChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY playingChanged)
    Q_PROPERTY(QString currentCompId READ currentCompId WRITE setCurrentCompId NOTIFY currentCompChanged)
    Q_PROPERTY(double previewScale READ previewScale WRITE setPreviewScale NOTIFY previewScaleChanged)
    Q_PROPERTY(bool gridVisible READ gridVisible WRITE setGridVisible NOTIFY overlaysChanged)
    Q_PROPERTY(bool safeAreaVisible READ safeAreaVisible WRITE setSafeAreaVisible NOTIFY overlaysChanged)
    Q_PROPERTY(bool symmetryVisible READ symmetryVisible WRITE setSymmetryVisible NOTIFY overlaysChanged)
    Q_PROPERTY(bool onionSkin READ onionSkin WRITE setOnionSkin NOTIFY overlaysChanged)
    Q_PROPERTY(QString theme READ theme WRITE setTheme NOTIFY themeChanged)

public:
    explicit AppController(QObject* parent = nullptr);
    ~AppController() override;

    FrameProvider* frameProvider() const { return m_provider; }

    bool dirty() const;
    QString projectName() const;
    void setProjectName(const QString& name);
    double currentFrame() const { return m_frame; }
    void setCurrentFrame(double frame);
    bool playing() const { return m_playing; }
    QString currentCompId() const { return m_compId; }
    void setCurrentCompId(const QString& id);
    double previewScale() const { return m_previewScale; }
    void setPreviewScale(double s);
    bool gridVisible() const { return m_grid; }
    void setGridVisible(bool v);
    bool safeAreaVisible() const { return m_safeArea; }
    void setSafeAreaVisible(bool v);
    bool symmetryVisible() const { return m_symmetry; }
    void setSymmetryVisible(bool v);
    bool onionSkin() const { return m_onion; }
    void setOnionSkin(bool v);
    QString theme() const;
    void setTheme(const QString& theme);

    Q_INVOKABLE bool newProject(const QString& name, int width, int height, double fps, double duration);
    Q_INVOKABLE bool openProject(const QString& path);
    Q_INVOKABLE bool saveProjectAs(const QString& path);
    Q_INVOKABLE bool saveProject();
    Q_INVOKABLE QString projectPath() const;
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE QVariantList compositions();
    Q_INVOKABLE QString addComposition(const QString& name, int width, int height, double fps, double duration);
    Q_INVOKABLE QVariantMap compositionInfo(const QString& compId);

    Q_INVOKABLE QVariantList layers(const QString& compId);
    Q_INVOKABLE QStringList layerTypes();
    Q_INVOKABLE void addLayer(const QString& compId, const QString& type);
    Q_INVOKABLE void removeLayers(const QString& compId, const QVariantList& ids, bool ripple);
    Q_INVOKABLE void splitLayersAt(const QString& compId, const QVariantList& ids, double frame);
    Q_INVOKABLE void duplicateLayers(const QString& compId, const QVariantList& ids);
    Q_INVOKABLE void moveLayers(const QString& compId, const QVariantList& ids, double deltaFrames, int rowDelta);
    Q_INVOKABLE void trimLayer(const QString& compId, int layerId, const QString& edge, double deltaFrame);
    Q_INVOKABLE void reorderLayer(const QString& compId, int layerId, int row);
    Q_INVOKABLE void setLayerParent(const QString& compId, int layerId, int parentId);
    Q_INVOKABLE void setLayerFlag(const QString& compId, int layerId, const QString& flag, bool value);
    Q_INVOKABLE void setLayerBlend(const QString& compId, int layerId, const QString& blend);
    Q_INVOKABLE void setLayerMatte(const QString& compId, int layerId, const QString& matte);

    Q_INVOKABLE QVariantMap layerProps(const QString& compId, int layerId);
    Q_INVOKABLE void setProp(const QString& compId, int layerId, const QString& prop, const QVariant& value,
        bool addKey);
    Q_INVOKABLE QVariantList propKeyframes(const QString& compId, int layerId, const QString& prop);
    Q_INVOKABLE void toggleKeyframe(const QString& compId, int layerId, const QString& prop, const QVariant& value);
    Q_INVOKABLE void removeKeyframe(const QString& compId, int layerId, const QString& prop, double frame);
    Q_INVOKABLE void setKeyframeEasing(const QString& compId, int layerId, const QString& prop, double frame,
        const QString& easing);
    Q_INVOKABLE void setKeyframeHandles(const QString& compId, int layerId, const QString& prop, double frame,
        double outX, double outY, double inX, double inY);
    Q_INVOKABLE QString propExpression(const QString& compId, int layerId, const QString& prop);
    Q_INVOKABLE void setPropExpression(const QString& compId, int layerId, const QString& prop,
        const QString& expression);
    Q_INVOKABLE QStringList easingNames();

    Q_INVOKABLE QVariantMap textStyle(const QString& compId, int layerId);
    Q_INVOKABLE void setTextStyle(const QString& compId, int layerId, const QVariantMap& style);
    Q_INVOKABLE QStringList systemFonts();
    Q_INVOKABLE QVariantMap shapeData(const QString& compId, int layerId);
    Q_INVOKABLE void setShapeData(const QString& compId, int layerId, const QVariantMap& shape);
    Q_INVOKABLE QVariantMap audioProps(const QString& compId, int layerId);
    Q_INVOKABLE void setAudioProps(const QString& compId, int layerId, const QVariantMap& props);

    Q_INVOKABLE QVariantList layerEffects(const QString& compId, int layerId);
    Q_INVOKABLE QVariantList effectCatalog();
    Q_INVOKABLE void addEffect(const QString& compId, int layerId, const QString& effectId);
    Q_INVOKABLE void removeEffect(const QString& compId, int layerId, int index);
    Q_INVOKABLE void moveEffect(const QString& compId, int layerId, int from, int to);
    Q_INVOKABLE QVariantMap effectParams(const QString& compId, int layerId, int index);
    Q_INVOKABLE void setEffectParam(const QString& compId, int layerId, int index, const QString& param,
        const QVariant& value, bool addKey);
    Q_INVOKABLE QVariantList effectKeyframes(const QString& compId, int layerId, int index, const QString& param);
    Q_INVOKABLE void toggleEffectKeyframe(const QString& compId, int layerId, int index, const QString& param,
        const QVariant& value);
    Q_INVOKABLE bool saveEffectPreset(const QString& path, const QString& compId, int layerId);
    Q_INVOKABLE bool loadEffectPreset(const QString& path, const QString& compId, int layerId);

    Q_INVOKABLE QVariantList mediaBin();
    Q_INVOKABLE QStringList importMedia(const QList<QUrl>& urls);
    Q_INVOKABLE void addMediaLayer(const QString& compId, const QString& mediaName);

    Q_INVOKABLE QVariantList markers(const QString& compId);
    Q_INVOKABLE void addMarker(const QString& compId, double frame, const QString& label);
    Q_INVOKABLE void removeMarker(const QString& compId, double frame);
    Q_INVOKABLE double snapFrame(const QString& compId, double frame);
    Q_INVOKABLE void setMotionBlur(const QString& compId, bool enabled, double shutterAngle, int samples);

    Q_INVOKABLE void play();
    Q_INVOKABLE void pause();
    Q_INVOKABLE void togglePlay();
    Q_INVOKABLE void requestFrame();
    Q_INVOKABLE QImage cachedFrame() const;

    Q_INVOKABLE int enqueueRender(const QString& compId, const QVariantMap& settings);
    Q_INVOKABLE QVariantList renderJobs();
    Q_INVOKABLE void pauseRender(int jobId);
    Q_INVOKABLE void resumeRender(int jobId);
    Q_INVOKABLE void cancelRender(int jobId);

    Q_INVOKABLE QVariantMap shortcuts();
    Q_INVOKABLE void setShortcut(const QString& name, const QString& sequence);
    Q_INVOKABLE void resetShortcuts();

    Q_INVOKABLE QStringList recoveryCandidates();
    Q_INVOKABLE bool loadRecovery(const QString& path);

public slots:
    void onFrameRendered(QImage image, int requestId, double frame);

signals:
    void dirtyChanged();
    void projectChanged();
    void timelineChanged();
    void currentFrameChanged();
    void playingChanged();
    void currentCompChanged();
    void previewScaleChanged();
    void overlaysChanged();
    void themeChanged();
    void frameAvailable(int version);
    void renderJobsChanged();

private:
    Composition* compChecked(const QString& compId);
    Layer* layerChecked(const QString& compId, int layerId);
    void emitTimelineChanged();
    void requestFrameInternal();
    void bumpFrameVersion();
    QVariantMap layerToMap(const Layer& layer) const;
    void loadShortcuts();
    void storeShortcuts();
    void setupAutosave();
    void connectDocument();

    Document m_document;
    QString m_compId;
    double m_frame = 0.0;
    bool m_playing = false;
    double m_previewScale = 0.5;
    bool m_grid = false;
    bool m_safeArea = false;
    bool m_symmetry = false;
    bool m_onion = false;
    QTimer m_playTimer;
    QTimer m_autosaveTimer;
    FrameProvider* m_provider = nullptr;
    RenderQueue m_queue;
    QThread m_frameThread;
    FrameWorker* m_worker = nullptr;
    bool m_renderBusy = false;
    bool m_framePending = false;
    int m_requestId = 0;
    int m_frameVersion = 0;
    QVariantMap m_shortcuts;
    QSettings m_settings;
};

} // namespace zedit

Q_DECLARE_METATYPE(zedit::Project)
