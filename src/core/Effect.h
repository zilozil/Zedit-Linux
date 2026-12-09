#pragma once

#include "Keyframe.h"
#include "Serialization.h"

#include <QHash>
#include <QJsonObject>
#include <QString>
#include <QVariant>
#include <QVector>

namespace zedit {

enum class ParamType { Number, Color, Point, Bool, Enum, String };

struct ParamDef {
    QString name;
    QString label;
    ParamType type = ParamType::Number;
    double min = 0.0;
    double max = 100.0;
    double defaultValue = 0.0;
    QString defaultColor{QStringLiteral("#ffffffff")};
    QStringList enumValues;
    bool keyframable = true;
};

struct EffectDef {
    QString id;
    QString label;
    QString category;
    QString shader;
    bool rendersContent = false;
    QVector<ParamDef> params;

    const ParamDef* param(const QString& name) const
    {
        for (const ParamDef& p : params)
            if (p.name == name) return &p;
        return nullptr;
    }
};

class EffectRegistry {
public:
    static EffectRegistry& instance();

    void registerEffect(EffectDef def);
    const EffectDef* effect(const QString& id) const;
    const QVector<EffectDef>& all() const { return m_effects; }
    QVector<const EffectDef*> byCategory(const QString& category) const;

private:
    QVector<EffectDef> m_effects;
    QHash<QString, int> m_index;
    void registerBuiltins();
};

class EffectInstance {
public:
    QString defId;
    bool enabled = true;
    QHash<QString, KeyframeTrack> params;

    EffectInstance() = default;
    explicit EffectInstance(const QString& id);

    const EffectDef* def() const;
    QVariant value(const QString& param, double frame) const;
    void setValue(const QString& param, const QVariant& value);
    KeyframeTrack& track(const QString& param);
    const KeyframeTrack* findTrack(const QString& param) const;

    QJsonObject toJson() const;
    static EffectInstance fromJson(const QJsonObject& obj);
    bool operator==(const EffectInstance&) const = default;
};

struct EffectPreset {
    QString name;
    QVector<EffectInstance> effects;
    QJsonObject toJson() const;
    static EffectPreset fromJson(const QJsonObject& obj);
};

} // namespace zedit
