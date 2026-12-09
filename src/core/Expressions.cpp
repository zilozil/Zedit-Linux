#include "Expressions.h"

#include <QRandomGenerator>
#include <QtMath>

#include <algorithm>
#include <cmath>

namespace zedit {

namespace {

struct Token {
    enum class Kind { Number, String, Ident, Op, LParen, RParen, Comma, Dot, End };
    Kind kind;
    QString text;
    double number = 0.0;
};

class Lexer {
public:
    explicit Lexer(const QString& src) : m_src(src) {}

    QVector<Token> lex(bool* ok)
    {
        QVector<Token> out;
        while (m_pos < m_src.size()) {
            QChar c = m_src[m_pos];
            if (c.isSpace()) {
                ++m_pos;
                continue;
            }
            if (c.isDigit() || (c == u'.' && m_pos + 1 < m_src.size() && m_src[m_pos + 1].isDigit())) {
                int start = m_pos;
                bool dot = false;
                while (m_pos < m_src.size() && (m_src[m_pos].isDigit() || m_src[m_pos] == u'.')) {
                    if (m_src[m_pos] == u'.') {
                        if (dot) break;
                        dot = true;
                    }
                    ++m_pos;
                }
                Token t;
                t.kind = Token::Kind::Number;
                t.number = m_src.mid(start, m_pos - start).toDouble();
                out.append(t);
                continue;
            }
            if (c.isLetter() || c == u'_') {
                int start = m_pos;
                while (m_pos < m_src.size() && (m_src[m_pos].isLetterOrNumber() || m_src[m_pos] == u'_'))
                    ++m_pos;
                Token t;
                t.kind = Token::Kind::Ident;
                t.text = m_src.mid(start, m_pos - start);
                out.append(t);
                continue;
            }
            if (c == u'"' || c == u'\'') {
                const QChar quote = c;
                ++m_pos;
                QString s;
                while (m_pos < m_src.size() && m_src[m_pos] != quote) {
                    if (m_src[m_pos] == u'\\' && m_pos + 1 < m_src.size()) {
                        ++m_pos;
                        s += m_src[m_pos] == u'n' ? QLatin1Char('\n') : m_src[m_pos];
                    } else {
                        s += m_src[m_pos];
                    }
                    ++m_pos;
                }
                if (m_pos >= m_src.size()) {
                    *ok = false;
                    return {};
                }
                ++m_pos;
                Token t;
                t.kind = Token::Kind::String;
                t.text = s;
                out.append(t);
                continue;
            }
            Token t;
            switch (c.unicode()) {
            case '(': t.kind = Token::Kind::LParen; ++m_pos; break;
            case ')': t.kind = Token::Kind::RParen; ++m_pos; break;
            case ',': t.kind = Token::Kind::Comma; ++m_pos; break;
            case '.': t.kind = Token::Kind::Dot; ++m_pos; break;
            default: {
                static const QStringList ops = {
                    QStringLiteral("=="), QStringLiteral("!="), QStringLiteral("<="), QStringLiteral(">="),
                    QStringLiteral("&&"), QStringLiteral("||"), QStringLiteral("+"), QStringLiteral("-"),
                    QStringLiteral("*"), QStringLiteral("/"), QStringLiteral("%"), QStringLiteral("<"),
                    QStringLiteral(">"), QStringLiteral("!"), QStringLiteral("="),
                };
                bool matched = false;
                for (const QString& op : ops) {
                    if (m_src.mid(m_pos, op.size()) == op) {
                        t.kind = Token::Kind::Op;
                        t.text = op;
                        m_pos += op.size();
                        matched = true;
                        break;
                    }
                }
                if (!matched) {
                    *ok = false;
                    return {};
                }
                break;
            }
            }
            out.append(t);
        }
        Token end;
        end.kind = Token::Kind::End;
        out.append(end);
        *ok = true;
        return out;
    }

private:
    QString m_src;
    int m_pos = 0;
};

} // namespace

class Parser {
public:
    Parser(QVector<Token> tokens, const Expressions& env)
        : m_tokens(std::move(tokens)), m_env(env) {}

    QVariant parse(bool* ok)
    {
        QVariant v = parseTernary();
        if (!m_error.isEmpty() || peek().kind != Token::Kind::End) {
            *ok = false;
            return {};
        }
        *ok = true;
        return v;
    }

private:
    const Token& peek() const { return m_tokens[m_pos]; }
    const Token& next() { return m_tokens[m_pos++]; }
    bool acceptOp(const QString& op)
    {
        if (peek().kind == Token::Kind::Op && peek().text == op) {
            ++m_pos;
            return true;
        }
        return false;
    }

    QVariant parseTernary()
    {
        QVariant cond = parseBinary(0);
        if (m_error.isEmpty() && acceptOp(QStringLiteral("?"))) {
            QVariant a = parseTernary();
            if (!acceptOp(QStringLiteral(":"))) {
                m_error = QStringLiteral("expected ':'");
                return {};
            }
            QVariant b = parseTernary();
            return cond.toBool() ? a : b;
        }
        return cond;
    }

    QVariant parseBinary(int level)
    {
        static const QVector<QStringList> levels = {
            {QStringLiteral("||")},
            {QStringLiteral("&&")},
            {QStringLiteral("=="), QStringLiteral("!=")},
            {QStringLiteral("<"), QStringLiteral(">"), QStringLiteral("<="), QStringLiteral(">=")},
            {QStringLiteral("+"), QStringLiteral("-")},
            {QStringLiteral("*"), QStringLiteral("/"), QStringLiteral("%")},
        };
        if (level >= levels.size())
            return parseUnary();
        QVariant left = parseBinary(level + 1);
        while (m_error.isEmpty()) {
            bool matched = false;
            for (const QString& op : levels[level]) {
                if (!acceptOp(op))
                    continue;
                QVariant right = parseBinary(level + 1);
                left = applyBinary(op, left, right);
                matched = true;
                break;
            }
            if (!matched)
                break;
        }
        return left;
    }

    QVariant parseUnary()
    {
        if (acceptOp(QStringLiteral("-"))) {
            QVariant v = parseUnary();
            return -v.toDouble();
        }
        if (acceptOp(QStringLiteral("!")))
            return !parseUnary().toBool();
        return parsePrimary();
    }

    QVariant parsePrimary()
    {
        Token t = next();
        switch (t.kind) {
        case Token::Kind::Number:
            return t.number;
        case Token::Kind::String:
            return t.text;
        case Token::Kind::LParen: {
            QVariant v = parseTernary();
            if (!acceptRParen())
                m_error = QStringLiteral("expected ')'");
            return v;
        }
        case Token::Kind::Ident: {
            if (peek().kind == Token::Kind::LParen)
                return callFunction(t.text);
            if (peek().kind == Token::Kind::Dot)
                return memberAccess(t.text);
            if (m_env.m_vars.contains(t.text))
                return m_env.m_vars.value(t.text);
            m_error = QStringLiteral("unknown identifier '%1'").arg(t.text);
            return {};
        }
        default:
            m_error = QStringLiteral("unexpected token");
            return {};
        }
    }

    bool acceptRParen()
    {
        if (peek().kind == Token::Kind::RParen) {
            ++m_pos;
            return true;
        }
        return false;
    }

    QVariant callFunction(const QString& name)
    {
        ++m_pos;
        QVector<QVariant> args;
        if (peek().kind != Token::Kind::RParen) {
            args.append(parseTernary());
            while (peek().kind == Token::Kind::Comma) {
                ++m_pos;
                args.append(parseTernary());
            }
        }
        if (!acceptRParen()) {
            m_error = QStringLiteral("expected ')' after arguments");
            return {};
        }
        const auto fn = m_env.m_functions.constFind(name);
        if (fn == m_env.m_functions.cend()) {
            m_error = QStringLiteral("unknown function '%1'").arg(name);
            return {};
        }
        return (*fn)(args);
    }

    QVariant memberAccess(const QString& base)
    {
        ++m_pos;
        Token member = next();
        if (member.kind != Token::Kind::Ident) {
            m_error = QStringLiteral("expected member name");
            return {};
        }
        const QString path = base + QLatin1Char('.') + member.text;
        if (m_env.m_vars.contains(path))
            return m_env.m_vars.value(path);
        if (member.text == QLatin1String("x") && m_env.m_vars.contains(base + QLatin1String(".x")))
            return m_env.m_vars.value(base + QLatin1String(".x"));
        if (member.text == QLatin1String("y") && m_env.m_vars.contains(base + QLatin1String(".y")))
            return m_env.m_vars.value(base + QLatin1String(".y"));
        m_error = QStringLiteral("unknown member '%1'").arg(path);
        return {};
    }

    static QVariant applyBinary(const QString& op, const QVariant& l, const QVariant& r)
    {
        const bool str = l.metaType().id() == QMetaType::QString || r.metaType().id() == QMetaType::QString;
        if (op == QLatin1String("+") && str)
            return l.toString() + r.toString();
        const double a = l.toDouble();
        const double b = r.toDouble();
        if (op == QLatin1String("+")) return a + b;
        if (op == QLatin1String("-")) return a - b;
        if (op == QLatin1String("*")) return a * b;
        if (op == QLatin1String("/")) return std::abs(b) < 1e-12 ? 0.0 : a / b;
        if (op == QLatin1String("%")) return std::abs(b) < 1e-12 ? 0.0 : std::fmod(a, b);
        if (op == QLatin1String("==")) return l == r || (!str && qFuzzyCompare(a, b));
        if (op == QLatin1String("!=")) return !(l == r || (!str && qFuzzyCompare(a, b)));
        if (op == QLatin1String("<")) return a < b;
        if (op == QLatin1String(">")) return a > b;
        if (op == QLatin1String("<=")) return a <= b;
        if (op == QLatin1String(">=")) return a >= b;
        if (op == QLatin1String("&&")) return l.toBool() && r.toBool();
        if (op == QLatin1String("||")) return l.toBool() || r.toBool();
        return {};
    }

    QVector<Token> m_tokens;
    int m_pos = 0;
    QString m_error;
    const Expressions& m_env;
};

Expressions::Expressions()
    : m_functions(builtinFunctions())
{
}

Expressions::Expressions(FunctionMap extraFunctions)
    : m_functions(builtinFunctions())
{
    for (auto it = extraFunctions.cbegin(); it != extraFunctions.cend(); ++it)
        m_functions.insert(it.key(), it.value());
}

void Expressions::setVariable(const QString& name, QVariant value)
{
    m_vars.insert(name, std::move(value));
}

void Expressions::setTime(double seconds, double frame, double fps)
{
    m_vars.insert(QStringLiteral("time"), seconds);
    m_vars.insert(QStringLiteral("frame"), frame);
    m_vars.insert(QStringLiteral("fps"), fps);
}

QVariant Expressions::evaluate(const QString& source, bool* ok) const
{
    if (ok) *ok = false;
    m_lastError.clear();
    const QString trimmed = source.trimmed();
    if (trimmed.isEmpty()) {
        if (ok) *ok = true;
        return {};
    }
    bool lexOk = false;
    Lexer lexer(trimmed);
    const QVector<Token> tokens = lexer.lex(&lexOk);
    if (!lexOk) {
        m_lastError = QStringLiteral("lexer error");
        return {};
    }
    Parser parser(tokens, *this);
    QVariant result = parser.parse(&lexOk);
    if (!lexOk) {
        m_lastError = QStringLiteral("parse error");
        return {};
    }
    if (ok) *ok = true;
    return result;
}

const Expressions::FunctionMap& Expressions::builtinFunctions()
{
    static const FunctionMap map = {
        {QStringLiteral("sin"), [](const QVector<QVariant>& a) { return std::sin(a.value(0).toDouble()); }},
        {QStringLiteral("cos"), [](const QVector<QVariant>& a) { return std::cos(a.value(0).toDouble()); }},
        {QStringLiteral("tan"), [](const QVector<QVariant>& a) { return std::tan(a.value(0).toDouble()); }},
        {QStringLiteral("abs"), [](const QVector<QVariant>& a) { return std::abs(a.value(0).toDouble()); }},
        {QStringLiteral("sqrt"), [](const QVector<QVariant>& a) { return std::sqrt(std::abs(a.value(0).toDouble())); }},
        {QStringLiteral("pow"), [](const QVector<QVariant>& a) { return std::pow(a.value(0).toDouble(), a.value(1).toDouble()); }},
        {QStringLiteral("min"), [](const QVector<QVariant>& a) { return std::min(a.value(0).toDouble(), a.value(1).toDouble()); }},
        {QStringLiteral("max"), [](const QVector<QVariant>& a) { return std::max(a.value(0).toDouble(), a.value(1).toDouble()); }},
        {QStringLiteral("clamp"),
            [](const QVector<QVariant>& a) {
                const double v = a.value(0).toDouble();
                return std::clamp(v, a.value(1).toDouble(), a.value(2).toDouble());
            }},
        {QStringLiteral("lerp"),
            [](const QVector<QVariant>& a) {
                return a.value(0).toDouble() + (a.value(1).toDouble() - a.value(0).toDouble()) * a.value(2).toDouble();
            }},
        {QStringLiteral("loop"),
            [](const QVector<QVariant>& a) {
                const double v = a.value(0).toDouble();
                const double lo = a.value(1).toDouble();
                const double hi = a.value(2).toDouble();
                if (hi <= lo) return lo;
                const double span = hi - lo;
                return lo + std::fmod(v - lo, span) + (v < lo ? span : 0.0);
            }},
        {QStringLiteral("bounce"),
            [](const QVector<QVariant>& a) {
                const double v = a.value(0).toDouble();
                const double lo = a.value(1).toDouble();
                const double hi = a.value(2).toDouble();
                if (hi <= lo) return lo;
                const double span = hi - lo;
                double m = std::fmod(std::abs(v - lo), 2.0 * span);
                return lo + (m < span ? m : 2.0 * span - m);
            }},
        {QStringLiteral("random"),
            [](const QVector<QVariant>& a) {
                quint32 seed = a.size() > 0 ? quint32(a.value(0).toDouble() * 1000.0) : 12345u;
                QRandomGenerator rng(seed);
                return rng.generateDouble();
            }},
        {QStringLiteral("noise"),
            [](const QVector<QVariant>& a) {
                const double x = a.value(0).toDouble();
                const quint32 s = quint32(x * 1000.0) * 2654435761u;
                return double((s >> 16) & 0xFFFF) / 32768.0 - 1.0;
            }},
        {QStringLiteral("degrees"), [](const QVector<QVariant>& a) { return qRadiansToDegrees(a.value(0).toDouble()); }},
        {QStringLiteral("radians"), [](const QVector<QVariant>& a) { return qDegreesToRadians(a.value(0).toDouble()); }},
        {QStringLiteral("sign"), [](const QVector<QVariant>& a) { return a.value(0).toDouble() < 0 ? -1.0 : 1.0; }},
    };
    return map;
}

} // namespace zedit
