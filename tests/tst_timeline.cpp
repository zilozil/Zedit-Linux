#include "core/Document.h"
#include "core/Model.h"

#include <QtTest>

using namespace zedit;

class TestTimeline : public QObject {
    Q_OBJECT

private slots:
    void addRemoveLayers()
    {
        Document doc;
        const QString compId = doc.addComposition();
        Layer a;
        a.name = QStringLiteral("A");
        doc.addLayer(compId, a);
        Layer b;
        b.name = QStringLiteral("B");
        doc.addLayer(compId, b);
        Composition* comp = doc.comp(compId);
        QCOMPARE(comp->layers.size(), 2);
        QCOMPARE(comp->layers.first().name, QStringLiteral("B"));

        doc.removeLayers(compId, { comp->layers.first().id }, false);
        QCOMPARE(comp->layers.size(), 1);
        QCOMPARE(comp->layers.first().name, QStringLiteral("A"));
    }

    void rippleDelete()
    {
        Document doc;
        const QString compId = doc.addComposition();
        Layer a;
        a.start = 0;
        a.duration = 30;
        doc.addLayer(compId, a);
        Layer b;
        b.start = 30;
        b.duration = 30;
        doc.addLayer(compId, b);
        Layer c;
        c.start = 60;
        c.duration = 30;
        doc.addLayer(compId, c);
        const int bId = doc.comp(compId)->layers.at(1).id;
        doc.removeLayers(compId, { bId }, true);
        Composition* comp = doc.comp(compId);
        QCOMPARE(comp->layers.size(), 2);
        for (const Layer& l : comp->layers)
            QCOMPARE(l.start, l.outPoint() > 45.0 ? 30.0 : 0.0);
    }

    void split()
    {
        Document doc;
        const QString compId = doc.addComposition();
        Layer a;
        a.start = 0;
        a.duration = 90;
        doc.addLayer(compId, a);
        doc.splitLayersAt(compId, { doc.comp(compId)->layers.first().id }, 30);
        Composition* comp = doc.comp(compId);
        QCOMPARE(comp->layers.size(), 2);
        QVector<double> durations;
        for (const Layer& l : comp->layers)
            durations << l.duration;
        std::sort(durations.begin(), durations.end());
        QCOMPARE(durations.first(), 30.0);
        QCOMPARE(durations.last(), 60.0);
    }

    void trim()
    {
        Document doc;
        const QString compId = doc.addComposition();
        Layer a;
        a.start = 0;
        a.duration = 90;
        doc.addLayer(compId, a);
        const int id = doc.comp(compId)->layers.first().id;
        doc.trimLayer(compId, id, 10, 60, 5);
        const Layer* trimmed = doc.comp(compId)->layer(id);
        QCOMPARE(trimmed->start, 10.0);
        QCOMPARE(trimmed->duration, 60.0);
        QCOMPARE(trimmed->inPoint, 5.0);
        QCOMPARE(trimmed->outPoint(), 70.0);
    }

    void duplicate()
    {
        Document doc;
        const QString compId = doc.addComposition();
        Layer a;
        a.name = QStringLiteral("orig");
        doc.addLayer(compId, a);
        doc.duplicateLayers(compId, { doc.comp(compId)->layers.first().id });
        Composition* comp = doc.comp(compId);
        QCOMPARE(comp->layers.size(), 2);
        QVERIFY(comp->layers.first().id != comp->layers.last().id);
        QCOMPARE(comp->layers.first().name, QStringLiteral("orig copy"));
        QCOMPARE(comp->layers.last().name, QStringLiteral("orig"));
    }

    void reorderAndParent()
    {
        Document doc;
        const QString compId = doc.addComposition();
        Layer a;
        doc.addLayer(compId, a);
        Layer b;
        doc.addLayer(compId, b);
        Composition* comp = doc.comp(compId);
        const int aId = comp->layers.last().id;
        const int bId = comp->layers.first().id;
        doc.reorderLayer(compId, aId, 0);
        QCOMPARE(doc.comp(compId)->layers.first().id, aId);
        doc.setLayerParent(compId, bId, aId);
        QCOMPARE(doc.comp(compId)->layer(bId)->parentId, aId);
    }

    void moveLayers()
    {
        Document doc;
        const QString compId = doc.addComposition();
        Layer a;
        a.start = 10;
        doc.addLayer(compId, a);
        const int id = doc.comp(compId)->layers.first().id;
        doc.moveLayers(compId, { id }, 5, -1);
        const Layer* moved = doc.comp(compId)->layer(id);
        QCOMPARE(moved->start, 15.0);
    }

    void snapping()
    {
        Document doc;
        const QString compId = doc.addComposition();
        Layer a;
        a.start = 30;
        a.duration = 10;
        doc.addLayer(compId, a);
        const double snapped = doc.snapFrame(compId, 30.6, {}, 1.0);
        QVERIFY(qFuzzyCompare(snapped, 30.0));
        QCOMPARE(doc.snapFrame(compId, 32.5, {}, 1.0), 32.5);
    }

    void undoRedo()
    {
        Document doc;
        const QString compId = doc.addComposition();
        Layer a;
        doc.addLayer(compId, a);
        QCOMPARE(doc.comp(compId)->layers.size(), 1);
        doc.undoStack().undo();
        QCOMPARE(doc.comp(compId)->layers.size(), 0);
        doc.undoStack().redo();
        QCOMPARE(doc.comp(compId)->layers.size(), 1);
    }
};

QTEST_MAIN(TestTimeline)
#include "tst_timeline.moc"
