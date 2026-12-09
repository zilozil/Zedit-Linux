#include "Effect.h"

namespace zedit {

EffectRegistry& EffectRegistry::instance()
{
    static EffectRegistry reg;
    static bool init = false;
    if (!init) {
        init = true;
        reg.registerBuiltins();
    }
    return reg;
}

void EffectRegistry::registerEffect(EffectDef def)
{
    const QString id = def.id;
    const int existing = m_index.value(id, -1);
    if (existing >= 0) {
        m_effects[existing] = std::move(def);
        return;
    }
    m_index.insert(id, m_effects.size());
    m_effects.append(std::move(def));
}

const EffectDef* EffectRegistry::effect(const QString& id) const
{
    const int i = m_index.value(id, -1);
    return i >= 0 ? &m_effects[i] : nullptr;
}

QVector<const EffectDef*> EffectRegistry::byCategory(const QString& category) const
{
    QVector<const EffectDef*> out;
    for (const EffectDef& e : m_effects)
        if (e.category == category) out.append(&e);
    return out;
}

EffectInstance::EffectInstance(const QString& id)
    : defId(id)
{
    if (const EffectDef* def = EffectRegistry::instance().effect(id)) {
        for (const ParamDef& p : def->params) {
            KeyframeTrack track;
            if (p.type == ParamType::Color)
                track = KeyframeTrack(QColor(p.defaultColor), KeyframeTrack::Interp::Color);
            else if (p.type == ParamType::Point)
                track = KeyframeTrack(QPointF(p.defaultValue, p.defaultValue), KeyframeTrack::Interp::Point);
            else if (p.type == ParamType::Bool)
                track = KeyframeTrack(p.defaultValue != 0.0, KeyframeTrack::Interp::Bool);
            else if (p.type == ParamType::Enum || p.type == ParamType::String)
                track = KeyframeTrack(p.type == ParamType::Enum && !p.enumValues.isEmpty()
                        ? QVariant(p.enumValues.first())
                        : QVariant(QString::number(p.defaultValue)),
                    KeyframeTrack::Interp::String);
            else
                track = KeyframeTrack(p.defaultValue, KeyframeTrack::Interp::Double);
            params.insert(p.name, std::move(track));
        }
    }
}

const EffectDef* EffectInstance::def() const
{
    return EffectRegistry::instance().effect(defId);
}

QVariant EffectInstance::value(const QString& param, double frame) const
{
    const auto it = params.constFind(param);
    return it == params.constEnd() ? QVariant() : it->sample(frame);
}

void EffectInstance::setValue(const QString& param, const QVariant& value)
{
    auto& t = track(param);
    t.setStatic(value);
}

KeyframeTrack& EffectInstance::track(const QString& param)
{
    return params[param];
}

const KeyframeTrack* EffectInstance::findTrack(const QString& param) const
{
    const auto it = params.constFind(param);
    return it == params.constEnd() ? nullptr : &it.value();
}

QJsonObject EffectInstance::toJson() const
{
    QJsonObject obj;
    obj.insert("id", defId);
    obj.insert("enabled", enabled);
    QJsonObject p;
    for (auto it = params.constBegin(); it != params.constEnd(); ++it)
        p.insert(it.key(), it->toJson());
    obj.insert("params", p);
    return obj;
}

EffectInstance EffectInstance::fromJson(const QJsonObject& obj)
{
    EffectInstance inst(obj.value("id").toString());
    inst.enabled = obj.value("enabled").toBool(true);
    const QJsonObject p = obj.value("params").toObject();
    for (auto it = p.constBegin(); it != p.constEnd(); ++it) {
        if (!inst.params.contains(it.key()))
            continue;
        inst.params[it.key()] = KeyframeTrack::fromJson(it.value().toObject());
    }
    return inst;
}

QJsonObject EffectPreset::toJson() const
{
    QJsonObject obj;
    obj.insert("name", name);
    QJsonArray arr;
    for (const EffectInstance& e : effects)
        arr.append(e.toJson());
    obj.insert("effects", arr);
    return obj;
}

EffectPreset EffectPreset::fromJson(const QJsonObject& obj)
{
    EffectPreset preset;
    preset.name = obj.value("name").toString();
    for (const auto& v : obj.value("effects").toArray())
        preset.effects.append(EffectInstance::fromJson(v.toObject()));
    return preset;
}

} // namespace zedit
