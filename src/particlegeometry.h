#pragma once

#include <QRandomGenerator>

#include <algorithm>
#include <cmath>
#include <vector>

namespace XmbParticles
{

inline constexpr int minimumCount = 100;
inline constexpr int maximumCount = 60000;
// At most one fragment every seven ticks, with at most 120 ticks of life.
inline constexpr int fragmentSlots = 18;
inline constexpr int defaultTrailStride = 200;
inline constexpr double minimumTrailDensity = 0.25;
inline constexpr double maximumTrailDensity = 2.0;

struct ParticleData
{
    // Four floats per vertex: seed.xyz, emitter flag.
    std::vector<float> spriteVertices;
    std::vector<float> fragmentVertices;
    int trailCount = 0;
};

inline double clampTrailDensity(double density)
{
    if (!std::isfinite(density))
        return 1.0;
    return std::clamp(density, minimumTrailDensity, maximumTrailDensity);
}

inline int trailStride(double density)
{
    return std::max(1, int(std::lround(defaultTrailStride / clampTrailDensity(density))));
}

inline ParticleData build(int particleCount, bool volumetric, double density)
{
    const int count = std::clamp(particleCount, minimumCount, maximumCount);
    const int stride = trailStride(density);
    const int trailCount = volumetric ? (count + stride - 1) / stride : 0;

    ParticleData data;
    data.spriteVertices.reserve(std::size_t(count) * 4u);
    data.fragmentVertices.reserve(std::size_t(trailCount) * fragmentSlots * 4u);
    data.trailCount = trailCount;

    QRandomGenerator rng(0x584D4236u);
    for (int i = 0; i < count; ++i)
    {
        const float a = float(rng.generateDouble());
        const float b = float(rng.generateDouble());
        const float c = std::pow(float(rng.generateDouble()), 8.f) + 0.1f;
        const bool hasTrail = volumetric && (i % stride == 0);

        data.spriteVertices.insert(data.spriteVertices.end(),
                                   {a, b, c, hasTrail ? 1.0f : 0.0f});
        if (hasTrail)
            for (int slot = 0; slot < fragmentSlots; ++slot)
                data.fragmentVertices.insert(data.fragmentVertices.end(), {a, b, c, 1.0f});
    }
    return data;
}

} // namespace XmbParticles
