#pragma once

#include <array>
#include <vector>

namespace XmbEntropy
{
inline constexpr int columns = 129;
inline constexpr int maxLanes = 12;
enum Mode { Magnetic, Zipper, Gravity, Resonance, Reverse, Evolution, Hybrid, Random, Adaptive, Custom };
struct Settings
{
    bool enabled = false, global = true, perFlow = true, local = true, propagation = true;
    bool interact = true, intertwine = true, manual = false, persistent = false;
    bool nodes = true, vortices = true, fusion = true, rupture = true, harmony = true, residual = true, collapse = true;
    int strands = 24, mode = Adaptive;
    std::array<float, 6> gain{1, 1, 1, 1, 1, 1}; // Magnetic through Evolution, in Mode order.
    float dispersion = 1, depth = 1, tension = 1, persistence = 12, dissipation = 1, speed = 1, aggregation = 0.5f;
    float attraction = 1, repulsion = 1, turbulence = 1, vortex = 1, inertia = 1;
    std::array<float, 8> mix{0.7f, 0.3f, 0.8f, 0.5f, 0.2f, 0.4f, 0.7f, 0.2f};
    bool operator==(const Settings &) const = default;
};
struct Point { float y = 0, z = 0, entropy = 0, glow = 0; };
struct Frame
{
    int strands = 0, lanes = 0;
    // Texture rows: lane * strands + strand. Empty means ordinary surface only.
    std::vector<Point> points;
    float entropy = 0, energy = 0;
    int freeStrands = 0, nuclei = 0;
};
struct Input
{
    int lanes = 1;
    float dt = 1.0f / 60, time = 0;
    float pointerX = -10, pointerY = 0, flowX = 0, flowY = 0, strength = 0, radiusX = 0.04f, radiusY = 0.3f;
    // Coordinates: x normalized across full domain; y and z in ribbon scene units.
    float desktopSpan = 1; // Full simulation width in virtual desktops, including overscan.
    float origin = 0.5f, radius = -1, width = 0.06f, amplitude = 0;
    bool frozen = false;
    std::array<float, maxLanes * columns> guide{}, wake{};
};
}
