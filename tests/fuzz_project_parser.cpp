#include "core/Model.h"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>

using namespace zedit;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    static int argc = 1;
    static char arg0[] = "fuzz";
    static QCoreApplication app(argc, &arg0);

    const QByteArray bytes(reinterpret_cast<const char*>(data), static_cast<qsizetype>(size));
    const QJsonDocument doc = QJsonDocument::fromJson(bytes);
    if (!doc.isObject())
        return 0;
    const Project project = Project::fromJson(doc.object());
    const QJsonObject round = project.toJson();
    Q_UNUSED(round);
    return 0;
}
