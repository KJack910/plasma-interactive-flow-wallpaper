#pragma once

#include "particlegeometry.h"
#include "particlevisibility.h"

namespace XmbParticles
{
struct TrailVertex
{
    QVector3D position;
    float alpha;
    float size;
    float lane;
    QVector3D seed;
};

inline void packTrails(const std::vector<MotionVertex> &fragments,
                       const std::vector<float> &seeds, const ParticleBounds &bounds,
                       std::vector<TrailVertex> &out)
{
    out.clear();
    // Motion stores each emitter's slots together, in the same order as the seeds.
    for (std::size_t i = 0; i < fragments.size(); ++i) {
        const auto &fragment = fragments[i];
        if (fragment.alpha <= 0.0f || !bounds.contains(fragment.pose.position))
            continue;
        const std::size_t seed = i / fragmentSlots * 3;
        out.push_back({fragment.pose.position, fragment.alpha, fragment.size, fragment.lane,
                       {seeds[seed], seeds[seed + 1], seeds[seed + 2]}});
    }
}
}
