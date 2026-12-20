#pragma once

#include "palettecolor.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QVariantList>

#include <array>
#include <optional>

namespace XmbNebula
{
inline constexpr int groupCount = 3;
inline constexpr int streamsPerGroup = 3;
inline constexpr int maxStreams = groupCount * streamsPerGroup;
inline constexpr int mainProfileSlot = streamsPerGroup; // First central stream, backed by the original settings.

constexpr int extraProfileIndex(int slot)
{
    return slot < mainProfileSlot ? slot : slot - 1;
}

struct Profile
{
    double intensity, spread, depth, offset, speed;
    QString primary, secondary;
};

using ExtraProfiles = std::array<Profile, maxStreams - 1>;

inline ExtraProfiles defaultExtraProfiles()
{
    return {{
        {0.29, 0.84, 1.10, 0.0, 1.10, QStringLiteral("#569DFF"), QStringLiteral("#9B63F4")},
        {0.24, 0.79, 0.94, 0.0, 0.90, QStringLiteral("#70C6F0"), QStringLiteral("#8567EA")},
        {0.22, 0.80, 1.16, 0.0, 1.21, QStringLiteral("#6197D8"), QStringLiteral("#BD77FF")},
        {0.30, 0.84, 1.12, 0.06, 1.25, QStringLiteral("#569DFF"), QStringLiteral("#9B63F4")},
        {0.25, 0.79, 0.82, -0.08, 0.78, QStringLiteral("#EC72B9"), QStringLiteral("#FF9A63")},
        {0.29, 0.84, 1.10, 0.0, 0.90, QStringLiteral("#EB779B"), QStringLiteral("#FF9A63")},
        {0.24, 0.78, 0.85, 0.0, 1.18, QStringLiteral("#AC5EC3"), QStringLiteral("#FF956B")},
        {0.22, 0.84, 1.14, 0.0, 0.80, QStringLiteral("#AE6EC9"), QStringLiteral("#FFA16E")},
    }};
}

inline QVariantList profileList(const ExtraProfiles &profiles)
{
    QVariantList list;
    for (const auto &profile : profiles) {
        list.append(QVariantMap{
            {QStringLiteral("intensity"), profile.intensity}, {QStringLiteral("spread"), profile.spread},
            {QStringLiteral("depth"), profile.depth}, {QStringLiteral("offset"), profile.offset},
            {QStringLiteral("speed"), profile.speed}, {QStringLiteral("primary"), profile.primary},
            {QStringLiteral("secondary"), profile.secondary},
        });
    }
    return list;
}

inline std::optional<ExtraProfiles> parseExtraProfiles(const QString &json)
{
    auto profiles = defaultExtraProfiles();
    if (json.isEmpty())
        return profiles;
    if (json.size() > 8192)
        return std::nullopt;
    const auto doc = QJsonDocument::fromJson(json.toUtf8());
    const auto values = doc.array();
    const bool legacy = values.size() == streamsPerGroup - 1;
    if (!doc.isArray() || (!legacy && values.size() != qsizetype(profiles.size())))
        return std::nullopt;

    for (qsizetype i = 0; i < values.size(); ++i) {
        const auto obj = values.at(i).toObject();
        const auto number = [&obj](const QString &key, double min, double max) -> std::optional<double> {
            const auto v = obj.value(key);
            if (!v.isDouble() || v.toDouble() < min || v.toDouble() > max)
                return std::nullopt;
            return v.toDouble();
        };
        const auto intensity = number(QStringLiteral("intensity"), 0.0, 1.0);
        const auto spread = number(QStringLiteral("spread"), 0.55, 1.45);
        const auto depth = number(QStringLiteral("depth"), 0.35, 1.40);
        const auto offset = number(QStringLiteral("offset"), -0.40, 0.40);
        const auto speed = number(QStringLiteral("speed"), 0.20, 2.0);
        const auto primary = obj.value(QStringLiteral("primary")).toString();
        const auto secondary = obj.value(QStringLiteral("secondary")).toString();
        if (!intensity || !spread || !depth || !offset || !speed
            || !XmbPaletteColor::isHexRgb(primary) || !XmbPaletteColor::isHexRgb(secondary))
            return std::nullopt;
        const auto slot = legacy ? extraProfileIndex(mainProfileSlot + 1 + int(i)) : i;
        profiles[slot] = {*intensity, *spread, *depth, *offset, *speed, primary.toUpper(), secondary.toUpper()};
    }
    return profiles;
}
}
