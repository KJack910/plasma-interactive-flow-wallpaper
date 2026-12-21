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
inline Crossing crossing(float before, float after, float dt, bool chain = false)
{
    if (!((before < 0.0f && after >= 0.0f) || (before > 0.0f && after <= 0.0f)))
        return {};
    const float delta = after - before;
    const float speed = std::abs(delta) / dt;
    // Slow crossings from natural drift can seed the chain without a cursor.
    // Keep their impulses small compared with a deliberate gesture.
    const float seed = chain ? std::clamp((speed - 0.002f) * 1.4f, 0.0f, 0.015f) : 0.0f;
    const float amplitude = std::clamp((speed - 0.10f) * 0.14f, seed, 0.11f);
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

struct ReactionSettings
{
    bool chain = false;
    bool critical = false;
    float sensitivity = 1.0f;
    float threshold = 1.0f;
    float intensity = 1.0f;
    float recovery = 3.0f;
    bool operator==(const ReactionSettings &) const = default;
};

class Wakes
{
public:
    explicit Wakes(bool wrap = false, ReactionSettings reaction = {}) : m_wrap(wrap), m_settings(reaction) {}
    bool critical() const { return m_age >= 0.0f; }
    bool followSweep(float age, float origin, float intensity, float recovery)
    {
        if (age < 0 || age >= sweepEndAt(origin) + recovery)
            return false;
        m_age = age;
        m_origin = origin;
        m_eventIntensity = intensity;
        m_eventRecovery = recovery;
        m_pressure = 1.0f - ramp((age - buildup) / (sweepEnd() - buildup));
        return true;
    }
    float instability() const { return m_pressure; }
    float calm() const
    {
        const float t = m_age - sweepEnd();
        return ramp(1.0f + t / 0.35f) * (1.0f - ramp(t / m_eventRecovery));
    }
    float radiusColumns() const { return (m_age - buildup) * sweepSpeed; }
    float origin() const { return m_origin; }
    float eventIntensity() const { return m_eventIntensity; }
    static constexpr float standardAmplitude = 0.30f;
    float sweepAmplitude() const
    {
        return m_age > buildup && m_age < sweepEnd()
            ? standardAmplitude * m_eventIntensity * ramp((m_age - buildup) / 0.12f) : 0.0f;
    }
    static constexpr float width = 15.0f;
    float crest(float x) const
    {
        const float d = (std::abs(x - m_origin) - radiusColumns()) / width;
        const float shape = std::max(0.0f, 1.0f - d * d);
        return shape * shape;
    }
    void clear()
    {
        clearWaves();
        m_heat.fill(0);
        m_sustained = 0;
        m_drive = 0;
        m_age = -1.0f;
        m_pressure = 0;
        m_origin = span * 0.5f;
    }
    bool empty() const { return m_fronts.empty() && m_shocks.empty() && !critical() && m_pressure == 0 && m_drive == 0; }

    void advance(float dt, const Geometry &geometry, bool allowNewEvent = true)
    {
        if (critical()) {
            m_age += dt;
            if (m_age >= sweepEnd()) {
                clearWaves();
                m_pressure = 0;
                if (m_age >= sweepEnd() + m_eventRecovery)
                    clear();
                return;
            }
        }
        // Snapshot both generations before advancing. New offspring may only
        // interact next tick, never recursively inside the current step.
        if (m_settings.chain && m_age < buildup) {
            m_incident = m_fronts;
            m_incident.insert(m_incident.end(), m_shocks.begin(), m_shocks.end());
        }
        for (auto &shock : m_shocks)
            advanceFront(shock, dt, geometry);
        if (m_age < buildup)
            collide(dt, geometry);
        if (m_settings.chain || critical())
            updateReaction(dt, allowNewEvent);
        for (auto &front : m_fronts)
            advanceFront(front, dt, geometry);
        if (!m_wrap) {
            const auto outside = [&](const Front &front) {
                const float margin = radius(front, geometry.pixelsPerColumn) + 0.5f;
                return front.column < -margin || front.column > span + margin;
            };
            std::erase_if(m_fronts, outside);
            std::erase_if(m_shocks, outside);
        }
    }

private:
    struct Front;
    void advanceFront(Front &front, float dt, const Geometry &geometry) const
    {
        if (dt > 0.0f) {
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
            if (geometry.lanes > 1 && (m_wrap || (midpoint >= 0.0f && midpoint <= span)))
                share(front, geometry, m_wrap ? wrapped(midpoint) : midpoint, std::abs(dx));
            front.column = m_wrap ? wrapped(next) : next;
        }
    }

public:
    void hit(int lane, float column, float amplitude)
    {
        if (amplitude == 0.0f || m_age >= buildup)
            return;
        if (m_settings.chain)
            m_drive = std::min(1.0f, m_drive + std::abs(amplitude));
        // A circulating wave must never permanently block new collisions.
        while (m_fronts.size() > 382) {
            auto weakest = std::min_element(m_fronts.begin(), m_fronts.end(), [this](const Front &a, const Front &b) {
                return strength(a) < strength(b);
            });
            *weakest = m_fronts.back();
            m_fronts.pop_back();
        }
        // Bias the amplitude, not the speed: the distance fade must not make
        // the slower front stronger late in the pulse on a symmetric guide.
        Front forward{column, -travelSpeed}, backward{column, travelSpeed};
        if (m_wrap)
            amplitude *= 1.30f;
        forward.amplitude[lane] = amplitude * 0.68f;
        backward.amplitude[lane] = amplitude * 0.32f;
        m_fronts.push_back(forward);
        m_fronts.push_back(backward);
    }

    void render(float pixelsPerColumn, Field &out) const
    {
        out.fill(0.0f);
        renderFronts(m_fronts, pixelsPerColumn, out);
        renderFronts(m_shocks, pixelsPerColumn, out);
        const float limit = m_wrap ? maxWake * 1.30f : maxWake;
        for (float &value : out)
            value = std::clamp(value, -limit, limit);
        if (m_pressure > 0 || critical()) {
            const float amplitude = sweepAmplitude();
            for (int x = 0; x < columns; ++x) {
                const float distance = std::abs(x - m_origin);
                const float remaining = critical() ? ramp((distance - radiusColumns() + width) / width) : 1.0f;
                const float focus = critical() ? ramp(m_age / buildup) * ramp(1.0f - distance / (span + width)) : 0.0f;
                const float pull = critical() && m_age < buildup
                    ? 0.13f * std::sin(3.141593f * m_age / buildup) * ramp(1.0f - distance / (width + 60.0f * (1.0f - m_age / buildup))) : 0.0f;
                const float wave = amplitude * crest(float(x));
                for (int lane = 0; lane < maxLanes; ++lane) {
                    auto &v = out[lane * columns + x];
                    v = std::clamp(v * (1.0f + m_pressure * 0.55f + focus) + pull, -0.22f, 0.22f) * remaining;
                    v = std::lerp(v, wave, ramp(wave / 0.12f));
                }
            }
        }
    }

private:
    void renderFronts(const std::vector<Front> &fronts, float pixelsPerColumn, Field &out) const
    {
        for (const auto &front : fronts) {
            const float width = radius(front, pixelsPerColumn);
            for (int lane = 0; lane < maxLanes; ++lane) {
                if (front.amplitude[lane] == 0.0f)
                    continue;
                const float amplitude = front.amplitude[lane] * attenuation(front);
                pulse(out, lane, front.column, width, amplitude);
                if (m_wrap && front.column < width + 0.5f)
                    pulse(out, lane, front.column + span, width, amplitude);
                if (m_wrap && front.column > span - width - 0.5f)
                    pulse(out, lane, front.column - span, width, amplitude);
            }
        }
    }

    static constexpr float travelSpeed = 1800.0f;
    static constexpr float span = columns - 1;
    bool m_wrap;
    ReactionSettings m_settings;
    using LaneValues = std::array<float, maxLanes>;
    struct Front
    {
        float column, speed;
        float traveled = 0.0f;
        LaneValues amplitude{};
        bool secondary = false;
    };
    std::vector<Front> m_fronts;
    std::vector<Front> m_shocks;
    std::size_t m_nextShock = 0;
    std::vector<Front> m_incident;
    static constexpr float buildup = 0.65f, sweepSpeed = 145.0f;
    std::array<float, 8> m_heat{}, m_peakX{};
    float m_origin = span * 0.5f, m_age = -1.0f, m_pressure = 0;

    static float ramp(float t)
    {
        t = std::clamp(t, 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    }

    float m_eventIntensity = 1, m_eventRecovery = 3;
    float m_sustained = 0;
    float m_drive = 0;
    static float sweepEndAt(float x) { return buildup + (std::max(x, span - x) + width) / sweepSpeed; }
    float sweepEnd() const { return sweepEndAt(m_origin); }
    void clearWaves() { m_fronts.clear(); m_shocks.clear(); m_incident.clear(); m_nextShock = 0; }

    void updateReaction(float dt, bool allowNewEvent)
    {
        if (critical()) {
            m_pressure = 1.0f - ramp((m_age - buildup) / (sweepEnd() - buildup));
            return;
        }
        float total = 0;
        int hot = 0;
        const float decay = std::exp(-dt / 1.6f);
        for (auto &heat : m_heat) {
            heat *= decay;
            if (heat < 0.00001f)
                heat = 0;
            const float level = heat / (0.30f * m_settings.threshold);
            total += std::min(level, 1.0f);
            hot += level >= 0.5f;
        }
        m_pressure = std::min(1.0f, total / 6.0f);
        // A brief spike is not enough. Require sustained activity across the
        // desktop, losing accumulated time twice as fast when it subsides.
        // Only particle impacts replenish the drive. A circulating pulse
        // cannot repeatedly pay for its own escalation.
        m_drive *= std::exp(-dt);
        if (m_drive < 0.0001f)
            m_drive = 0;
        const bool widespread = allowNewEvent && hot >= 6 && m_pressure >= 1.0f
            && m_drive * m_settings.sensitivity >= 0.25f * m_settings.threshold;
        const float hold = 2.5f * m_settings.threshold / m_settings.sensitivity;
        m_sustained = std::clamp(m_sustained + (widespread ? dt : -2.0f * dt), 0.0f, hold);
        if (m_settings.critical && m_sustained >= hold) {
            const auto peak = std::max_element(m_heat.begin(), m_heat.end());
            followSweep(0, m_peakX[peak - m_heat.begin()], m_settings.intensity, m_settings.recovery);
        }
    }

    void collide(float dt, const Geometry &geometry)
    {
        const auto &incident = m_settings.chain ? m_incident : m_fronts;
        std::array<bool, 32> spawned{};
        for (const auto &right : incident) {
            if (right.speed <= 0.0f)
                continue;
            for (const auto &left : incident) {
                if (left.speed >= 0.0f)
                    continue;
                const float reach = (right.speed - left.speed) * dt / geometry.pixelsPerColumn;
                // Swept crossing in (start, end]: exclude the two outgoing
                // crests born at the same point, including at the wrap seam.
                float gap = left.column - right.column;
                if (m_wrap && gap < 0.0f)
                    gap += span;
                if (gap <= 0.0f || gap > reach)
                    continue;
                const float x = right.column + gap * right.speed / (right.speed - left.speed);
                if (!m_wrap && (x < 0.0f || x > span))
                    continue;
                const float elapsed = dt * (gap / reach);
                Front shock{m_wrap ? wrapped(x) : x, 1.5f * travelSpeed};
                const int cell = std::min(31, int(shock.column * 32 / span));
                if (m_settings.chain && spawned[cell])
                    continue;
                // Repeated encounters must dissipate rather than feed on the
                // pressure they created. Keep first-generation impacts intact.
                const bool recycled = right.secondary || left.secondary;
                shock.secondary = true;
                const float response = recycled ? 0.35f : 0.95f;
                const float gain = m_settings.chain ? response * m_settings.sensitivity : 0.75f;
                bool active = false;
                for (int lane = 0; lane < geometry.lanes; ++lane) {
                    const float a = right.amplitude[lane] * attenuation(right, elapsed * right.speed);
                    const float b = left.amplitude[lane] * attenuation(left, -elapsed * left.speed);
                    // The weaker incident wave limits the impulse; the stronger
                    // sets its sign even when opposing displacements cancel.
                    const float magnitude = std::min(std::abs(a), std::abs(b));
                    if (magnitude < 0.0005f)
                        continue;
                    shock.amplitude[lane] = std::copysign(std::min(0.11f, magnitude * gain), std::abs(a) > std::abs(b) ? a : b);
                    active = true;
                }
                if (!active)
                    continue;
                if (m_settings.chain) {
                    // Bound branching spatially even if hundreds of crests overlap.
                    spawned[cell] = true;
                    const int zone = cell / 4;
                    // A returning Pac-Man front is visible but is not a fresh
                    // particle impact. Discount its contribution on long paths.
                    const float distance = std::max(right.traveled, left.traveled);
                    const float energy = strength(shock) * (recycled ? 0.15f : 1.0f)
                        / (1.0f + distance / 2400.0f);
                    m_heat[zone] = std::min(2.0f, m_heat[zone] + energy);
                    m_peakX[zone] = shock.column;
                }
                emitShock(shock, dt - elapsed, geometry);
                shock.speed = -shock.speed;
                emitShock(shock, dt - elapsed, geometry);
            }
        }
    }

    void emitShock(Front shock, float dt, const Geometry &geometry)
    {
        advanceFront(shock, dt, geometry);
        // Keep a separate budget so repeated laps cannot evict particle hits.
        constexpr std::size_t capacity = 128;
        if (m_shocks.size() < capacity) {
            m_shocks.push_back(shock);
        } else {
            m_shocks[m_nextShock] = shock;
            m_nextShock = (m_nextShock + 1) % capacity;
        }
    }

    static float wrapped(float x) { return x - span * std::floor(x / span); }

    float attenuation(const Front &front, float extra = 0.0f) const
    {
        return 1.0f / (1.0f + (front.traveled + extra) / (m_wrap ? 3600.0f : 1800.0f));
    }

    float strength(const Front &front) const
    {
        float peak = 0.0f;
        for (float a : front.amplitude)
            peak = std::max(peak, std::abs(a));
        return peak * attenuation(front);
    }

    static float radius(const Front &front, float pitch)
    {
        // Bound spreading, not propagation: old waves must not fill the domain.
        return std::min(span * 0.5f - 0.5f, (110.0f + std::min(0.09f * front.traveled, 180.0f)) / pitch);
    }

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
