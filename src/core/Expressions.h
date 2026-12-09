#pragma once

#include <QHash>
#include <QString>
#include <QVariant>
#include <functional>

namespace zedit {

class Expressions {
public:
    using FunctionMap = QHash<QString, std::function<QVariant(const QVector<QVariant>&)>>;

    Expressions();
    explicit Expressions(FunctionMap extraFunctions);

    void setVariable(const QString& name, QVariant value);
    void setTime(double seconds, double frame, double fps);

    QVariant evaluate(const QString& source, bool* ok = nullptr) const;
    QString lastError() const { return m_lastError; }

    static const FunctionMap& builtinFunctions();

private:
    friend class Parser;
    mutable QString m_lastError;
    QHash<QString, QVariant> m_vars;
    FunctionMap m_functions;
};

} // namespace zedit
