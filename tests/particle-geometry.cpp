#include "particlegeometry.h"

#include <cassert>
#include <cmath>

#include <vector>

int main()
{
    const auto standard = XmbParticles::build(12000, false, 1.0);
    assert(standard.spriteVertices.size() == 12000u * 4u);
    assert(standard.trailSeeds.empty());
    assert(standard.trailCount == 0);

    const auto volumetric = XmbParticles::build(12000, true, 1.0);
    assert(volumetric.spriteVertices.size() == 12000u * 4u);
    assert(volumetric.trailCount == 60);
    assert(volumetric.trailSeeds.size() == 60u * 3u);

    const auto full = XmbParticles::build(60000, true, 2.0);
    assert(full.spriteVertices.size() == 60000u * 4u);
    assert(full.trailCount == 600);
    assert(full.trailSeeds.size() == 600u * 3u);

    // Preserve the original deterministic seeds and emitter ordering.
    std::vector<float> expectedSprites;
    std::vector<float> expectedTrailSeeds;
    QRandomGenerator referenceRng(0x584D4236u);
    for (int i = 0; i < 12000; ++i) {
        const float a = float(referenceRng.generateDouble());
        const float b = float(referenceRng.generateDouble());
        const float c = std::pow(float(referenceRng.generateDouble()), 8.f) + 0.1f;
        const bool hasTrail = (i % 200 == 0);
        expectedSprites.insert(expectedSprites.end(), {a, b, c, hasTrail ? 1.0f : 0.0f});
        if (hasTrail)
            expectedTrailSeeds.insert(expectedTrailSeeds.end(), {a, b, c});
    }
    assert(volumetric.spriteVertices == expectedSprites);
    assert(volumetric.trailSeeds == expectedTrailSeeds);

    const auto sparse = XmbParticles::build(12000, true, 0.25);
    const auto dense = XmbParticles::build(12000, true, 2.0);
    assert(sparse.trailCount == 15);
    assert(dense.trailCount == 120);
    assert(XmbParticles::trailStride(1.0) == 200);

    // Density only changes trail membership, never the number or random seeds of sprites.
    for (std::size_t particle = 0; particle < volumetric.spriteVertices.size() / 4u; ++particle) {
        for (int component = 0; component < 3; ++component) {
            const std::size_t offset = particle * 4u + std::size_t(component);
            assert(standard.spriteVertices[offset] == volumetric.spriteVertices[offset]);
            assert(sparse.spriteVertices[offset] == volumetric.spriteVertices[offset]);
            assert(dense.spriteVertices[offset] == volumetric.spriteVertices[offset]);
        }
    }
    assert(std::abs(XmbParticles::clampTrailDensity(99.0) - 2.0) < 1e-9);
    assert(std::abs(XmbParticles::clampTrailDensity(0.0) - 0.25) < 1e-9);
    return 0;
}
