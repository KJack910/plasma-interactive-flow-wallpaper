#include "particlegeometry.h"

#include <cassert>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

int main()
{
    constexpr int segments = XmbParticles::trailSegments;
    const auto standard = XmbParticles::build(12000, false, 1.0);
    assert(standard.spriteVertices.size() == 12000u * 5u);
    assert(standard.trailVertices.empty());
    assert(standard.trailIndices.empty());
    assert(standard.trailCount == 0);

    const auto volumetric = XmbParticles::build(12000, true, 1.0);
    assert(volumetric.spriteVertices.size() == 12000u * 5u);
    assert(volumetric.trailCount == 60);
    assert(volumetric.trailVertices.size() == 60u * segments * 5u);
    assert(volumetric.trailIndices.size() == 60u * (segments + 1u));

    // Recreate the pre-split default records and confirm the same deterministic
    // seeds, per-segment ages, flags and trail ordering are preserved.
    std::vector<float> expectedSprites;
    std::vector<float> expectedTrails;
    std::vector<std::uint32_t> expectedIndices;
    QRandomGenerator referenceRng(0x584D4236u);
    for (int i = 0; i < 12000; ++i) {
        const float a = float(referenceRng.generateDouble());
        const float b = float(referenceRng.generateDouble());
        const float c = std::pow(float(referenceRng.generateDouble()), 8.f) + 0.1f;
        const bool hasTrail = (i % 200 == 0);
        expectedSprites.insert(expectedSprites.end(), {a, b, c, 0.0f, hasTrail ? 1.0f : 0.0f});
        if (!hasTrail)
            continue;
        const std::uint32_t first = std::uint32_t(expectedTrails.size() / 5u);
        for (int segment = 0; segment < segments; ++segment) {
            expectedTrails.insert(expectedTrails.end(),
                {a, b, c, float(segment) / float(segments - 1), 1.0f});
            expectedIndices.push_back(first + std::uint32_t(segment));
        }
        expectedIndices.push_back(std::numeric_limits<std::uint32_t>::max());
    }
    assert(volumetric.spriteVertices == expectedSprites);
    assert(volumetric.trailVertices == expectedTrails);
    assert(volumetric.trailIndices == expectedIndices);

    // At default density, trail sprite seeds and their head samples are exact.
    for (int trail = 0; trail < volumetric.trailCount; ++trail) {
        const std::size_t particle = std::size_t(trail * 200);
        const std::size_t trailHead = std::size_t(trail * segments) * 5u;
        for (int component = 0; component < 3; ++component)
            assert(volumetric.spriteVertices[particle * 5u + std::size_t(component)]
                   == volumetric.trailVertices[trailHead + std::size_t(component)]);
        assert(volumetric.trailVertices[trailHead + 3u] == 0.0f);
        assert(volumetric.trailVertices[trailHead + 4u] == 1.0f);
        assert(volumetric.trailVertices[trailHead + (segments - 1u) * 5u + 3u] == 1.0f);
        assert(volumetric.trailIndices[std::size_t(trail) * (segments + 1u) + segments]
               == std::numeric_limits<std::uint32_t>::max());
    }

    const auto sparse = XmbParticles::build(12000, true, 0.25);
    const auto dense = XmbParticles::build(12000, true, 2.0);
    assert(sparse.trailCount == 15);
    assert(dense.trailCount == 120);
    assert(XmbParticles::trailStride(1.0) == 200);

    // Density only changes trail membership, never the number or random seeds of sprites.
    for (std::size_t particle = 0; particle < volumetric.spriteVertices.size() / 5u; ++particle) {
        for (int component = 0; component < 3; ++component) {
            const std::size_t offset = particle * 5u + std::size_t(component);
            assert(sparse.spriteVertices[offset] == volumetric.spriteVertices[offset]);
            assert(dense.spriteVertices[offset] == volumetric.spriteVertices[offset]);
        }
    }
    assert(std::abs(XmbParticles::clampTrailDensity(99.0) - 2.0) < 1e-9);
    assert(std::abs(XmbParticles::clampTrailDensity(0.0) - 0.25) < 1e-9);
    return 0;
}
