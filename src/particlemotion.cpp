#include "particlemotion.h"
#include "particlegeometry.h"

#include <algorithm>
#include <cmath>

namespace XmbParticles
{
float particlePerspective(float z)
{
    // Match particlePerspective() in kParticleVertex. Taper the slope to zero
    // before the cap so a smooth depth change cannot kick the screen position.
    const float magnitude = std::abs(z);
    const float edge = std::clamp((magnitude - 0.8f) / 0.8f, 0.0f, 1.0f);
    const float depth = std::min(magnitude, 0.8f) + 0.8f * edge * (1.0f - 0.5f * edge);
    return 1.0f / (1.0f + std::copysign(depth, z) * 0.28f);
}

Motion::Motion(const Settings &settings) : m_settings(settings)
{
    const auto seeds = build(settings.count, false, 1.0).spriteVertices;
    m_particles.reserve(seeds.size() / 4);
    const std::array counts{settings.upper, settings.center, settings.lower};
    for (int group = 0; group < int(counts.size()); ++group) {
        const int count = std::clamp(counts[group], 0, 4);
        for (int i = 0; i < count; ++i)
            m_lanes[m_laneCount++] = XmbRibbon::lane(group, i, count, settings.groupOffset, settings.spacing);
    }
    m_laneCount = std::max(1, m_laneCount);
    for (std::size_t i = 0; i < seeds.size(); i += 4) {
        const float a = seeds[i], b = seeds[i + 1], c = seeds[i + 2];
        const float laneSeed = a * 17.713f + b * 31.117f;
        const int lane = std::min(m_laneCount - 1, int((laneSeed - std::floor(laneSeed)) * m_laneCount));
        m_particles.push_back({a, b, c, lane, lane});
    }
    m_contacts.resize((int(m_particles.size()) + settings.stride - 1) / settings.stride);
    m_fragments.resize(m_contacts.size() * fragmentSlots);
}

Motion::Sample Motion::basePose(const Particle &s, float time, const XmbRibbon::Field &guide,
                                const XmbRibbon::Field &wake) const
{
    const float refWidth = float(m_settings.referenceSize.width());
    const float worldWidth = float(m_settings.virtualSize.width());

    const float travelScale = refWidth / worldWidth;
    const float transport = s.b * 50.0f + time * (0.055f + s.a * 0.035f) * travelScale;
    const float cycle = std::floor(transport);
    const float drift = transport - cycle;
    float u = m_settings.domainRight - drift * (m_settings.domainRight - m_settings.domainLeft);
    u += std::sin(time * 0.9f * travelScale + s.b * 15.0f + s.a * 9.0f) * 0.0175f;
    if (m_settings.domainLeft == 0.0f)
        u = std::clamp(u, 0.0f, 1.0f);
    const auto lane = m_lanes[s.lane];
    const float depthPhase = time * (0.22f + s.a * 0.13f) + s.a * 19.7f + s.b * 13.1f;
    const float z = (s.c * 2.0f - 1.0f) * 0.78f + std::sin(depthPhase) * 0.22f;
    const float x = (u - 0.5f) * worldWidth * (2.0f / refWidth)
        + std::sin(depthPhase * 0.61f + lane.phase) * (0.018f + std::abs(z) * 0.045f);
    const float column = XmbRibbon::column(0.5f + x * travelScale * 0.5f,
                                          m_settings.domainLeft, m_settings.domainRight);
    const float wakeColumn = XmbRibbon::column(0.5f + x * particlePerspective(z) * travelScale * 0.5f,
                                              m_settings.domainLeft, m_settings.domainRight);
    const float carrier = XmbRibbon::sample(guide, s.lane, column)
        + 0.22f * XmbRibbon::sample(wake, s.lane, wakeColumn);
    const float y = carrier + (s.c - 0.55f) * 0.30f
        + std::sin(time * 0.31f + s.a * 31.0f + s.b * 17.0f) * 0.055f
        + std::cos(depthPhase * 0.83f + lane.variant) * (0.035f + std::abs(z) * 0.075f);
    return {{{x, y, z}, drift}, int(cycle), s.lane};
}

int Motion::receivingLane(const Particle &s, const QVector3D &position, float waveTime, float widthRatio) const
{
    const float u = 0.5f + position.x() * 0.5f / widthRatio;
    if (s.velocity.x() >= -0.025f || u < m_settings.domainLeft || u > m_settings.domainRight)
        return s.lane;
    const float previousU = 0.5f + s.current.pose.position.x() * 0.5f / widthRatio;
    const float x = XmbRibbon::column(u, m_settings.domainLeft, m_settings.domainRight);
    const float previousX = XmbRibbon::column(previousU, m_settings.domainLeft, m_settings.domainRight);
    const auto height = [&](int lane) { return XmbRibbon::sample(m_guide, lane, x); };
    const auto depth = [&](float at, float time, int lane) {
        return XmbRibbon::centerDepth(at, time, m_settings.waveSpeed, m_settings.mirrored, m_lanes[lane]);
    };
    // A particle keeps its lane unless another guide is distinctly closer in 3D.
    const float homeY = (position.y() - height(s.lane)) / 0.18f;
    const float homeZ = (position.z() - depth(u, waveTime, s.lane)) / 0.20f;
    float best = std::min(1.0f, (homeY * homeY + homeZ * homeZ) * 0.72f);
    int receiver = s.lane;
    for (int lane = 0; lane < m_laneCount; ++lane) {
        if (lane == s.lane)
            continue;
        const float dy = (position.y() - height(lane)) / 0.18f;
        if (dy * dy >= best)
            continue;
        const float z = depth(u, waveTime, lane);
        const float dz = (position.z() - z) / 0.20f;
        const float distance = dy * dy + dz * dz;
        if (distance >= best)
            continue;
        // Measure the guide along the head's segment, including the guide's own motion.
        const float vy = (height(lane) - XmbRibbon::sample(m_previousGuide, lane, previousX)) * ticksPerSecond;
        const float vz = (z - depth(previousU, m_previousWaveTime, lane)) * ticksPerSecond;
        const float tolerance = 0.19f - 0.90f * s.velocity.x();
        if ((s.velocity.y() - vy) * (s.velocity.y() - vy) + (s.velocity.z() - vz) * (s.velocity.z() - vz)
                <= tolerance * tolerance) {
            receiver = lane;
            best = distance;
        }
    }
    return receiver;
}

void Motion::advance(double seconds, const Interaction &interaction, double waveSeconds)
{
    const auto target = std::int64_t(std::floor(seconds * ticksPerSecond + 1e-7));
    if (target < 0 || target == m_tick)
        return;
    const double waveOffset = waveSeconds - seconds;
    const auto waveTime = [waveOffset](std::int64_t tick) { return float(double(tick) / ticksPerSecond + waveOffset); };
    if (m_tick < 0 || target < m_tick || target - m_tick > 8) {
        m_firstTick = target;
        step(target, interaction, waveTime(target), true);
        return;
    }
    while (m_tick < target)
        step(m_tick + 1, interaction, waveTime(m_tick + 1), false);
}

void Motion::step(std::int64_t tick, const Interaction &input, float waveTime, bool reset)
{
    constexpr float dt = 1.0f / ticksPerSecond;
    constexpr int reattachCooldown = 38;
    constexpr float reattachRamp = 10.0f;
    constexpr float softReturnTicks = 8.0f;
    const auto smooth = [](float t) { return t * t * (3.0f - 2.0f * t); };
    const float timeScale = 0.16f * m_settings.speed / ticksPerSecond;
    const float time = float(tick) * timeScale;
    const float widthRatio = float(m_settings.virtualSize.width() / m_settings.referenceSize.width());
    if (reset) {
        m_impacts.clear();
        m_wake.fill(0.0f);
        m_carrierWake.fill(0.0f);
        std::fill(m_fragments.begin(), m_fragments.end(), Fragment{});
    }
    m_previousGuide = m_guide;
    m_previousCarrierWake = m_carrierWake;
    m_previousWake = m_wake;
    // A pulse can bend the ribbon immediately, but particles follow that bend with inertia.
    for (std::size_t i = 0; i < m_carrierWake.size(); ++i)
        m_carrierWake[i] = std::lerp(m_carrierWake[i], m_previousWake[i], 0.16f);
    const bool advancingWaves = !m_impacts.empty();
    XmbRibbon::Field depth;
    for (int lane = 0; lane < m_laneCount; ++lane) {
        for (int column = 0; column < XmbRibbon::columns; ++column) {
            const float u = std::lerp(m_settings.domainLeft, m_settings.domainRight,
                                      float(column) / float(XmbRibbon::columns - 1));
            m_guide[lane * XmbRibbon::columns + column] = XmbRibbon::centerline(
                u, u * widthRatio * 2.0f - 1.0f, waveTime, m_settings.waveSpeed, m_settings.mirrored, m_lanes[lane]);
            if (advancingWaves)
                depth[lane * XmbRibbon::columns + column] = XmbRibbon::centerDepth(
                    u, waveTime, m_settings.waveSpeed, m_settings.mirrored, m_lanes[lane]);
        }
    }
    const QVector2D reference(float(m_settings.referenceSize.width()), float(m_settings.referenceSize.height()));
    const float pixelsPerColumn = float(m_settings.virtualSize.width())
        * (m_settings.domainRight - m_settings.domainLeft) / float(XmbRibbon::columns - 1);
    if (advancingWaves) {
        XmbRibbon::Field wakeHeight, wakeDepth;
        const float mid = (0.5f - m_settings.domainLeft) * float(XmbRibbon::columns - 1)
            / (m_settings.domainRight - m_settings.domainLeft);
        for (int lane = 0; lane < m_laneCount; ++lane) {
            for (int column = 0; column < XmbRibbon::columns; ++column) {
                // Undo the nominal ribbon perspective at the projected X used by the wake texture.
                // shortcut: fine filament and cursor warp are omitted; use the rendered surface if contacts need them.
                float u = float(column);
                for (int i = 0; i < 2; ++i)
                    u = std::clamp(mid + (column - mid) * XmbRibbon::waveDepthScale(XmbRibbon::sample(depth, lane, u)),
                                   0.0f, float(XmbRibbon::columns - 1));
                const int index = lane * XmbRibbon::columns + column;
                wakeHeight[index] = XmbRibbon::sample(m_guide, lane, u);
                wakeDepth[index] = XmbRibbon::sample(depth, lane, u);
            }
        }
        m_impacts.advance(dt, {wakeHeight, wakeDepth, m_laneCount, pixelsPerColumn, reference.y() * 0.5f, mid});
    }
    advanceFragments(tick, widthRatio);
    const QVector2D center(float(m_settings.virtualSize.width()) * 0.5f, float(m_settings.virtualSize.height()) * 0.5f);
    const float radius = std::clamp(reference.x() * 0.07f * input.radius, 32.0f, 260.0f);
    const float inverseZoom = 2.0f / std::sqrt(std::clamp(input.zoom, 0.4f, 3.5f));
    const float ySign = m_settings.mirrored ? 1.0f : -1.0f;
    const float depthKick = 0.28f + std::min(input.flow.length() / 42.0f, 1.0f) * 0.08f;
    const QVector3D drift(-0.024f * m_settings.speed * (m_settings.domainRight - m_settings.domainLeft), 0.0f, 0.0f);
    const auto coastVelocity = [&](const QVector3D &velocity, const QVector3D &target) {
        return velocity + ((drift - velocity) * 3.5f + target * 12.0f) * dt;
    };
    int trail = 0;
    for (std::size_t i = 0; i < m_particles.size(); ++i) {
        auto &s = m_particles[i];
        Sample sample = basePose(s, time, m_guide, m_carrierWake);
        const bool transportWrapped = sample.cycle != s.current.cycle;
        const bool finishingFlight = !reset && s.flightTicks > 0 && transportWrapped;
        const bool discontinuity = reset || (transportWrapped && !finishingFlight);
        if (discontinuity) {
            if (s.lane != s.initialLane) {
                s.lane = s.initialLane;
                sample = basePose(s, time, m_guide, m_carrierWake);
            }
            s.offset = {};
            s.velocity = {};
            s.flightTicks = s.reattachTicks = s.wrapFadeTicks = 0;
        } else if (input.strength > 0.0f || s.flightTicks || s.reattachTicks || !s.offset.isNull() || !s.velocity.isNull()) {
            QVector3D target;
            const bool flying = s.flightTicks > 0;
            const float returnAge = float(reattachCooldown - s.reattachTicks);
            const float blend = smooth(std::min(1.0f, returnAge / reattachRamp));
            if (input.strength > 0.0f) {
                const auto p = flying ? s.current.pose.position
                    : s.current.pose.position * (1.0f - blend) + (sample.pose.position + s.offset) * blend;
                const float perspective = particlePerspective(p.z());
                const QVector2D screen = (center + QVector2D(p.x() * reference.x(), ySign * p.y() * reference.y())
                    * (0.5f * perspective)) * input.zoom + input.zoomOffset;
                const QVector2D delta = input.pointer - screen;
                const float d2 = (delta.x() * delta.x() * 0.64f + delta.y() * delta.y()) / (radius * radius);
                if (d2 < 2.25f) {
                    const float edge = std::clamp((std::sqrt(d2) - 0.65f) / 0.85f, 0.0f, 1.0f);
                    const float influence = std::exp(-d2) * (1.0f - edge * edge * (3.0f - 2.0f * edge)) * input.strength;
                    const float style = m_settings.style == 1 ? 1.65f : m_settings.style == 2 ? 0.85f + s.c * 0.95f : 0.75f;
                    const float mass = std::lerp(1.30f, 0.58f, s.c);
                    const float depth = std::lerp(1.38f, 0.62f, std::clamp(p.z() * 0.5f + 0.5f, 0.0f, 1.0f));
                    const QVector2D tangent = QVector2D(-delta.y(), delta.x()) / std::max(delta.length(), 1.0f);
                    const QVector2D stretch = ((delta * 0.38f + input.flow * 0.06f)
                        * (style * (0.90f + s.c * 0.20f) * mass * depth)
                        + tangent * (8.0f + 11.0f * s.a)) * (influence * inverseZoom);
                    target = {stretch.x() * input.sign.x() / reference.x(),
                              stretch.y() * input.sign.y() * ySign / reference.y(),
                              std::sin(s.a * 47.0f + s.b * 29.0f) * depthKick * influence};
                }
            }
            if (flying) {
                s.velocity = coastVelocity(s.velocity, target);
                const QVector3D position = s.current.pose.position + s.velocity * dt;
                ++s.flightTicks;
                const int receiver = !finishingFlight && s.flightTicks >= 5 && m_laneCount > 1
                    ? receivingLane(s, position, waveTime, widthRatio) : s.lane;
                if (finishingFlight) {
                    // Finish in world space and fade before respawning at the opposite edge.
                    constexpr int fadeTicks = 8;
                    sample.cycle = s.current.cycle;
                    sample.pose.drift = s.current.pose.drift;
                    s.wrapFadeTicks = std::min(s.wrapFadeTicks + 1, fadeTicks);
                    sample.opacity = 1.0f - float(s.wrapFadeTicks) / fadeTicks;
                    if (s.flightTicks >= 23 && s.wrapFadeTicks == fadeTicks)
                        s.flightTicks = 0;
                } else if (receiver != s.lane || s.flightTicks >= 23) {
                    s.lane = receiver;
                    sample = basePose(s, time, m_guide, m_carrierWake);
                    s.offset = position - sample.pose.position;
                    const auto previousBase = basePose(s, float(m_tick) * timeScale,
                                                       m_previousGuide, m_previousCarrierWake);
                    s.velocity -= (sample.pose.position - previousBase.pose.position) / dt;
                    s.flightTicks = 0;
                    s.reattachTicks = reattachCooldown;
                }
                sample.pose.position = position;
            } else {
                // Keep the gentle response a damped spring. Detach only under a strong
                // transverse pull while the particle is still moving away from its guide.
                // Start with a softer spring so restoring force and damping don't
                // brake a still fast, displaced head just as the coast blend ends.
                const float settle = smooth(std::max(0.0f, (returnAge - softReturnTicks)
                    / (reattachCooldown - softReturnTicks)));
                const float stiffness = std::lerp(27.0f, 100.0f, settle);
                const float damping = std::lerp(10.0f, 13.0f, settle);
                const auto spring = s.velocity + ((target - s.offset) * stiffness - s.velocity * damping) * dt;
                if (blend < 1.0f) {
                    // Blend two world-space displacements: a moving guide must not
                    // add its own acceleration to the first post-flight step.
                    const auto coast = coastVelocity((s.current.pose.position - s.previous.pose.position) / dt, target);
                    const auto carrierDelta = sample.pose.position - (s.current.pose.position - s.offset);
                    const auto relativeStep = (coast * dt - carrierDelta) * (1.0f - blend) + spring * (dt * blend);
                    s.velocity = relativeStep / dt;
                    s.offset += relativeStep;
                } else {
                    s.velocity = spring;
                    s.offset += s.velocity * dt;
                    if (target.isNull() && s.offset.lengthSquared() + s.velocity.lengthSquared() < 1e-10f) {
                        s.offset = {};
                        s.velocity = {};
                    }
                }
                sample.pose.position += s.offset;
                if (s.reattachTicks > 0) {
                    --s.reattachTicks;
                } else if (input.strength >= 1.15f && QVector2D(target.y(), target.z()).lengthSquared() > 0.17f * 0.17f
                           && QVector2D(s.offset.y(), s.offset.z()).lengthSquared() > 0.10f * 0.10f
                           && s.velocity.y() * s.offset.y() + s.velocity.z() * s.offset.z() > 0.065f) {
                    s.flightTicks = 1;
                    s.velocity = (sample.pose.position - s.current.pose.position) / dt;
                }
            }
        }
        s.previous = reset ? sample : s.current;
        s.current = sample;
        if (int(i) == trail * m_settings.stride) {
            auto &contact = m_contacts[trail];
            if (reset) {
                contact.fragmentSlot = 0;
                contact.nextFragment = tick + 1 + (trail % 7);
            } else if (!discontinuity && !finishingFlight && tick >= contact.nextFragment) {
                emitFragment(trail, contact, s, tick);
            }
            ++trail;
            const auto p = sample.pose.position;
            const float u = 0.5f + p.x() * 0.5f / widthRatio;
            const float x = XmbRibbon::column(u, m_settings.domainLeft, m_settings.domainRight);
            const float distance = p.y() - XmbRibbon::sample(m_guide, s.lane, x);
            if (discontinuity || sample.opacity <= 0.0f || s.previous.lane != s.current.lane) {
                contact.nextImpact = tick;
            } else if (tick >= contact.nextImpact) {
                const auto hit = XmbRibbon::crossing(contact.distance, distance, dt);
                if (hit.amplitude != 0.0f) {
                    // Match the displayed particle head, in shared coordinates before zoom.
                    const auto old = s.previous.pose.position;
                    const float hitX = std::lerp(old.x() * particlePerspective(old.z()),
                                                p.x() * particlePerspective(p.z()), hit.fraction);
                    const float hitU = 0.5f + hitX * 0.5f / widthRatio;
                    if (hitU >= m_settings.domainLeft && hitU <= m_settings.domainRight) {
                        m_impacts.hit(s.lane, XmbRibbon::column(hitU, m_settings.domainLeft, m_settings.domainRight), hit.amplitude);
                        contact.nextImpact = tick + 9;
                    }
                }
            }
            contact.distance = distance;
        }
    }
    m_impacts.render(pixelsPerColumn, m_wake);
    m_previousWaveTime = waveTime;
    m_tick = tick;
}

void Motion::advanceFragments(std::int64_t tick, float widthRatio)
{
    constexpr float dt = 1.0f / ticksPerSecond;
    const auto column = [&](float x) {
        return XmbRibbon::column(0.5f + x * 0.5f / widthRatio, m_settings.domainLeft, m_settings.domainRight);
    };
    const float drift = -0.0125f * m_settings.speed * (m_settings.domainRight - m_settings.domainLeft);
    for (auto &fragment : m_fragments) {
        if (fragment.born < 0)
            continue;
        if ((tick - fragment.born - 1) * dt >= 2.0f * fragment.life) {
            fragment.born = -1;
            continue;
        }
        fragment.previous = fragment.position;
        const float x = fragment.position.x();

        const float slope = (XmbRibbon::sample(m_guide, fragment.lane, column(x + 0.04f))
            - XmbRibbon::sample(m_guide, fragment.lane, column(x - 0.04f))) / 0.08f;
        const QVector3D flow(drift, drift * slope, 0.0f);
        fragment.velocity += (flow - fragment.velocity) * (2.5f * dt);
        fragment.position += fragment.velocity * dt;
    }
}

void Motion::emitFragment(int emitter, Contact &contact, const Particle &particle, std::int64_t tick)
{
    auto &fragment = m_fragments[std::size_t(emitter) * fragmentSlots + contact.fragmentSlot];
    const float variation = std::sin(53.0f * particle.a + 31.0f * particle.b + contact.fragmentSlot * 2.39996f);
    const auto inherited = (particle.current.pose.position - particle.previous.pose.position) * (0.42f * ticksPerSecond);
    fragment.position = fragment.previous = particle.current.pose.position;
    fragment.velocity = QVector3D(std::clamp(inherited.x(), -1.2f, 1.2f),
        std::clamp(inherited.y(), -0.8f, 0.8f) + variation * 0.035f,
        std::clamp(inherited.z(), -0.8f, 0.8f) - variation * 0.045f);
    fragment.lane = particle.lane;
    fragment.born = tick;
    fragment.life = 0.84f + 0.16f * variation;
    fragment.size = 0.85f + 0.15f * variation;
    contact.nextFragment = tick + 7 + int((variation + 1.0f) * 1.4f);
    contact.fragmentSlot = (contact.fragmentSlot + 1) % fragmentSlots;
}

void Motion::frame(double seconds, float trailLength, Frame &out) const
{
    if (m_tick < 0) {
        out.sprites.clear();
        out.fragments.clear();
        return;
    }
    out.sprites.resize(m_particles.size());
    out.fragments.resize(m_fragments.size());
    const double drawTick = std::clamp(seconds * ticksPerSecond - 1.0 + 1e-7,
                                       double(std::max(m_firstTick, m_tick - 1)), double(m_tick));
    const float fraction = float(drawTick - double(m_tick - 1));
    for (std::size_t i = 0; i < out.wake.size(); ++i)
        out.wake[i] = std::lerp(m_previousWake[i], m_wake[i], fraction);
    const auto interpolate = [](const Sample &older, const Sample &newer, float fraction) {
        if (fraction >= 1.0f)
            return newer;
        if (older.cycle != newer.cycle)
            return older;
        return Sample{{older.pose.position * (1.0f - fraction) + newer.pose.position * fraction,
                       std::lerp(older.pose.drift, newer.pose.drift, fraction)}, older.cycle, older.lane,
                       std::lerp(older.opacity, newer.opacity, fraction)};
    };
    for (std::size_t i = 0; i < m_particles.size(); ++i) {
        const auto &s = m_particles[i];
        const auto sample = interpolate(s.previous, s.current, fraction);
        out.sprites[i] = {sample.pose, sample.opacity, 1.0f, float(sample.lane)};
    }

    const float duration = std::clamp(trailLength, 0.25f, 2.0f);
    for (std::size_t i = 0; i < m_fragments.size(); ++i) {
        const auto &fragment = m_fragments[i];
        auto &vertex = out.fragments[i];
        const float elapsed = float(drawTick - double(fragment.born)) / ticksPerSecond;
        if (fragment.born < 0 || elapsed <= 0.0f || elapsed >= fragment.life * duration) {
            vertex.alpha = 0.0f;
            continue;
        }
        const float remaining = 1.0f - elapsed / (fragment.life * duration);
        vertex = {{fragment.previous * (1.0f - fraction) + fragment.position * fraction, 0.0f},
                  std::min(1.0f, elapsed * 18.0f) * remaining * remaining,
                  fragment.size * (0.55f + 0.45f * remaining), float(fragment.lane)};
    }
}
}
