// Kaeru — single authoritative application version and version ordering.
// The value comes from the CMake project version through KAERU_VERSION; all
// user-facing version surfaces (About, CLI, status JSON, control service)
// must use this helper rather than an independent literal.
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace kaeru {

inline QString applicationVersion()
{
    return QStringLiteral(KAERU_VERSION);
}

// Parses a dotted numeric version, accepting an optional leading v/V and
// ignoring a -prerelease or +build suffix. Returns false for an invalid or
// empty version. Used for ordinary version ordering, not protocol detection.
inline bool versionParts(const QString& version, QList<int>* parts)
{
    if (!parts)
        return false;
    parts->clear();

    QString text = version.trimmed();
    if (text.startsWith(QLatin1Char('v')) || text.startsWith(QLatin1Char('V')))
        text.remove(0, 1);

    const int dash = text.indexOf(QLatin1Char('-'));
    const int plus = text.indexOf(QLatin1Char('+'));
    int cut = -1;
    if (dash >= 0 && plus >= 0)
        cut = qMin(dash, plus);
    else if (dash >= 0)
        cut = dash;
    else if (plus >= 0)
        cut = plus;
    if (cut >= 0)
        text = text.left(cut);

    if (text.isEmpty())
        return false;

    const QStringList pieces = text.split(QLatin1Char('.'));
    for (const QString& piece : pieces) {
        if (piece.isEmpty())
            return false;
        bool ok = false;
        const int value = piece.toInt(&ok);
        if (!ok || value < 0)
            return false;
        parts->append(value);
    }
    return !parts->isEmpty();
}

// Compares two versions by numeric components (-1, 0, 1). Missing trailing
// components count as zero, so 1.0 == 1.0.0. Invalid input compares equal;
// callers that must be conservative should treat that as "do not replace".
inline int compareVersions(const QString& a, const QString& b)
{
    QList<int> partsA;
    QList<int> partsB;
    if (!versionParts(a, &partsA) || !versionParts(b, &partsB))
        return 0;

    const int count = qMax(partsA.size(), partsB.size());
    for (int i = 0; i < count; ++i) {
        const int valueA = i < partsA.size() ? partsA.at(i) : 0;
        const int valueB = i < partsB.size() ? partsB.at(i) : 0;
        if (valueA < valueB)
            return -1;
        if (valueA > valueB)
            return 1;
    }
    return 0;
}

} // namespace kaeru
