#include "FrameProvider.h"

namespace zedit {

FrameProvider::FrameProvider()
    : QQuickImageProvider(QQuickImageProvider::Image)
{
}

QImage FrameProvider::requestImage(const QString& id, QSize* size, const QSize& requestedSize)
{
    Q_UNUSED(id);
    QMutexLocker locker(&m_mutex);
    if (m_image.isNull()) {
        const QSize fallback = requestedSize.isEmpty() ? QSize(64, 64) : requestedSize;
        QImage blank(fallback, QImage::Format_ARGB32_Premultiplied);
        blank.fill(Qt::black);
        if (size)
            *size = blank.size();
        return blank;
    }
    if (size)
        *size = m_image.size();
    if (requestedSize.isValid() && !requestedSize.isEmpty() && requestedSize != m_image.size())
        return m_image.scaled(requestedSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    return m_image;
}

QPixmap FrameProvider::requestPixmap(const QString& id, QSize* size, const QSize& requestedSize)
{
    return QPixmap::fromImage(requestImage(id, size, requestedSize));
}

void FrameProvider::setImage(const QImage& image)
{
    QMutexLocker locker(&m_mutex);
    m_image = image;
}

QImage FrameProvider::image() const
{
    QMutexLocker locker(&m_mutex);
    return m_image;
}

} // namespace zedit
