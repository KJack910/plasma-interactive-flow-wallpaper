#pragma once

#include "entropytypes.h"

#include <QVariantMap>

#include <algorithm>
#include <cmath>

namespace XmbEntropy
{
// Parse once when QML changes, not for every display tick. Keep a second
// boundary here for settings loaded directly by Plasma rather than imported.
inline Settings options(const QVariantMap &values)
{
    Settings s;
    const auto flag = [&](const char *key, bool &target) {
        const auto v = values.value(QLatin1String(key));
        if (v.metaType().id() == QMetaType::Bool)
            target = v.toBool();
    };
    flag("enabled", s.enabled);
    flag("global", s.global);
    flag("perFlow", s.perFlow);
    flag("local", s.local);
    flag("propagation", s.propagation);
    flag("interact", s.interact);
    flag("intertwine", s.intertwine);
    flag("manual", s.manual);
    flag("persistent", s.persistent);
    flag("nodes", s.nodes);
    flag("vortices", s.vortices);
    flag("fusion", s.fusion);
    flag("rupture", s.rupture);
    flag("harmony", s.harmony);
    flag("residual", s.residual);
    flag("collapse", s.collapse);
    const auto number = [](const QVariant &v, float fallback, float low, float high) {
        bool ok = false;
        const float n = v.toFloat(&ok);
        return ok && std::isfinite(n) ? std::clamp(n, low, high) : fallback;
    };
    const auto read = [&](const char *key, float &target, float low = 0.1f, float high = 3.0f) {
        target = number(values.value(QLatin1String(key)), target, low, high);
    };
    s.strands = int(number(values.value("strands"), s.strands, 8, 128));
    s.mode = int(number(values.value("mode"), s.mode, Magnetic, Custom));
    read("dispersion", s.dispersion);
    read("depth", s.depth);
    read("tension", s.tension);
    read("persistence", s.persistence, 1, 120);
    read("dissipation", s.dissipation);
    read("speed", s.speed);
    read("aggregation", s.aggregation, 0, 1);
    read("attraction", s.attraction);
    read("repulsion", s.repulsion);
    read("turbulence", s.turbulence);
    read("vortex", s.vortex);
    read("inertia", s.inertia);
    const auto gain = values.value("gain").toList();
    for (qsizetype i = 0; i < gain.size() && i < qsizetype(s.gain.size()); ++i)
        s.gain[i] = number(gain.at(i), s.gain[i], 0.1f, 3);
    const auto mix = values.value("mix").toList();
    for (qsizetype i = 0; i < mix.size() && i < qsizetype(s.mix.size()); ++i)
        s.mix[i] = number(mix.at(i), s.mix[i], 0, 1);
    return s;
}
}
