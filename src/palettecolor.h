#pragma once

#include <QColor>
#include <QString>
#include <QVector3D>

namespace XmbPaletteColor
{

inline bool isHexRgb(const QString &value)
{
    if (value.size() != 7 || value.at(0) != QLatin1Char('#'))
        return false;

    for (qsizetype i = 1; i < value.size(); ++i) {
        const QChar ch = value.at(i);
        const bool digit = ch >= QLatin1Char('0') && ch <= QLatin1Char('9');
        const bool lower = ch >= QLatin1Char('a') && ch <= QLatin1Char('f');
        const bool upper = ch >= QLatin1Char('A') && ch <= QLatin1Char('F');
        if (!digit && !lower && !upper)
            return false;
    }
    return true;
}

inline QColor fromHexRgb(const QString &value)
{
    if (!isHexRgb(value))
        return QColor(255, 255, 255);

    const QColor color(value);
    return color.isValid() ? color : QColor(255, 255, 255);
}

inline QVector3D toVector3D(const QString &value)
{
    const QColor color = fromHexRgb(value);
    return QVector3D(color.redF(), color.greenF(), color.blueF());
}

} // namespace XmbPaletteColor
