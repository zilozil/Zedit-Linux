#pragma once

#include <QImage>
#include <QMutex>
#include <QQuickImageProvider>

namespace zedit {

class FrameProvider : public QQuickImageProvider {
public:
    FrameProvider();

    QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override;
    QPixmap requestPixmap(const QString& id, QSize* size, const QSize& requestedSize) override;

    void setImage(const QImage& image);
    QImage image() const;

private:
    mutable QMutex m_mutex;
    QImage m_image;
};

} // namespace zedit
