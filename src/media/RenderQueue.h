#pragma once

#include "Encoder.h"

#include <QAtomicInteger>
#include <QObject>
#include <QString>
#include <QThread>
#include <QVector>

#include <memory>

#include <atomic>
#include <functional>

namespace zedit {

class RenderWorker : public QObject {
    Q_OBJECT
public:
    struct Job {
        int id = 0;
        QString name;
        ExportSettings settings;
        double duration = 0.0;
        std::function<QImage(double)> renderFrame;
        std::function<QVector<float>(double, double)> renderAudio;
        QAtomicInteger<int>* paused = nullptr;
        std::atomic_bool* cancel = nullptr;
    };

public slots:
    void run(RenderWorker::Job job);

signals:
    void progress(int id, double progress);
    void finished(int id, bool ok, const QString& error);
};

class RenderQueue : public QObject {
    Q_OBJECT

public:
    using FrameRenderer = std::function<QImage(double frame)>;
    using AudioRenderer = std::function<QVector<float>(double startTime, double duration)>;

    struct Job {
        int id = 0;
        QString name;
        ExportSettings settings;
        double duration = 0.0;
        FrameRenderer renderFrame;
        AudioRenderer renderAudio;
    };

    struct JobState {
        int id = 0;
        QString name;
        QString status = QStringLiteral("queued");
        double progress = 0.0;
        QString error;
    };

    explicit RenderQueue(QObject* parent = nullptr);
    ~RenderQueue() override;

    int enqueue(const Job& job);
    void pause(int jobId);
    void resume(int jobId);
    void cancel(int jobId);
    QVector<JobState> jobs() const;
    bool busy() const;

signals:
    void jobUpdated(int id, const QString& status, double progress, const QString& error);
    void allFinished();

private slots:
    void onProgress(int id, double progress);
    void onFinished(int id, bool ok, const QString& error);

private:
    struct Entry {
        Job job;
        QAtomicInteger<int> paused{0};
        std::shared_ptr<std::atomic_bool> cancel = std::make_shared<std::atomic_bool>(false);
        QString status = QStringLiteral("queued");
        QString error;
        double progress = 0.0;
        QThread* thread = nullptr;
        RenderWorker* worker = nullptr;
        bool running = false;
    };

    void startEntry(Entry* e);
    Entry* find(int id);

    QVector<std::shared_ptr<Entry>> m_entries;
    int m_nextId = 1;
};

} // namespace zedit
