#include "MediaPool.h"

#include <QFile>

#include <cmath>

namespace zedit {

QImage MediaPool::frameFor(const QString& path, double seconds, int maxWidth)
{
    if (path.isEmpty() || !QFile::exists(path))
        return {};
    const QString key = QStringLiteral("%1@%2x%3")
        .arg(path, QString::number(seconds, 'f', 3), QString::number(maxWidth));
    {
        QMutexLocker lock(&m_mutex);
        const QImage cached = m_cache.get(key);
        if (!cached.isNull())
            return cached;
    }
    QMutexLocker lock(&m_mutex);
    Session& session = m_sessions[path];
    if (!session.valid) {
        QString err;
        session.valid = session.decoder.open(path, &err);
        if (!session.valid)
            return {};
    }
    const QImage frame = decodeNearest(session, seconds, maxWidth);
    if (!frame.isNull())
        m_cache.put(key, frame);
    return frame;
}

void MediaPool::clearCache()
{
    QMutexLocker lock(&m_mutex);
    m_cache.clear();
}

void MediaPool::setCacheLimit(int64_t bytes)
{
    QMutexLocker lock(&m_mutex);
    m_cache.setMaxBytes(bytes);
}

QImage MediaPool::decodeNearest(Session& session, double seconds, int maxWidth)
{
    const double fps = std::max(0.1, session.decoder.info().fps);
    const double tolerance = 0.5 / fps;
    if (std::abs(seconds - session.lastPts) > tolerance)
        session.decoder.seek(std::max(0.0, seconds - 0.1));
    QImage best;
    double bestPts = session.lastPts;
    while (!session.decoder.atVideoEnd()) {
        DecodedVideoFrame f = session.decoder.nextVideoFrame();
        if (f.image.isNull())
            break;
        if (f.pts > seconds + tolerance)
            break;
        best = f.image;
        bestPts = f.pts;
        if (std::abs(f.pts - seconds) <= tolerance)
            break;
    }
    session.lastPts = bestPts;
    if (best.isNull())
        return best;
    if (maxWidth > 0 && best.width() > maxWidth)
        best = best.scaledToWidth(maxWidth, Qt::SmoothTransformation);
    return best;
}

} // namespace zedit
