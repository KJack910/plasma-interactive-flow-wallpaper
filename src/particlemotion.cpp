#include "particlemotion.h"
#include "particlegeometry.h"
#include "entropy.h"

#include <algorithm>
#include <cmath>

namespace XmbParticles
{
struct EntropyWorld
{
    XmbEntropy::Simulation simulation;
    XmbEntropy::Settings settings;
    std::int64_t tick = -1;
    int lanes = 0;
    bool frozen = false;
    quint64 serial = 0;
};

float particlePerspective(float z)
{
    // Match particlePerspective() in kParticleVertex. Taper the slope to zero
    // before the cap so a smooth depth change cannot kick the screen position.
    const float magnitude = std::abs(z);
    const float edge = std::clamp((magnitude - 0.8f) / 0.8f, 0.0f, 1.0f);
    const float depth = std::min(magnitude, 0.8f) + 0.8f * edge * (1.0f - 0.5f * edge);
    return 1.0f / (1.0f + std::copysign(depth, z) * 0.28f);
}

Motion::Motion(const Settings &settings, std::shared_ptr<LinkedSweep> sweep)
    : m_settings(settings), m_linkedSweep(std::move(sweep)), m_impacts(settings.wakeWrap, settings.reaction)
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
    if (settings.entropy.enabled) {
        m_entropy = entropyWorld();
        if (!m_entropy || m_entropy->settings != settings.entropy) {
            m_entropy = std::make_shared<EntropyWorld>();
            m_entropy->settings = settings.entropy;
            m_entropy->lanes = m_laneCount;
            if (m_linkedSweep)
                m_linkedSweep->entropy = m_entropy;
        }
    }
    if (m_linkedSweep)
        m_cancellation = m_linkedSweep->cancellation;
    for (std::size_t i = 0; i < seeds.size(); i += 4) {
        const float a = seeds[i], b = seeds[i + 1], c = seeds[i + 2];
        const float laneSeed = a * 17.713f + b * 31.117f;
        const int lane = std::min(m_laneCount - 1, int((laneSeed - std::floor(laneSeed)) * m_laneCount));
        m_particles.push_back({a, b, c, lane, lane});
    }
    const int count = int(m_particles.size());
    // Sample physical contacts independently of the visible trail budget.
    m_contactStride = settings.reaction.chain ? (count + 1499) / 1500 : settings.stride;
    m_contacts.resize((count + m_contactStride - 1) / m_contactStride);
    m_emitters.resize((count + settings.stride - 1) / settings.stride);
    m_fragments.resize(m_emitters.size() * fragmentSlots);
}

std::shared_ptr<EntropyWorld> Motion::entropyWorld() const
{
    if (m_entropy || !m_linkedSweep)
        return m_entropy;
    auto shared = m_linkedSweep->entropy.lock();
    return shared && shared->lanes == m_laneCount ? shared : nullptr;
}

const XmbEntropy::Frame &Motion::entropyFrame() const
{
    static const XmbEntropy::Frame ordinary;
    const auto world = entropyWorld();
    return world ? world->simulation.frame() : ordinary;
}

void Motion::entropyCommand(const QString &command, quint64 serial)
{
    // Several items may point to one world. Consume each button press once.
    if (!m_entropy || serial <= m_entropy->serial)
        return;
    m_entropy->serial = serial;
    if (command == "freeze") {
        m_entropy->frozen = !m_entropy->frozen;
        return;
    }
    if (command != "restore" && command != "reset" && command != "explode")
        return;
    m_entropy->frozen = false;
    m_impacts.clear();
    m_sweep = m_previousSweep = {};
    m_wake.fill(0);
    m_previousWake.fill(0);
    if (m_linkedSweep) {
        m_linkedSweep->start = -1;
        m_cancellation = ++m_linkedSweep->cancellation;
    }
    if (command == "restore") {
        m_entropy->simulation.restore();
    } else if (command == "reset") {
        m_entropy->simulation.reset();
    } else {
        const float origin = (XmbRibbon::columns - 1) * 0.5f;
        const auto &reaction = m_settings.reaction;
        m_impacts.followSweep(0, origin, reaction.intensity, reaction.recovery);
        if (m_linkedSweep) {
            m_linkedSweep->start = std::max<std::int64_t>(0, m_tick);
            m_linkedSweep->origin = origin;
            m_linkedSweep->intensity = reaction.intensity;
            m_linkedSweep->recovery = reaction.recovery;
        }
    }
}

void Motion::advanceEntropy(std::int64_t tick, const Interaction &input, float waveTime)
{
    const auto world = entropyWorld();
    if (!world || world->tick >= tick)
        return;
    world->tick = tick;
    if (world->simulation.frame().points.empty() && !world->settings.manual && m_sweep.w() <= 0)
        return;

    const float span = m_settings.domainRight - m_settings.domainLeft;
    const float displayWidth = float(m_settings.virtualSize.width());
    const float refHeight = float(m_settings.referenceSize.height());
    const float zoom = std::max(0.4f, input.zoom);
    const float ySign = m_settings.mirrored ? 1.0f : -1.0f;
    const auto pointer = (input.pointer - input.zoomOffset) / zoom;
    const float radius = std::clamp(float(m_settings.referenceSize.width()) * 0.07f * input.radius, 32.0f, 260.0f) / zoom;
    XmbEntropy::Input state;
    state.lanes = m_laneCount;
    state.time = waveTime;
    state.pointerX = (pointer.x() / displayWidth - m_settings.domainLeft) / span;
    state.pointerY = ySign * (2 * pointer.y() - float(m_settings.virtualSize.height())) / refHeight;
    state.flowX = input.flow.x() * input.sign.x();
    state.flowY = ySign * input.flow.y() * input.sign.y();
    state.strength = input.strength;
    state.radiusX = radius / (displayWidth * span);
    state.radiusY = 2 * radius / refHeight;
    state.desktopSpan = span;
    state.origin = (m_sweep.x() - m_settings.domainLeft) / span;
    state.radius = m_sweep.y() / span;
    state.width = m_sweep.z() / span;
    // The optical fade-in must not leave the epicentre attached to the sheet.
    state.amplitude = m_sweep.w() > 0 ? m_impacts.eventIntensity() : 0;
    state.frozen = world->frozen;
    static_assert(XmbEntropy::maxLanes == XmbRibbon::maxLanes);
    for (int lane = 0; lane < m_laneCount; ++lane) {
        for (int x = 0; x < XmbEntropy::columns; ++x) {
            const float column = float(x * (XmbRibbon::columns - 1)) / (XmbEntropy::columns - 1);
            const int index = lane * XmbEntropy::columns + x;
            state.guide[index] = XmbRibbon::sample(m_guide, lane, column);
            state.wake[index] = XmbRibbon::sample(m_wake, lane, column);
        }
    }
    world->simulation.step(world->settings, state);
}

Motion::Sample Motion::basePose(const Particle &s, float time, const XmbRibbon::Field &guide) const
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
    const float carrier = XmbRibbon::sample(guide, s.lane, column);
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
    const bool cancelled = m_linkedSweep && m_cancellation != m_linkedSweep->cancellation;
    if (cancelled)
        m_cancellation = m_linkedSweep->cancellation;
    if (reset || cancelled) {
        m_impacts.clear();
        m_sweep = {};
        m_wake.fill(0.0f);
    }
    if (reset) {
        std::fill(m_fragments.begin(), m_fragments.end(), Fragment{});
    }
    m_previousGuide = m_guide;
    m_previousWake = m_wake;
    const auto &strings = entropyFrame();
    const bool separated = !strings.points.empty();
    const bool advancingWaves = !m_impacts.empty();
    const bool wasCritical = m_impacts.critical();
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
        // Do not let the debris from a sweep immediately trigger another one.
        m_impacts.advance(dt, {wakeHeight, wakeDepth, m_laneCount, pixelsPerColumn, reference.y() * 0.5f, mid},
                          !separated);
    }
    if (m_linkedSweep) {
        // Publish once, then use the shared simulation tick even on outputs
        // running at a different frame rate or resuming mid-sweep.
        auto &event = *m_linkedSweep;
        const bool following = event.start >= 0 && tick >= event.start
            && m_impacts.followSweep(float(tick - event.start) / ticksPerSecond,
                                     event.origin, event.intensity, event.recovery);
        if (!following && !wasCritical && m_impacts.critical() && tick >= event.start) {
            event.start = tick;
            event.origin = m_impacts.origin();
            event.intensity = m_settings.reaction.intensity;
            event.recovery = m_settings.reaction.recovery;
        }
    }
    m_previousSweep = m_sweep;
    const float sweep = m_impacts.sweepAmplitude();
    const float pitch = (m_settings.domainRight - m_settings.domainLeft) / (XmbRibbon::columns - 1);
    m_sweep = {m_settings.domainLeft + m_impacts.origin() * pitch, m_impacts.radiusColumns() * pitch,
               XmbRibbon::Wakes::width * pitch, sweep};
    const float agitation = m_impacts.instability();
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
    int impact = 0;
    for (std::size_t i = 0; i < m_particles.size(); ++i) {
        auto &s = m_particles[i];
        Sample sample = basePose(s, time, m_guide);
        const bool transportWrapped = sample.cycle != s.current.cycle;
        const bool finishingFlight = !reset && s.flightTicks > 0 && transportWrapped;
        const bool discontinuity = reset || (transportWrapped && !finishingFlight);
        if (discontinuity) {
            if (s.lane != s.initialLane) {
                s.lane = s.initialLane;
                sample = basePose(s, time, m_guide);
            }
            s.offset = {};
            s.gestureOrigin = {};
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
                    sample = basePose(s, time, m_guide);
                    s.offset = position - sample.pose.position;
                    const auto previousBase = basePose(s, float(m_tick) * timeScale, m_previousGuide);
                    s.velocity -= (sample.pose.position - previousBase.pose.position) / dt;
                    s.flightTicks = 0;
                    s.reattachTicks = reattachCooldown;
                }
                sample.pose.position = position;
            } else {
                // Limit sustained hover to one gesture's travel. A fading field
                // can stop pushing, but cannot pull the particle back.
                const auto travel = s.offset - s.gestureOrigin;
                QVector3D push;
                for (int axis = 0; axis < 3; ++axis) {
                    const float force = target[axis];
                    push[axis] = force - std::clamp(travel[axis], std::min(0.0f, force), std::max(0.0f, force));
                }
                const float settle = smooth(std::max(0.0f, (returnAge - softReturnTicks)
                    / (reattachCooldown - softReturnTicks)));
                const float stiffness = std::lerp(27.0f, 100.0f, settle);
                const float damping = std::lerp(10.0f, 13.0f, settle);
                const auto driven = s.velocity + (push * stiffness - s.velocity * damping) * dt;
                if (blend < 1.0f) {
                    // Blend two world-space displacements: a moving guide must not
                    // add its own acceleration to the first post-flight step.
                    const auto coast = coastVelocity((s.current.pose.position - s.previous.pose.position) / dt, target);
                    const auto carrierDelta = sample.pose.position - (s.current.pose.position - s.offset);
                    const auto relativeStep = (coast * dt - carrierDelta) * (1.0f - blend) + driven * (dt * blend);
                    s.velocity = relativeStep / dt;
                    s.offset += relativeStep;
                } else {
                    s.velocity = driven;
                    s.offset += s.velocity * dt;
                    if (target.isNull() && s.velocity.lengthSquared() < 1e-10f)
                        s.velocity = {};
                }
                sample.pose.position += s.offset;
                if (s.reattachTicks > 0) {
                    --s.reattachTicks;
                } else if (input.strength >= 1.15f && QVector2D(target.y(), target.z()).lengthSquared() > 0.17f * 0.17f
                           && QVector2D(travel.y(), travel.z()).lengthSquared() > 0.10f * 0.10f
                           && s.velocity.y() * travel.y() + s.velocity.z() * travel.z() > 0.065f) {
                    s.flightTicks = 1;
                    s.velocity = (sample.pose.position - s.current.pose.position) / dt;
                }
            }
            if (target.isNull())
                s.gestureOrigin = s.offset;
        }
        if (!discontinuity && !s.flightTicks && (sweep > 0 || agitation > 0 || separated)) {
            // Integrate displacement rather than snapping back to the carrier.
            const auto p = sample.pose.position;
            const float u = 0.5f + p.x() * particlePerspective(p.z()) * 0.5f / widthRatio;
            const float column = (u - m_settings.domainLeft) / pitch;
            const float impulse = sweep * m_impacts.crest(column);
            const float jitter = agitation * 0.075f * std::sin(waveTime * 13.0f + s.a * 47.0f);
            QVector3D delta = QVector3D(std::copysign(2.0f * impulse, column - m_impacts.origin()),
                                        impulse * (2.0f + s.c) + jitter, jitter * 0.5f) * dt;
            if (separated && s.lane < strings.lanes && column >= 0 && column <= XmbRibbon::columns - 1) {
                // Stable strand affinity. The previous tick's shape stirs nearby
                // particles without feeding the new contact back into this step.
                const int strand = std::min(int(s.a * strings.strands), strings.strands - 1);
                const auto *row = strings.points.data() + (s.lane * strings.strands + strand) * XmbEntropy::columns;
                const float fx = column * (XmbEntropy::columns - 1) / (XmbRibbon::columns - 1);
                const int x = std::min(int(fx), XmbEntropy::columns - 2);
                const float weight = std::lerp(row[x].entropy, row[x + 1].entropy, fx - x);
                const float dy = XmbRibbon::sample(m_guide, s.lane, column)
                    + std::lerp(row[x].y, row[x + 1].y, fx - x) - p.y();
                const float dz = std::lerp(row[x].z, row[x + 1].z, fx - x) - p.z();
                const float near = std::max(0.0f, 1.0f - (dy * dy + dz * dz) * 2.0f);
                const float orbit = 0.6f + std::lerp(row[x].glow, row[x + 1].glow, fx - x);
                delta += QVector3D(0, dy - dz * orbit, dz + dy * orbit) * (dt * weight * near);
            }
            sample.pose.position += delta;
            s.offset += delta;
            s.gestureOrigin += delta;
        }
        s.previous = reset ? sample : s.current;
        s.current = sample;
        if (int(i) == trail * m_settings.stride) {
            auto &contact = m_emitters[trail];
            if (reset) {
                contact.fragmentSlot = 0;
                contact.nextFragment = tick + 1 + (trail % 7);
            } else if (!discontinuity && !finishingFlight && tick >= contact.nextFragment) {
                emitFragment(trail, contact, s, tick);
            }
            ++trail;
        }
        if (int(i) == impact * m_contactStride) {
            auto &contact = m_contacts[impact++];
            const auto p = sample.pose.position;
            const float u = 0.5f + p.x() * 0.5f / widthRatio;
            const float x = XmbRibbon::column(u, m_settings.domainLeft, m_settings.domainRight);
            const float distance = p.y() - XmbRibbon::sample(m_guide, s.lane, x);
            if (discontinuity || sample.opacity <= 0.0f || s.previous.lane != s.current.lane) {
                contact.nextImpact = tick;
            } else if (tick >= contact.nextImpact) {
                const auto hit = XmbRibbon::crossing(contact.distance, distance, dt, m_settings.reaction.chain);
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
    advanceEntropy(tick, input, waveTime);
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

void Motion::emitFragment(int emitter, Emitter &contact, const Particle &particle, std::int64_t tick)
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
    out.entropy = entropyFrame();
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
    out.sweep = m_previousSweep * (1.0f - fraction) + m_sweep * fraction;
    out.calm = m_impacts.calm();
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
