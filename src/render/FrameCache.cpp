#include "FrameCache.h"

#include <algorithm>

namespace zedit {

FrameCache::FrameCache(int64_t maxBytes)
    : m_maxBytes(maxBytes)
{
}

QImage FrameCache::get(const QString& key) const
{
    const auto it = m_entries.find(key);
    if (it == m_entries.end())
        return {};
    it->stamp = ++m_stamp;
    return it->image;
}

void FrameCache::put(const QString& key, const QImage& image)
{
    if (image.isNull())
        return;
    const int64_t cost = int64_t(image.bytesPerLine()) * image.height();
    if (cost > m_maxBytes)
        return;
    const auto it = m_entries.find(key);
    if (it != m_entries.end()) {
        m_usedBytes -= it->cost;
        it->image = image;
        it->cost = cost;
        it->stamp = ++m_stamp;
        m_usedBytes += cost;
        return;
    }
    m_entries.insert(key, Entry{image, cost, ++m_stamp});
    m_usedBytes += cost;
    evictIfNeeded();
}

void FrameCache::clear()
{
    m_entries.clear();
    m_usedBytes = 0;
}

void FrameCache::evictIfNeeded() const
{
    while (m_usedBytes > m_maxBytes && m_entries.size() > 4) {
        auto oldest = m_entries.begin();
        for (auto it = m_entries.begin(); it != m_entries.end(); ++it)
            if (it->stamp < oldest->stamp)
                oldest = it;
        m_usedBytes -= oldest->cost;
        m_entries.erase(oldest);
    }
}

} // namespace zedit
