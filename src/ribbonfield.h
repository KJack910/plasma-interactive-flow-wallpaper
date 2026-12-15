#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace XmbRibbon
{
inline constexpr int columns = 257;
inline constexpr int maxLanes = 12;
inline constexpr float maxWake = 0.12f;
using Field = std::array<float, columns * maxLanes>;

inline float waveDepthScale(float z)
{
    // Inverse of the wave vertex shader's projected X scale.
    return 1.0f + std::clamp(z, -1.2f, 1.2f) * 0.095f;
}

struct Lane
{
    float offset;
    float phase;
    float variant;
};

inline Lane lane(int group, int index, int count, float offset, float spacing)
{
    constexpr std::array keys{11, 101, 211};
    const float hash = std::sin(float(keys[group] + index) * 12.9898f) * 43758.5453f;
    const float seed = hash - std::floor(hash);
    const float centered = count > 1 ? float(index) / float(count - 1) - 0.5f : 0.0f;
    return {float(1 - group) * offset + centered * spacing, 0.20f + seed * 3.80f, 0.25f + seed * 2.40f};
}

// Low-frequency centerline of kWaveVertex at nominal depth. The spline's
// main harmonic is closed at the desktop wrap; skip small filament/detail terms.
inline float centerline(float desktopU, float waveX, float waveTime, float speed, bool mirrored, Lane lane)
{
    const float flow = 0.125f * speed;
    const float t = waveTime + lane.phase;
    const float v = lane.variant;
    const float spline = 0.090f * std::sin(waveTime * flow * 0.25f + desktopU * 6.28318530718f);
    const float ffd = std::sin(waveX * 5.67726f + t * flow * (1.2f + 0.14f * v) + 0.8f * v)
        * (mirrored ? 0.13f : 0.075f);
    const float wave = (std::cos(waveX * 2.0f + t * (0.62f + 0.16f * v) + 1.2f * v) * 0.11f - 0.1f) * 0.9999f
        + 0.12f * std::sin(waveX * 0.306001f + t * flow * (0.42f + 0.16f * v) + 1.4f * v);
    const float detail = std::sin(waveX * 3.1f + t * flow * 0.8f + 1.6f * v) * 0.012f * v;
    return lane.offset + spline + ffd - 0.22f * std::tanh(wave * (mirrored ? 1.05f : 0.68f) / 0.22f) + detail;
}

// Depth of the same nominal (aPos.y == 0) filament, without fine spline detail.
inline float centerDepth(float desktopU, float waveTime, float speed, bool mirrored, Lane lane)
{
    const float flow = 0.125f * speed;
    const float t = waveTime + lane.phase;
    const float splinePhase = waveTime * flow * 0.25f + (desktopU + t * flow * 0.06f) * 6.28318530718f;
    return std::cos(t * flow * (1.1f + 0.17f * lane.variant) + 1.1f * lane.variant)
        * (mirrored ? 0.14f : 0.078f) - 0.00855f * std::sin(splinePhase);
}

inline float column(float u, float left, float right)
{
    return std::clamp((u - left) / (right - left), 0.0f, 1.0f) * float(columns - 1);
}

inline float sample(const Field &field, int lane, float x)
{
    const int left = std::min(int(x), columns - 2);
    const int index = lane * columns + left;
    return std::lerp(field[index], field[index + 1], x - float(left));
}

struct Crossing
{
    float fraction = 0.0f;
    float amplitude = 0.0f;
};

// Use the change in distance from the moving ribbon, not absolute vertical speed.
inline Crossing crossing(float before, float after, float dt)
{
    if (!((before < 0.0f && after >= 0.0f) || (before > 0.0f && after <= 0.0f)))
        return {};
    const float delta = after - before;
    const float amplitude = std::clamp((std::abs(delta) / dt - 0.10f) * 0.14f, 0.0f, 0.11f);
    return {-before / delta, std::copysign(amplitude, delta)};
}

struct Geometry
{
    const Field &height;
    const Field &depth;
    int lanes;
    float pixelsPerColumn;
    float crossSectionScale; // Scene units to unzoomed logical pixels.
    float centerColumn = (columns - 1) * 0.5f;
};

class Wakes
{
public:
    void clear() { m_fronts.clear(); }
    bool empty() const { return m_fronts.empty(); }

    void advance(float dt, const Geometry &geometry)
    {
        for (auto &front : m_fronts) {
            const float dx = front.speed * dt;
            const float next = front.column + dx / geometry.pixelsPerColumn;
            const float from = std::clamp(front.column, 0.0f, float(columns - 1));
            const float to = std::clamp(next, 0.0f, float(columns - 1));
            float weightedDistance = 0.0f;
            float weight = 0.0f;
            for (int lane = 0; lane < geometry.lanes; ++lane) {
                const float w = std::abs(front.amplitude[lane]);
                if (w == 0.0f)
                    continue;
                const float dy = (sample(geometry.height, lane, to) - sample(geometry.height, lane, from)) * geometry.crossSectionScale;
                const float zFrom = sample(geometry.depth, lane, from);
                const float zTo = sample(geometry.depth, lane, to);
                const float dz = (zTo - zFrom) * geometry.crossSectionScale;
                const float dxWorld = geometry.pixelsPerColumn
                    * ((next - geometry.centerColumn) * waveDepthScale(zTo)
                       - (front.column - geometry.centerColumn) * waveDepthScale(zFrom));
                weightedDistance += w * std::sqrt(dxWorld * dxWorld + dy * dy + dz * dz);
                weight += w;
            }
            front.traveled += weight > 0.0f ? weightedDistance / weight : std::abs(dx);
            const float midpoint = (front.column + next) * 0.5f;
            if (front.traveled < range && midpoint >= 0.0f && midpoint <= columns - 1 && geometry.lanes > 1)
                share(front, geometry, midpoint, std::abs(dx));
            front.column = next;
        }
        std::erase_if(m_fronts, [](const Front &front) { return front.traveled >= range; });
    }

    void hit(int lane, float column, float amplitude)
    {
        if (m_fronts.size() >= 384 || amplitude == 0.0f)
            return;
        // Bias the amplitude, not the speed: the distance fade must not make
        // the slower front stronger late in the pulse on a symmetric guide.
        Front forward{column, -travelSpeed}, backward{column, travelSpeed};
        forward.amplitude[lane] = amplitude * 0.68f;
        backward.amplitude[lane] = amplitude * 0.32f;
        m_fronts.push_back(forward);
        m_fronts.push_back(backward);
    }

    void render(float pixelsPerColumn, Field &out) const
    {
        out.fill(0.0f);
        for (const auto &front : m_fronts) {
            const float remaining = 1.0f - front.traveled / range;
            const float attenuation = remaining * remaining * (3.0f - 2.0f * remaining);
            const float radius = (110.0f + 0.09f * front.traveled) / pixelsPerColumn;
            for (int lane = 0; lane < maxLanes; ++lane) {
                if (front.amplitude[lane] != 0.0f)
                    pulse(out, lane, front.column, radius, front.amplitude[lane] * attenuation);
            }
        }
        for (float &value : out)
            value = std::clamp(value, -maxWake, maxWake);
    }

private:
    static constexpr float travelSpeed = 1800.0f;
    static constexpr float range = 1300.0f;
    using LaneValues = std::array<float, maxLanes>;
    struct Front
    {
        float column, speed;
        float traveled = 0.0f;
        LaneValues amplitude{};
    };
    std::vector<Front> m_fronts;

    static void share(Front &front, const Geometry &geometry, float column, float distance)
    {
        LaneValues y{}, z{};
        for (int lane = 0; lane < geometry.lanes; ++lane) {
            y[lane] = sample(geometry.height, lane, column);
            z[lane] = sample(geometry.depth, lane, column);
        }
        LaneValues next = front.amplitude;
        const float step = std::min(distance / 200.0f, 0.22f);
        // Use the pre-transfer amplitudes throughout this step. Receivers keep
        // the same front and traveled distance, so no crossing can restart it.
        for (int lane = 0; lane < geometry.lanes; ++lane) {
            if (front.amplitude[lane] == 0.0f)
                continue;
            LaneValues gates{};
            float sum = 0.0f;
            for (int other = 0; other < geometry.lanes; ++other) {
                if (other == lane)
                    continue;
                const float dy = (y[lane] - y[other]) / 0.24f;
                const float dz = (z[lane] - z[other]) / 0.15f;
                const float close = std::max(0.0f, 1.0f - dy * dy - dz * dz);
                gates[other] = close * close;
                sum += gates[other];
            }
            const float scale = front.amplitude[lane] * step / std::max(1.0f, sum);
            next[lane] -= scale * sum;
            for (int other = 0; other < geometry.lanes; ++other)
                next[other] += scale * gates[other] * 0.72f;
        }
        front.amplitude = next;
    }

    static void pulse(Field &out, int lane, float center, float radius, float amplitude)
    {
        // A half-cell crest keeps at least one texel at full amplitude as the
        // front crosses the grid. The shoulders still widen with distance.
        constexpr float halfCell = 0.5f;
        const int first = std::max(0, int(std::ceil(center - radius - halfCell)));
        const int last = std::min(columns - 1, int(std::floor(center + radius + halfCell)));
        for (int x = first; x <= last; ++x) {
            const float distance = std::max(0.0f, std::abs(float(x) - center) - halfCell) / radius;
            const float shape = 1.0f - distance * distance;
            out[lane * columns + x] += amplitude * shape * shape;
        }
    }
};
}
