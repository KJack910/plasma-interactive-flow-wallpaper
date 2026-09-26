#pragma once

#include <QRandomGenerator>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

namespace XmbParticles
{

inline constexpr int trailSegments = 32;
inline constexpr int defaultTrailStride = 200;
inline constexpr double minimumTrailDensity = 0.25;
inline constexpr double maximumTrailDensity = 2.0;

struct ParticleData
{
    // Five floats per vertex: seed.xyz, trail age, trail-enabled flag.
    std::vector<float> spriteVertices;
    std::vector<float> trailVertices;
    std::vector<std::uint32_t> trailIndices;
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
    const int count = std::clamp(particleCount, 100, 30000);
    const int stride = trailStride(density);
    const int trailCount = volumetric ? (count + stride - 1) / stride : 0;

    ParticleData data;
    data.spriteVertices.reserve(std::size_t(count) * 5u);
    data.trailVertices.reserve(std::size_t(trailCount) * trailSegments * 5u);
    data.trailIndices.reserve(std::size_t(trailCount) * (trailSegments + 1u));
    data.trailCount = trailCount;

    QRandomGenerator rng(0x584D4236u);
    for (int i = 0; i < count; ++i)
    {
        const float a = float(rng.generateDouble());
        const float b = float(rng.generateDouble());
        const float c = std::pow(float(rng.generateDouble()), 8.f) + 0.1f;
        const bool hasTrail = volumetric && (i % stride == 0);

        data.spriteVertices.insert(data.spriteVertices.end(),
                                   {a, b, c, 0.0f, hasTrail ? 1.0f : 0.0f});
        if (!hasTrail)
            continue;

        const std::uint32_t firstVertex = std::uint32_t(data.trailVertices.size() / 5u);
        for (int segment = 0; segment < trailSegments; ++segment)
        {
            data.trailVertices.insert(data.trailVertices.end(),
                                      {a, b, c,
                                       float(segment) / float(trailSegments - 1),
                                       1.0f});
            data.trailIndices.push_back(firstVertex + std::uint32_t(segment));
        }
        data.trailIndices.push_back(std::numeric_limits<std::uint32_t>::max());
    }
    return data;
}

} // namespace XmbParticles
