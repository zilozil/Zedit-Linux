#pragma once

#include <QHash>
#include <QMutex>
#include <QString>

#include "media/Decoder.h"
#include "render/FrameCache.h"

namespace zedit {

class MediaPool {
public:
    QImage frameFor(const QString& path, double seconds, int maxWidth = 0);
    void clearCache();
    void setCacheLimit(int64_t bytes);

private:
    struct Session {
        Decoder decoder;
        bool valid = false;
        double lastPts = -1e9;
    };

    QImage decodeNearest(Session& session, double seconds, int maxWidth);

    QMutex m_mutex;
    QHash<QString, Session> m_sessions;
    FrameCache m_cache;
};

} // namespace zedit
