#pragma once

#include "Effect.h"
#include "Keyframe.h"
#include "Serialization.h"

#include <QJsonObject>
#include <QString>
#include <QVector>

namespace zedit {

enum class LayerType { Video, Image, Audio, Text, Shape, Solid, Adjustment, Camera, PreComp };

const char* layerTypeToString(LayerType type);
LayerType layerTypeFromString(const QString& name);

struct TextStyleData {
    QString text;
    QString fontFamily{QStringLiteral("Sans Serif")};
    double fontSize = 64.0;
    bool bold = false;
    bool italic = false;
    double tracking = 0.0;
    double lineHeight = 1.2;
    QColor fillColor{255, 255, 255, 255};
    QColor strokeColor{0, 0, 0, 255};
    double strokeWidth = 0.0;
    bool shadow = false;
    QColor shadowColor{0, 0, 0, 160};
    QPointF shadowOffset{3, 3};
    double shadowBlur = 4.0;
    bool gradientFill = false;
    QColor gradientStart{255, 255, 255, 255};
    QColor gradientEnd{128, 128, 255, 255};
    QPointF gradientStartPoint{0, 0};
    QPointF gradientEndPoint{0, 100};
    double perCharPosition = 0.0;
    double perCharOpacity = 100.0;
    double perCharRotation = 0.0;
    double stagger = 0.0;

    QJsonObject toJson() const;
    static TextStyleData fromJson(const QJsonObject& obj);
    bool operator==(const TextStyleData&) const = default;
};

struct ShapeData {
    enum class Kind { Rectangle, Ellipse, Polygon, Star, Pen };
    enum class FillKind { Solid, LinearGradient, RadialGradient };
    enum class BooleanOp { None, Union, Subtract, Intersect, Difference };

    Kind kind = Kind::Rectangle;
    QSizeF size{200, 200};
    double cornerRadius = 0.0;
    int sides = 5;
    double innerRadius = 50.0;
    QString penPath;
    BooleanOp boolOp = BooleanOp::None;
    FillKind fillKind = FillKind::Solid;
    QColor fillColor{255, 255, 255, 255};
    QColor gradientStart{255, 255, 255, 255};
    QColor gradientEnd{64, 64, 255, 255};
    QPointF gradientStartPoint{0, 0};
    QPointF gradientEndPoint{0, 200};
    double stroke = 0.0;
    QColor strokeColor{0, 0, 0, 255};

    QJsonObject toJson() const;
    static ShapeData fromJson(const QJsonObject& obj);
    bool operator==(const ShapeData&) const = default;
};

struct AudioProperties {
    double volume = 1.0;
    double pan = 0.0;
    double fadeIn = 0.0;
    double fadeOut = 0.0;
    bool mute = false;

    QJsonObject toJson() const;
    static AudioProperties fromJson(const QJsonObject& obj);
    bool operator==(const AudioProperties&) const = default;
};

struct ClipMedia {
    QString path;
    QString name;
    QString type;
    double duration = 0.0;
    int width = 0;
    int height = 0;
    double fps = 0.0;
    bool hasAudio = false;
    bool hasVideo = false;

    QJsonObject toJson() const;
    static ClipMedia fromJson(const QJsonObject& obj);
    bool operator==(const ClipMedia&) const = default;
};

class Layer {
public:
    int id = 0;
    LayerType type = LayerType::Solid;
    QString name;
    double start = 0.0;
    double duration = 5.0;
    double inPoint = 0.0;
    double speed = 1.0;
    int parentId = 0;
    BlendMode blend = BlendMode::Normal;
    MatteType matte = MatteType::None;
    bool solo = false;
    bool locked = false;
    bool visible = true;
    bool audioDetached = false;
    QString sourcePath;
    QColor solidColor{128, 128, 128, 255};
    QString preCompId;

    QHash<QString, KeyframeTrack> transform;
    AudioProperties audio;
    TextStyleData textStyle;
    ShapeData shape;
    QVector<EffectInstance> effects;

    KeyframeTrack& prop(const QString& name);
    const KeyframeTrack* findProp(const QString& name) const;
    QVariant value(const QString& name, double frame) const;

    void ensureTransformProps();
    double outPoint() const { return start + duration; }
    bool isActiveAt(double frame) const { return visible && frame >= start && frame < outPoint(); }
    double localTime(double compFrame) const { return (compFrame - start) * speed + inPoint; }

    QJsonObject toJson() const;
    static Layer fromJson(const QJsonObject& obj);
    bool operator==(const Layer&) const = default;
};

struct Marker {
    double frame = 0.0;
    QString label;
    QColor color{255, 200, 60, 255};
    QJsonObject toJson() const;
    static Marker fromJson(const QJsonObject& obj);
    bool operator==(const Marker&) const = default;
};

struct MotionBlurSettings {
    bool enabled = false;
    double shutterAngle = 180.0;
    int samples = 8;
    bool operator==(const MotionBlurSettings&) const = default;
};

class Composition {
public:
    QString id;
    QString name;
    int width = 1920;
    int height = 1080;
    double fps = 30.0;
    double duration = 10.0;
    QColor backgroundColor{0, 0, 0, 255};
    MotionBlurSettings motionBlur;
    QVector<Layer> layers;
    QVector<Marker> markers;

    Layer* layer(int id);
    const Layer* layer(int id) const;
    void addLayer(Layer layer);
    bool removeLayer(int id);

    QJsonObject toJson() const;
    static Composition fromJson(const QJsonObject& obj);
    bool operator==(const Composition&) const = default;
};

class Project {
public:
    QString name{QStringLiteral("Untitled Project")};
    QString savePath;
    QVector<ClipMedia> media;
    QVector<Composition> compositions;
    QString mainCompositionId;

    Composition* composition(const QString& id);
    const Composition* composition(const QString& id) const;
    QString addComposition(Composition comp);

    QJsonObject toJson() const;
    static Project fromJson(const QJsonObject& obj);
    bool operator==(const Project&) const = default;
};

} // namespace zedit
