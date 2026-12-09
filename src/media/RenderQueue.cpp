#include "RenderQueue.h"

#include <QThread>

#include <algorithm>

namespace zedit {

void RenderWorker::run(RenderWorker::Job job)
{
    QString error;
    Encoder encoder;
    if (!encoder.open(job.settings, &error)) {
        emit finished(job.id, false, error);
        return;
    }
    const double fps = std::max(1.0, job.settings.fps);
    const double totalFrames = std::max(1.0, job.duration * fps);
    const bool needAudio = job.settings.includeAudio && job.renderAudio;

    if (needAudio) {
        const double chunk = 1.0;
        for (double t = 0.0; t < job.duration; t += chunk) {
            if (job.cancel && job.cancel->load()) {
                emit finished(job.id, false, QStringLiteral("cancelled"));
                return;
            }
            while (job.paused && job.paused->loadAcquire() == 1)
                QThread::msleep(50);
            const double len = std::min(chunk, job.duration - t);
            const QVector<float> audio = job.renderAudio(t, len);
            if (!audio.isEmpty()
                && !encoder.writeAudioFrame(audio.constData(), audio.size() / 2, 2, 48000, t)) {
                emit finished(job.id, false, QStringLiteral("audio write failed"));
                return;
            }
        }
    }

    for (double f = 0.0; f < totalFrames; f += 1.0) {
        if (job.cancel && job.cancel->load()) {
            emit finished(job.id, false, QStringLiteral("cancelled"));
            return;
        }
        while (job.paused && job.paused->loadAcquire() == 1)
            QThread::msleep(50);
        const QImage frame = job.renderFrame(f);
        if (frame.isNull()) {
            emit finished(job.id, false, QStringLiteral("frame render failed at %1").arg(f));
            return;
        }
        if (!encoder.writeVideoFrame(frame, f / fps)) {
            emit finished(job.id, false, QStringLiteral("video write failed"));
            return;
        }
        emit progress(job.id, f / totalFrames);
    }

    if (!encoder.finish(&error)) {
        emit finished(job.id, false, error);
        return;
    }
    emit progress(job.id, 1.0);
    emit finished(job.id, true, QString());
}

RenderQueue::RenderQueue(QObject* parent)
    : QObject(parent)
{
}

RenderQueue::~RenderQueue()
{
    for (const auto& e : m_entries) {
        if (e->thread) {
            e->thread->quit();
            e->thread->wait(1000);
        }
    }
}

RenderQueue::Entry* RenderQueue::find(int id)
{
    for (const auto& e : m_entries)
        if (e->job.id == id)
            return e.get();
    return nullptr;
}

int RenderQueue::enqueue(const Job& job)
{
    auto e = std::make_shared<Entry>();
    e->job = job;
    e->job.id = m_nextId++;
    e->status = QStringLiteral("queued");
    const int id = e->job.id;
    m_entries.append(e);
    emit jobUpdated(id, QStringLiteral("queued"), 0.0, QString());
    startEntry(e.get());
    return id;
}

void RenderQueue::startEntry(Entry* e)
{
    e->running = true;
    e->status = QStringLiteral("rendering");
    e->thread = new QThread(this);
    e->worker = new RenderWorker();
    e->worker->moveToThread(e->thread);
    connect(e->thread, &QThread::started, e->worker, [this, e]() {
        RenderWorker::Job j;
        j.id = e->job.id;
        j.name = e->job.name;
        j.settings = e->job.settings;
        j.duration = e->job.duration;
        j.renderFrame = e->job.renderFrame;
        j.renderAudio = e->job.renderAudio;
        j.paused = &e->paused;
        j.cancel = e->cancel.get();
        e->worker->run(j);
    });
    connect(e->worker, &RenderWorker::progress, this, &RenderQueue::onProgress, Qt::QueuedConnection);
    connect(e->worker, &RenderWorker::finished, this, &RenderQueue::onFinished, Qt::QueuedConnection);
    connect(e->worker, &RenderWorker::finished, e->thread, &QThread::quit);
    connect(e->thread, &QThread::finished, e->worker, &QObject::deleteLater);
    e->thread->start();
}

void RenderQueue::onProgress(int id, double progress)
{
    if (Entry* e = find(id)) {
        e->progress = progress;
        emit jobUpdated(id, e->status, progress, e->error);
    }
}

void RenderQueue::onFinished(int id, bool ok, const QString& error)
{
    if (Entry* e = find(id)) {
        e->status = ok ? QStringLiteral("done") : QStringLiteral("failed");
        e->error = error;
        e->progress = ok ? 1.0 : e->progress;
        if (e->thread) {
            e->thread->deleteLater();
            e->thread = nullptr;
        }
        e->worker = nullptr;
        e->running = false;
        emit jobUpdated(id, e->status, e->progress, e->error);
        const bool anyRunning = std::any_of(m_entries.cbegin(), m_entries.cend(),
            [](const auto& entry) { return entry->running; });
        if (!anyRunning)
            emit allFinished();
    }
}

void RenderQueue::pause(int jobId)
{
    if (Entry* e = find(jobId)) {
        e->paused.storeRelease(1);
        e->status = QStringLiteral("paused");
        emit jobUpdated(jobId, e->status, e->progress, e->error);
    }
}

void RenderQueue::resume(int jobId)
{
    if (Entry* e = find(jobId)) {
        e->paused.storeRelease(0);
        e->status = QStringLiteral("rendering");
        emit jobUpdated(jobId, e->status, e->progress, e->error);
    }
}

void RenderQueue::cancel(int jobId)
{
    if (Entry* e = find(jobId)) {
        e->cancel->store(true);
        e->status = QStringLiteral("cancelling");
        emit jobUpdated(jobId, e->status, e->progress, e->error);
    }
}

QVector<RenderQueue::JobState> RenderQueue::jobs() const
{
    QVector<JobState> out;
    for (const auto& e : m_entries) {
        JobState s;
        s.id = e->job.id;
        s.name = e->job.name;
        s.status = e->status;
        s.progress = e->progress;
        s.error = e->error;
        out.append(s);
    }
    return out;
}

bool RenderQueue::busy() const
{
    return std::any_of(m_entries.cbegin(), m_entries.cend(),
        [](const auto& e) { return e->running; });
}

} // namespace zedit
