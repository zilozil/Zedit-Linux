#include "core/Document.h"
#include "core/Model.h"
#include "core/Serialization.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QFile>
#include <QtTest>

using namespace zedit;

class TestSerialization : public QObject {
    Q_OBJECT

    static Layer sampleLayer(LayerType type)
    {
        Layer l;
        l.type = type;
        l.name = QStringLiteral("layer");
        l.start = 5.0;
        l.duration = 25.0;
        l.inPoint = 2.0;
        l.speed = 1.5;
        l.blend = BlendMode::Screen;
        l.matte = MatteType::Luma;
        l.solo = true;
        l.prop(QStringLiteral("position")).setStaticValue(QPointF(12.0, 34.0));
        KeyframeTrack opacity;
        opacity.insertKey(0, 0.0);
        opacity.insertKey(30, 100.0);
        l.transform.insert(QStringLiteral("opacity"), opacity);
        if (type == LayerType::Text) {
            l.textStyle.text = QStringLiteral("Hello");
            l.textStyle.fontSize = 48.0;
        }
        if (type == LayerType::Shape) {
            l.shape.kind = ShapeData::Kind::Star;
            l.shape.sides = 7;
        }
        return l;
    }

private slots:
    void projectRoundTrip()
    {
        Project p;
        p.name = QStringLiteral("Test Project");
        Composition comp;
        comp.id = QStringLiteral("main");
        comp.name = QStringLiteral("Main");
        comp.width = 1280;
        comp.height = 720;
        comp.fps = 25.0;
        comp.duration = 200.0;
        comp.backgroundColor = QColor(10, 20, 30);
        comp.motionBlur.enabled = true;
        comp.motionBlur.shutterAngle = 270.0;
        comp.layers.append(sampleLayer(LayerType::Video));
        comp.layers.append(sampleLayer(LayerType::Text));
        comp.layers.append(sampleLayer(LayerType::Shape));
        comp.layers.append(sampleLayer(LayerType::Audio));
        comp.layers.append(sampleLayer(LayerType::Solid));
        comp.layers.append(sampleLayer(LayerType::Adjustment));
        comp.layers.append(sampleLayer(LayerType::Camera));
        comp.markers.append({ 10.0, QStringLiteral("beat") });
        p.compositions.append(comp);
        p.mainCompositionId = QStringLiteral("main");
        ClipMedia media;
        media.path = QStringLiteral("assets/clip.mp4");
        media.name = QStringLiteral("clip.mp4");
        media.type = QStringLiteral("video");
        media.duration = 4.5;
        media.width = 640;
        media.height = 360;
        media.fps = 30.0;
        media.hasAudio = true;
        media.hasVideo = true;
        p.media.append(media);

        const QJsonObject obj = p.toJson();
        const Project restored = Project::fromJson(obj);
        QCOMPARE(restored, p);
    }

    void schemaVersionPresent()
    {
        Project p;
        const QJsonObject obj = p.toJson();
        QVERIFY(obj.contains(QStringLiteral("schemaVersion")));
        QCOMPARE(obj.value(QStringLiteral("schemaVersion")).toInt(), ZEDIT_SCHEMA_VERSION);
    }

    void forwardCompatibleUnknownFieldsIgnored()
    {
        Project p;
        Composition comp;
        comp.id = QStringLiteral("c1");
        comp.layers.append(sampleLayer(LayerType::Solid));
        p.compositions.append(comp);
        p.mainCompositionId = QStringLiteral("c1");
        QJsonObject obj = p.toJson();
        obj.insert(QStringLiteral("futureField"), QStringLiteral("ignored"));
        QJsonObject compObj = obj.value(QStringLiteral("compositions")).toArray().first().toObject();
        compObj.insert(QStringLiteral("futureCompField"), 42);
        QJsonArray comps;
        comps.append(compObj);
        obj.insert(QStringLiteral("compositions"), comps);
        const Project restored = Project::fromJson(obj);
        QCOMPARE(restored.compositions.size(), 1);
        QCOMPARE(restored.compositions.first().layers.size(), 1);
    }

    void saveLoadFile()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("proj.zedit"));
        Document doc;
        const QString compId = doc.addComposition();
        doc.addLayer(compId, sampleLayer(LayerType::Text));
        QString error;
        QVERIFY2(doc.save(path, &error), qPrintable(error));
        Document loaded;
        QVERIFY2(loaded.load(path, &error), qPrintable(error));
        QCOMPARE(loaded.project(), doc.project());
    }

    void loadGarbageFailsGracefully()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("bad.zedit"));
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("this is not json \x01\x02\xff");
        f.close();
        Document doc;
        QString error;
        QVERIFY(!doc.load(path, &error));
        QVERIFY(!error.isEmpty());
    }

    void loadTruncatedDocumentFails()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("trunc.zedit"));
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("{\"schemaVersion\":1,\"compositions\":[{\"id\":\"x\"");
        f.close();
        Document doc;
        QString error;
        QVERIFY(!doc.load(path, &error));
    }

    void colorJsonRoundTrip()
    {
        const QColor in(255, 128, 0, 200);
        const QColor out = Serialization::colorFromJson(Serialization::colorToJson(in), QColor());
        QCOMPARE(out, in);
    }

    void demoProjectLoads()
    {
        const QString path = QStringLiteral(ZEDIT_SOURCE_DIR)
            + QStringLiteral("/resources/demo/demo.zedit");
        QFile file(path);
        QVERIFY2(file.open(QIODevice::ReadOnly), qPrintable(path));
        const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
        QVERIFY(!doc.isNull());
        Project p = Project::fromJson(doc.object());
        QCOMPARE(p.name, QStringLiteral("Zedit Demo"));
        QCOMPARE(p.mainCompositionId, QStringLiteral("main"));
        QCOMPARE(p.compositions.size(), 2);
        const Composition* main = p.composition(QStringLiteral("main"));
        QVERIFY(main);
        QCOMPARE(main->layers.size(), 7);
        QCOMPARE(main->markers.size(), 4);
        const Composition* intro = p.composition(QStringLiteral("intro"));
        QVERIFY(intro);
        bool hasPrecomp = false;
        for (const Layer& l : main->layers)
            if (l.type == LayerType::PreComp && l.preCompId == QLatin1String("intro"))
                hasPrecomp = true;
        QVERIFY(hasPrecomp);
        QVERIFY(p.media.size() == 1);
        QCOMPARE(p.media.first().type, QStringLiteral("audio"));
    }
};

QTEST_MAIN(TestSerialization)
#include "tst_serialization.moc"
