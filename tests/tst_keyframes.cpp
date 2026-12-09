#include "core/Document.h"
#include "core/Easing.h"
#include "core/Expressions.h"
#include "core/Keyframe.h"

#include <QColor>
#include <QPointF>
#include <QtTest>

using namespace zedit;

class TestKeyframes : public QObject {
    Q_OBJECT

private slots:
    void staticValue()
    {
        KeyframeTrack track(42.0);
        QCOMPARE(track.sample(0.0).toDouble(), 42.0);
        QCOMPARE(track.sample(100.0).toDouble(), 42.0);
        QVERIFY(!track.isAnimated());
    }

    void linearInterpolation()
    {
        KeyframeTrack track;
        track.insertKey(0, 0.0);
        track.setEasing(0, EasingType::Linear);
        track.insertKey(10, 10.0);
        track.setEasing(10, EasingType::Linear);
        QCOMPARE(track.sample(0.0).toDouble(), 0.0);
        QCOMPARE(track.sample(5.0).toDouble(), 5.0);
        QCOMPARE(track.sample(10.0).toDouble(), 10.0);
        QCOMPARE(track.sample(-5.0).toDouble(), 0.0);
        QCOMPARE(track.sample(20.0).toDouble(), 10.0);
    }

    void easeInOutSlowerAtMidpoint()
    {
        KeyframeTrack track;
        track.insertKey(0, 0.0);
        track.setEasing(0, EasingType::EaseInOut);
        track.insertKey(10, 10.0);
        const double mid = track.sample(5.0).toDouble();
        QVERIFY(mid > 4.0 && mid < 6.0);
    }

    void hold()
    {
        KeyframeTrack track;
        track.insertKey(0, 1.0);
        track.setEasing(0, EasingType::Hold);
        track.insertKey(10, 2.0);
        QCOMPARE(track.sample(9.9).toDouble(), 1.0);
        QCOMPARE(track.sample(10.0).toDouble(), 2.0);
    }

    void customBezier()
    {
        const double eased = easeValue(0.5, EasingType::CustomBezier, { {0.2, 0.0}, {0.8, 1.0} });
        QVERIFY(eased > 0.3 && eased < 0.7);
        QCOMPARE(easeValue(0.0, EasingType::CustomBezier, { {0.2, 0.0}, {0.8, 1.0} }), 0.0);
        QCOMPARE(easeValue(1.0, EasingType::CustomBezier, { {0.2, 0.0}, {0.8, 1.0} }), 1.0);
    }

    void pointInterpolation()
    {
        KeyframeTrack track(QVariant(), KeyframeTrack::Interp::Point);
        track.insertKey(0, QPointF(0, 0));
        track.insertKey(10, QPointF(100, 50));
        const QVariant v = track.sample(5.0);
        const QPointF p = v.toPointF();
        QCOMPARE(p.x(), 50.0);
        QCOMPARE(p.y(), 25.0);
    }

    void colorInterpolation()
    {
        KeyframeTrack track(QVariant(), KeyframeTrack::Interp::Color);
        track.insertKey(0, QColor(0, 0, 0));
        track.insertKey(10, QColor(100, 200, 50));
        const QColor c = track.sample(5.0).value<QColor>();
        QCOMPARE(c.red(), 50);
        QCOMPARE(c.green(), 100);
    }

    void replaceKeyAtSameFrame()
    {
        KeyframeTrack track;
        track.insertKey(5, 1.0);
        track.insertKey(5, 2.0);
        QCOMPARE(track.keyframes().size(), 1);
        QCOMPARE(track.sample(5.0).toDouble(), 2.0);
    }

    void removeKeyframe()
    {
        KeyframeTrack track;
        track.insertKey(0, 1.0);
        track.insertKey(10, 2.0);
        QVERIFY(track.removeKey(10));
        QCOMPARE(track.keyframes().size(), 1);
        QVERIFY(track.removeKey(0));
        QVERIFY(!track.isAnimated());
        QCOMPARE(track.sample(5.0).toDouble(), 1.0);
    }

    void trackJsonRoundTrip()
    {
        KeyframeTrack track;
        track.insertKey(0, 0.5);
        track.setEasing(0, EasingType::Linear);
        track.insertKey(20, 9.5);
        track.setEasing(20, EasingType::CustomBezier, {{0.1, 0.2}, {0.3, 0.4}});
        track.setExpression(QStringLiteral("value * 2"));
        const KeyframeTrack restored = KeyframeTrack::fromJson(track.toJson());
        QCOMPARE(restored.keyframes().size(), 2);
        QVERIFY(qAbs(restored.sample(10.0).toDouble() - 5.0) < 0.01);
        QCOMPARE(restored.keyframes()[1].handles.outControl, QPointF(0.1, 0.2));
        QVERIFY(restored.hasExpression());
        QCOMPARE(restored.expression(), QStringLiteral("value * 2"));
    }

    void expressionEvaluation()
    {
        Expressions expr;
        expr.setTime(1.0, 30.0, 30.0);
        expr.setVariable(QStringLiteral("value"), 3.0);
        bool ok = false;
        const QVariant result = expr.evaluate(QStringLiteral("value * 2 + frame / 30"), &ok);
        QVERIFY(ok);
        QCOMPARE(result.toDouble(), 7.0);
    }

    void expressionRejectsDisallowed()
    {
        Expressions expr;
        bool ok = true;
        expr.evaluate(QStringLiteral("while (true) {}"), &ok);
        QVERIFY(!ok);
    }

    void layerPropKeyframing()
    {
        Document doc;
        const QString compId = doc.addComposition();
        Layer a;
        doc.addLayer(compId, a);
        const int id = doc.comp(compId)->layers.first().id;
        doc.setLayerProp(compId, id, QStringLiteral("opacity"), 0.0, 0, true);
        doc.setLayerProp(compId, id, QStringLiteral("opacity"), 100.0, 30, true);
        const Layer* layer = doc.comp(compId)->layer(id);
        const KeyframeTrack* track = layer->findProp(QStringLiteral("opacity"));
        QVERIFY(track);
        QVERIFY(track->isAnimated());
        QCOMPARE(track->sample(15.0).toDouble(), 50.0);
    }
};

QTEST_MAIN(TestKeyframes)
#include "tst_keyframes.moc"
