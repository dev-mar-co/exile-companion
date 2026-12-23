#pragma once

#include "core/data/gamedata.h"

#include <QFile>
#include <QTest>

/// The real data pack, loaded once per test program.
inline const ec::GameData &gameData()
{
    static const auto data = ec::GameData::load(QStringLiteral(EC_DATA));
    if (!data)
        qFatal("Cannot load the data pack: %s", qPrintable(data.error().detail));
    return *data.value();
}

inline QString fixture(const QString &name)
{
    QFile file(QStringLiteral(EC_FIXTURES "/") + name + QStringLiteral(".txt"));
    if (!file.open(QIODevice::ReadOnly))
        qFatal("No fixture %s", qPrintable(name));
    return QString::fromUtf8(file.readAll());
}
