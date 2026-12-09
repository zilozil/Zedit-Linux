#include "Model.h"

namespace zedit {

const char* layerTypeToString(LayerType type)
{
    switch (type) {
    case LayerType::Video: return "video";
    case LayerType::Image: return "image";
    case LayerType::Audio: return "audio";
    case LayerType::Text: return "text";
    case LayerType::Shape: return "shape";
    case LayerType::Solid: return "solid";
    case LayerType::Adjustment: return "adjustment";
    case LayerType::Camera: return "camera";
    case LayerType::PreComp: return "precomp";
    }
    return "solid";
}

LayerType layerTypeFromString(const QString& name)
{
    if (name == QLatin1String("video")) return LayerType::Video;
    if (name == QLatin1String("image")) return LayerType::Image;
    if (name == QLatin1String("audio")) return LayerType::Audio;
    if (name == QLatin1String("text")) return LayerType::Text;
    if (name == QLatin1String("shape")) return LayerType::Shape;
    if (name == QLatin1String("adjustment")) return LayerType::Adjustment;
    if (name == QLatin1String("camera")) return LayerType::Camera;
    if (name == QLatin1String("precomp")) return LayerType::PreComp;
    return LayerType::Solid;
}

QJsonObject TextStyleData::toJson() const
{
    QJsonObject o;
    o.insert("text", text);
    o.insert("font", fontFamily);
    o.insert("size", fontSize);
    o.insert("bold", bold);
    o.insert("italic", italic);
    o.insert("tracking", tracking);
    o.insert("lineHeight", lineHeight);
    o.insert("fill", Serialization::colorToJson(fillColor));
    o.insert("strokeColor", Serialization::colorToJson(strokeColor));
    o.insert("strokeWidth", strokeWidth);
    o.insert("shadow", shadow);
    o.insert("shadowColor", Serialization::colorToJson(shadowColor));
    o.insert("shadowOffset", Serialization::pointToJson(shadowOffset));
    o.insert("shadowBlur", shadowBlur);
    o.insert("gradientFill", gradientFill);
    o.insert("gradientStart", Serialization::colorToJson(gradientStart));
    o.insert("gradientEnd", Serialization::colorToJson(gradientEnd));
    o.insert("gradientStartPoint", Serialization::pointToJson(gradientStartPoint));
    o.insert("gradientEndPoint", Serialization::pointToJson(gradientEndPoint));
    o.insert("perCharPosition", perCharPosition);
    o.insert("perCharOpacity", perCharOpacity);
    o.insert("perCharRotation", perCharRotation);
    o.insert("stagger", stagger);
    return o;
}

TextStyleData TextStyleData::fromJson(const QJsonObject& o)
{
    TextStyleData s;
    s.text = o.value("text").toString();
    s.fontFamily = o.value("font").toString(s.fontFamily);
    s.fontSize = o.value("size").toDouble(s.fontSize);
    s.bold = o.value("bold").toBool(false);
    s.italic = o.value("italic").toBool(false);
    s.tracking = o.value("tracking").toDouble();
    s.lineHeight = o.value("lineHeight").toDouble(s.lineHeight);
    s.fillColor = Serialization::colorFromJson(o.value("fill"), s.fillColor);
    s.strokeColor = Serialization::colorFromJson(o.value("strokeColor"), s.strokeColor);
    s.strokeWidth = o.value("strokeWidth").toDouble();
    s.shadow = o.value("shadow").toBool(false);
    s.shadowColor = Serialization::colorFromJson(o.value("shadowColor"), s.shadowColor);
    s.shadowOffset = Serialization::pointFromJson(o.value("shadowOffset"), s.shadowOffset);
    s.shadowBlur = o.value("shadowBlur").toDouble(s.shadowBlur);
    s.gradientFill = o.value("gradientFill").toBool(false);
    s.gradientStart = Serialization::colorFromJson(o.value("gradientStart"), s.gradientStart);
    s.gradientEnd = Serialization::colorFromJson(o.value("gradientEnd"), s.gradientEnd);
    s.gradientStartPoint = Serialization::pointFromJson(o.value("gradientStartPoint"), s.gradientStartPoint);
    s.gradientEndPoint = Serialization::pointFromJson(o.value("gradientEndPoint"), s.gradientEndPoint);
    s.perCharPosition = o.value("perCharPosition").toDouble();
    s.perCharOpacity = o.value("perCharOpacity").toDouble(s.perCharOpacity);
    s.perCharRotation = o.value("perCharRotation").toDouble();
    s.stagger = o.value("stagger").toDouble();
    return s;
}

QJsonObject ShapeData::toJson() const
{
    static const char* kindNames[] = {"rectangle", "ellipse", "polygon", "star", "pen"};
    static const char* fillNames[] = {"solid", "linear-gradient", "radial-gradient"};
    static const char* boolNames[] = {"none", "union", "subtract", "intersect", "difference"};
    QJsonObject o;
    o.insert("kind", kindNames[int(kind)]);
    o.insert("size", Serialization::sizeToJson(size));
    o.insert("cornerRadius", cornerRadius);
    o.insert("sides", sides);
    o.insert("innerRadius", innerRadius);
    o.insert("penPath", penPath);
    o.insert("boolOp", boolNames[int(boolOp)]);
    o.insert("fillKind", fillNames[int(fillKind)]);
    o.insert("fillColor", Serialization::colorToJson(fillColor));
    o.insert("gradientStart", Serialization::colorToJson(gradientStart));
    o.insert("gradientEnd", Serialization::colorToJson(gradientEnd));
    o.insert("gradientStartPoint", Serialization::pointToJson(gradientStartPoint));
    o.insert("gradientEndPoint", Serialization::pointToJson(gradientEndPoint));
    o.insert("stroke", stroke);
    o.insert("strokeColor", Serialization::colorToJson(strokeColor));
    return o;
}

ShapeData ShapeData::fromJson(const QJsonObject& o)
{
    ShapeData s;
    const QString kind = o.value("kind").toString();
    if (kind == QLatin1String("ellipse")) s.kind = Kind::Ellipse;
    else if (kind == QLatin1String("polygon")) s.kind = Kind::Polygon;
    else if (kind == QLatin1String("star")) s.kind = Kind::Star;
    else if (kind == QLatin1String("pen")) s.kind = Kind::Pen;
    s.size = Serialization::sizeFromJson(o.value("size"), s.size);
    s.cornerRadius = o.value("cornerRadius").toDouble();
    s.sides = o.value("sides").toInt(s.sides);
    s.innerRadius = o.value("innerRadius").toDouble(s.innerRadius);
    s.penPath = o.value("penPath").toString();
    const QString bop = o.value("boolOp").toString();
    if (bop == QLatin1String("union")) s.boolOp = BooleanOp::Union;
    else if (bop == QLatin1String("subtract")) s.boolOp = BooleanOp::Subtract;
    else if (bop == QLatin1String("intersect")) s.boolOp = BooleanOp::Intersect;
    else if (bop == QLatin1String("difference")) s.boolOp = BooleanOp::Difference;
    const QString fk = o.value("fillKind").toString();
    if (fk == QLatin1String("linear-gradient")) s.fillKind = FillKind::LinearGradient;
    else if (fk == QLatin1String("radial-gradient")) s.fillKind = FillKind::RadialGradient;
    s.fillColor = Serialization::colorFromJson(o.value("fillColor"), s.fillColor);
    s.gradientStart = Serialization::colorFromJson(o.value("gradientStart"), s.gradientStart);
    s.gradientEnd = Serialization::colorFromJson(o.value("gradientEnd"), s.gradientEnd);
    s.gradientStartPoint = Serialization::pointFromJson(o.value("gradientStartPoint"), s.gradientStartPoint);
    s.gradientEndPoint = Serialization::pointFromJson(o.value("gradientEndPoint"), s.gradientEndPoint);
    s.stroke = o.value("stroke").toDouble();
    s.strokeColor = Serialization::colorFromJson(o.value("strokeColor"), s.strokeColor);
    return s;
}

QJsonObject AudioProperties::toJson() const
{
    QJsonObject o;
    o.insert("volume", volume);
    o.insert("pan", pan);
    o.insert("fadeIn", fadeIn);
    o.insert("fadeOut", fadeOut);
    o.insert("mute", mute);
    return o;
}

AudioProperties AudioProperties::fromJson(const QJsonObject& o)
{
    AudioProperties a;
    a.volume = o.value("volume").toDouble(a.volume);
    a.pan = o.value("pan").toDouble();
    a.fadeIn = o.value("fadeIn").toDouble();
    a.fadeOut = o.value("fadeOut").toDouble();
    a.mute = o.value("mute").toBool(false);
    return a;
}

QJsonObject ClipMedia::toJson() const
{
    QJsonObject o;
    o.insert("path", path);
    o.insert("name", name);
    o.insert("type", type);
    o.insert("duration", duration);
    o.insert("width", width);
    o.insert("height", height);
    o.insert("fps", fps);
    o.insert("hasAudio", hasAudio);
    o.insert("hasVideo", hasVideo);
    return o;
}

ClipMedia ClipMedia::fromJson(const QJsonObject& o)
{
    ClipMedia m;
    m.path = o.value("path").toString();
    m.name = o.value("name").toString();
    m.type = o.value("type").toString();
    m.duration = o.value("duration").toDouble();
    m.width = o.value("width").toInt();
    m.height = o.value("height").toInt();
    m.fps = o.value("fps").toDouble();
    m.hasAudio = o.value("hasAudio").toBool(false);
    m.hasVideo = o.value("hasVideo").toBool(false);
    return m;
}

void Layer::ensureTransformProps()
{
    if (!transform.contains(QStringLiteral("position")))
        transform.insert(QStringLiteral("position"), KeyframeTrack(QPointF(0, 0), KeyframeTrack::Interp::Point));
    if (!transform.contains(QStringLiteral("scale")))
        transform.insert(QStringLiteral("scale"), KeyframeTrack(100.0, KeyframeTrack::Interp::Double));
    if (!transform.contains(QStringLiteral("rotation")))
        transform.insert(QStringLiteral("rotation"), KeyframeTrack(0.0, KeyframeTrack::Interp::Double));
    if (!transform.contains(QStringLiteral("anchor")))
        transform.insert(QStringLiteral("anchor"), KeyframeTrack(QPointF(0, 0), KeyframeTrack::Interp::Point));
    if (!transform.contains(QStringLiteral("opacity")))
        transform.insert(QStringLiteral("opacity"), KeyframeTrack(100.0, KeyframeTrack::Interp::Double));
    if (!transform.contains(QStringLiteral("skew")))
        transform.insert(QStringLiteral("skew"), KeyframeTrack(0.0, KeyframeTrack::Interp::Double));
    if (type == LayerType::Camera || type == LayerType::PreComp) {
        if (!transform.contains(QStringLiteral("zoom")))
            transform.insert(QStringLiteral("zoom"), KeyframeTrack(100.0, KeyframeTrack::Interp::Double));
    }
    if (type == LayerType::Audio || type == LayerType::Video) {
        if (!transform.contains(QStringLiteral("volume")))
            transform.insert(QStringLiteral("volume"), KeyframeTrack(100.0, KeyframeTrack::Interp::Double));
        if (!transform.contains(QStringLiteral("pan")))
            transform.insert(QStringLiteral("pan"), KeyframeTrack(0.0, KeyframeTrack::Interp::Double));
    }
}

KeyframeTrack& Layer::prop(const QString& name)
{
    return transform[name];
}

const KeyframeTrack* Layer::findProp(const QString& name) const
{
    const auto it = transform.constFind(name);
    return it == transform.constEnd() ? nullptr : &it.value();
}

QVariant Layer::value(const QString& name, double frame) const
{
    const auto it = transform.constFind(name);
    return it == transform.constEnd() ? QVariant() : it->sample(frame);
}

QJsonObject Layer::toJson() const
{
    QJsonObject o;
    o.insert("id", id);
    o.insert("type", layerTypeToString(type));
    o.insert("name", name);
    o.insert("start", start);
    o.insert("duration", duration);
    o.insert("inPoint", inPoint);
    o.insert("speed", speed);
    o.insert("parentId", parentId);
    o.insert("blend", blendModeToString(blend));
    o.insert("matte", matteTypeToString(matte));
    o.insert("solo", solo);
    o.insert("locked", locked);
    o.insert("visible", visible);
    o.insert("audioDetached", audioDetached);
    o.insert("source", sourcePath);
    o.insert("solidColor", Serialization::colorToJson(solidColor));
    o.insert("preCompId", preCompId);
    QJsonObject t;
    for (auto it = transform.constBegin(); it != transform.constEnd(); ++it)
        t.insert(it.key(), it->toJson());
    o.insert("transform", t);
    o.insert("audio", audio.toJson());
    if (type == LayerType::Text)
        o.insert("text", textStyle.toJson());
    if (type == LayerType::Shape)
        o.insert("shape", shape.toJson());
    QJsonArray eff;
    for (const EffectInstance& e : effects)
        eff.append(e.toJson());
    o.insert("effects", eff);
    return o;
}

Layer Layer::fromJson(const QJsonObject& o)
{
    Layer l;
    l.id = o.value("id").toInt();
    l.type = layerTypeFromString(o.value("type").toString());
    l.name = o.value("name").toString();
    l.start = o.value("start").toDouble();
    l.duration = o.value("duration").toDouble(5.0);
    l.inPoint = o.value("inPoint").toDouble();
    l.speed = o.value("speed").toDouble(1.0);
    l.parentId = o.value("parentId").toInt();
    l.blend = blendModeFromString(o.value("blend").toString());
    l.matte = matteTypeFromString(o.value("matte").toString());
    l.solo = o.value("solo").toBool(false);
    l.locked = o.value("locked").toBool(false);
    l.visible = o.value("visible").toBool(true);
    l.audioDetached = o.value("audioDetached").toBool(false);
    l.sourcePath = o.value("source").toString();
    l.solidColor = Serialization::colorFromJson(o.value("solidColor"), l.solidColor);
    l.preCompId = o.value("preCompId").toString();
    const QJsonObject t = o.value("transform").toObject();
    for (auto it = t.constBegin(); it != t.constEnd(); ++it)
        l.transform.insert(it.key(), KeyframeTrack::fromJson(it.value().toObject()));
    l.audio = AudioProperties::fromJson(o.value("audio").toObject());
    if (l.type == LayerType::Text)
        l.textStyle = TextStyleData::fromJson(o.value("text").toObject());
    if (l.type == LayerType::Shape)
        l.shape = ShapeData::fromJson(o.value("shape").toObject());
    for (const auto& v : o.value("effects").toArray())
        l.effects.append(EffectInstance::fromJson(v.toObject()));
    return l;
}

QJsonObject Marker::toJson() const
{
    QJsonObject o;
    o.insert("frame", frame);
    o.insert("label", label);
    o.insert("color", Serialization::colorToJson(color));
    return o;
}

Marker Marker::fromJson(const QJsonObject& o)
{
    Marker m;
    m.frame = o.value("frame").toDouble();
    m.label = o.value("label").toString();
    m.color = Serialization::colorFromJson(o.value("color"), m.color);
    return m;
}

Layer* Composition::layer(int id)
{
    for (Layer& l : layers)
        if (l.id == id) return &l;
    return nullptr;
}

const Layer* Composition::layer(int id) const
{
    for (const Layer& l : layers)
        if (l.id == id) return &l;
    return nullptr;
}

void Composition::addLayer(Layer layer)
{
    layers.prepend(std::move(layer));
}

bool Composition::removeLayer(int id)
{
    for (int i = 0; i < layers.size(); ++i) {
        if (layers[i].id == id) {
            layers.removeAt(i);
            return true;
        }
    }
    return false;
}

QJsonObject Composition::toJson() const
{
    QJsonObject o;
    o.insert("id", id);
    o.insert("name", name);
    o.insert("width", width);
    o.insert("height", height);
    o.insert("fps", fps);
    o.insert("duration", duration);
    o.insert("background", Serialization::colorToJson(backgroundColor));
    QJsonObject mb;
    mb.insert("enabled", motionBlur.enabled);
    mb.insert("shutterAngle", motionBlur.shutterAngle);
    mb.insert("samples", motionBlur.samples);
    o.insert("motionBlur", mb);
    QJsonArray arr;
    for (const Layer& l : layers)
        arr.append(l.toJson());
    o.insert("layers", arr);
    QJsonArray mk;
    for (const Marker& m : markers)
        mk.append(m.toJson());
    o.insert("markers", mk);
    return o;
}

Composition Composition::fromJson(const QJsonObject& o)
{
    Composition c;
    c.id = o.value("id").toString();
    c.name = o.value("name").toString();
    c.width = o.value("width").toInt(c.width);
    c.height = o.value("height").toInt(c.height);
    c.fps = o.value("fps").toDouble(c.fps);
    c.duration = o.value("duration").toDouble(c.duration);
    c.backgroundColor = Serialization::colorFromJson(o.value("background"), c.backgroundColor);
    const QJsonObject mb = o.value("motionBlur").toObject();
    c.motionBlur.enabled = mb.value("enabled").toBool(false);
    c.motionBlur.shutterAngle = mb.value("shutterAngle").toDouble(180.0);
    c.motionBlur.samples = mb.value("samples").toInt(8);
    for (const auto& v : o.value("layers").toArray())
        c.layers.append(Layer::fromJson(v.toObject()));
    for (const auto& v : o.value("markers").toArray())
        c.markers.append(Marker::fromJson(v.toObject()));
    return c;
}

Composition* Project::composition(const QString& id)
{
    for (Composition& c : compositions)
        if (c.id == id) return &c;
    return nullptr;
}

const Composition* Project::composition(const QString& id) const
{
    for (const Composition& c : compositions)
        if (c.id == id) return &c;
    return nullptr;
}

QString Project::addComposition(Composition comp)
{
    if (comp.id.isEmpty()) {
        quint32 n = quint32(compositions.size()) + 1;
        comp.id = QStringLiteral("comp%1").arg(n);
        while (composition(comp.id))
            comp.id = QStringLiteral("comp%1").arg(++n);
    }
    compositions.append(std::move(comp));
    if (mainCompositionId.isEmpty())
        mainCompositionId = compositions.last().id;
    return compositions.last().id;
}

QJsonObject Project::toJson() const
{
    QJsonObject o;
    o.insert("schemaVersion", ZEDIT_SCHEMA_VERSION);
    o.insert("application", QStringLiteral("zedit"));
    o.insert("name", name);
    o.insert("mainComposition", mainCompositionId);
    QJsonArray mediaArr;
    for (const ClipMedia& m : media)
        mediaArr.append(m.toJson());
    o.insert("media", mediaArr);
    QJsonArray comps;
    for (const Composition& c : compositions)
        comps.append(c.toJson());
    o.insert("compositions", comps);
    return o;
}

Project Project::fromJson(const QJsonObject& o)
{
    Project p;
    p.name = o.value("name").toString(p.name);
    p.mainCompositionId = o.value("mainComposition").toString();
    for (const auto& v : o.value("media").toArray())
        p.media.append(ClipMedia::fromJson(v.toObject()));
    for (const auto& v : o.value("compositions").toArray())
        p.compositions.append(Composition::fromJson(v.toObject()));
    if (!p.compositions.isEmpty() && p.mainCompositionId.isEmpty())
        p.mainCompositionId = p.compositions.first().id;
    return p;
}

} // namespace zedit
