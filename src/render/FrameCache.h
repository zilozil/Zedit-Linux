#pragma once

#include <QHash>
#include <QImage>
#include <QString>

#include <cstdint>

namespace zedit {

class FrameCache {
public:
    explicit FrameCache(int64_t maxBytes = 512LL * 1024 * 1024);

    QImage get(const QString& key) const;
    void put(const QString& key, const QImage& image);
    void clear();
    void setMaxBytes(int64_t bytes) { m_maxBytes = bytes; }
    int64_t usedBytes() const { return m_usedBytes; }

private:
    struct Entry {
        QImage image;
        int64_t cost = 0;
        quint64 stamp = 0;
    };

    void evictIfNeeded() const;

    mutable QHash<QString, Entry> m_entries;
    mutable int64_t m_usedBytes = 0;
    int64_t m_maxBytes;
    mutable quint64 m_stamp = 0;
};

} // namespace zedit
