#include "particlemotion.h"
#include "particlegeometry.h"
#include "particleframepolicy.h"
#include "particletrail.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>

using namespace XmbParticles;

namespace XmbParticles
{
struct MotionTestAccess
{
    static int flight(const Motion &motion) { return motion.m_particles.front().flightTicks; }
    static int reattach(const Motion &motion, std::size_t index = 0) { return motion.m_particles[index].reattachTicks; }
    static void prolongFlight(Motion &motion) { --motion.m_particles.front().flightTicks; }
    static void hit(Motion &motion, float column) { motion.m_impacts.hit(0, column, 0.11f); }
};
}

namespace
{
void advance(Motion &motion, double time, const Interaction &input = {})
{
    motion.advance(time, input, time - 137.0);
}

void check(bool condition, const char *message)
{
    if (!condition) {
        std::cerr << message << '\n';
        std::exit(1);
    }
}

float distance(const Pose &a, const Pose &b)
{
    return (a.position - b.position).length();
}

void checkWaveCoupling()
{
    Settings settings;
    settings.virtualSize = settings.referenceSize = {1920, 1080};
    settings.count = 100;
    settings.upper = settings.lower = 0;
    settings.center = 1;
    settings.speed = 0.0f; // Freeze transport to isolate the moving wave.
    settings.stride = 100;
    Motion sparse(settings);
    settings.stride = 1;
    Motion dense(settings);
    Frame initial, after, denser;
    constexpr double start = 137.0;
    advance(sparse, start);
    advance(dense, start);
    sparse.frame(start, 1.0f, initial);
    for (int tick = 1; tick <= 120; ++tick) {
        const double time = start + tick / 60.0;
        advance(sparse, time);
        advance(dense, time);
    }
    sparse.frame(start + 2.0, 1.0f, after);
    dense.frame(start + 2.0, 1.0f, denser);
    float waveMotion = 0.0f, feedback = 0.0f;
    for (std::size_t i = 0; i < after.sprites.size(); ++i) {
        const auto before = initial.sprites[i].pose.position;
        const auto a = after.sprites[i].pose.position;
        const auto b = denser.sprites[i].pose.position;
        check(std::abs(a.x() - before.x()) < 1e-6f && std::abs(a.z() - before.z()) < 1e-6f,
              "the ribbon must not override transport or depth");
        waveMotion = std::max(waveMotion, std::abs(a.y() - before.y()));
        feedback = std::max(feedback, std::abs(a.y() - b.y()));
    }
    check(waveMotion > 0.03f, "the moving ribbon guides the particles without a pointer");
    check(feedback < 1e-6f, "followers moving with the ribbon do not exert a continuous force");
    check(std::all_of(denser.wake.begin(), denser.wake.end(), [](float v) { return v == 0.0f; }),
          "no crossing means no wake");
}

void checkFragments()
{
    Settings settings;
    settings.virtualSize = settings.referenceSize = {1920, 1080};
    settings.count = settings.stride = 100;
    settings.domainLeft = -1.5f;
    settings.domainRight = 2.5f;
    settings.speed = 2.0f;
    Motion motion(settings);
    Frame frame, other;
    constexpr double start = 137.0;
    advance(motion, start);
    motion.frame(start, 1.0f, frame);
    check(frame.fragments.size() == fragmentSlots && std::none_of(frame.fragments.begin(), frame.fragments.end(),
          [](const auto &f) { return f.alpha > 0.0f; }), "an emitter starts with no visible fragments");
    const auto step = [&](int tick) {
        const double time = start + tick / 60.0;
        advance(motion, time);
        motion.frame(time, 1.0f, frame);
    };
    step(1);
    motion.frame(start + 2.0 / 60.0, 1.0f, other);
    const auto birth = other.sprites.front().pose;
    for (int tick = 2; tick <= 5; ++tick)
        step(tick);
    const auto young = frame.fragments.front();
    check(young.alpha > 0.0f && distance(young.pose, birth) < 0.035f,
          "the first fragment appears near the actual emission position");
    for (int tick = 6; tick <= 22; ++tick)
        step(tick);
    const auto older = frame.fragments.front();
    check(older.alpha > 0.0f && older.alpha < young.alpha && older.size < young.size,
          "an individual fragment fades and shrinks as it ages");
    check(older.pose.position.x() < young.pose.position.x()
          && older.pose.position.x() > frame.sprites.front().pose.position.x()
          && distance(older.pose, frame.sprites.front().pose) > 0.025f,
          "a fragment drifts independently instead of following the head or replaying a fixed point");
    motion.frame(start + 22.0 / 60.0, 0.25f, other);
    check(other.fragments.front().alpha == 0.0f, "shorter trail length cuts the lifetime, not the motion");
    for (int tick = 23; tick <= 70; ++tick)
        step(tick);
    check(frame.fragments.front().alpha == 0.0f && std::any_of(frame.fragments.begin() + 1, frame.fragments.end(),
          [](const auto &f) { return f.alpha > 0.0f; }), "old fragments expire while later emissions remain visible");
    advance(motion, start + 20.0);
    motion.frame(start + 20.0, 2.0f, frame);
    check(std::none_of(frame.fragments.begin(), frame.fragments.end(), [](const auto &f) { return f.alpha > 0.0f; }),
          "resuming after a long gap clears all stale fragments");
}

void checkPropagatingImpact()
{
    using namespace XmbRibbon;
    constexpr float dt = 1.0f / 60.0f;
    check(crossing(0.01f, 0.0001f, dt).amplitude == 0.0f, "approach alone does not cause an impact");
    check(crossing(-0.0002f, 0.0002f, dt).amplitude == 0.0f, "near-tangential contact stays quiet");
    const auto weak = crossing(-0.002f, 0.003f, dt);
    const auto strong = crossing(-0.009f, 0.009f, dt);
    check(weak.amplitude > 0.0f && strong.amplitude > weak.amplitude * 2.0f,
          "a higher relative crossing speed produces a stronger impact");
    check(std::abs(weak.fraction - 0.4f) < 1e-6f && crossing(0.009f, -0.009f, dt).amplitude == -strong.amplitude,
          "the source is interpolated at contact and the deflection follows the crossing direction");

    constexpr int origin = 128, row = 0;
    constexpr int start = row * columns;
    Wakes light, heavy;
    const Field flat{};
    const Geometry geometry{flat, flat, 1, 20.0f, 540.0f};
    Field a{}, b{};
    light.hit(row, origin, weak.amplitude);
    heavy.hit(row, origin, strong.amplitude);
    heavy.render(20.0f, b);
    check(std::abs(b[start + origin] - strong.amplitude) < 1e-6f, "the two fronts start at the contact");
    for (int i = 0; i < 12; ++i) {
        light.advance(dt, geometry);
        heavy.advance(dt, geometry);
    }
    light.render(20.0f, a);
    heavy.render(20.0f, b);
    const auto leftPeak = [=](const Field &f) {
        return std::max_element(f.begin() + start, f.begin() + start + origin) - f.begin();
    };
    const auto rightPeak = [=](const Field &f) {
        return std::max_element(f.begin() + start + origin, f.begin() + start + columns) - f.begin();
    };
    const auto left = leftPeak(b), right = rightPeak(b);
    check(left == start + origin - 18 && right == start + origin + 18 && b[start + origin] == 0.0f,
          "separate fronts travel away from the contact in both directions");
    check(leftPeak(a) == left && rightPeak(a) == right && b[left] > a[left] * 2.0f,
          "impact strength affects amplitude without changing propagation speed");
    check(b[left] > b[right] && b[left] < strong.amplitude,
          "the forward front is stronger and both fronts dissipate");
    check(std::all_of(b.begin(), b.begin() + start, [](float v) { return v == 0.0f; }) &&
          std::all_of(b.begin() + start + columns, b.end(), [](float v) { return v == 0.0f; }),
          "a traveling pulse stays on its own ribbon");
    // At 0.40x and 1080p, a strong forward front must still bend the ribbon
    // visibly after it has traveled away from the contact for 0.35 seconds.
    heavy.advance(0.15f, geometry);
    heavy.render(20.0f, b);
    check(b[leftPeak(b)] * (1080.0f * 0.5f * 0.4f) >= 6.0f,
          "the strong front remains legible as it travels, not just on the impact frame");
    heavy.advance(0.15f, geometry);
    heavy.render(20.0f, b);
    check(b[leftPeak(b)] > b[rightPeak(b)] && b[rightPeak(b)] > 0.0f,
          "the backward front does not overtake the forward front in amplitude late in the pulse");
    heavy.advance(0.8f, geometry);
    heavy.render(20.0f, b);
    check(b[origin - 117] > 0.003f && b[origin + 117] > 0.0f,
          "both fronts continue beyond 1300 pixels until the domain ends");
    heavy.advance(0.5f, geometry);
    heavy.render(20.0f, b);
    check(heavy.empty(), "open edges discard outgoing fronts without wrapping");
    check(std::all_of(b.begin(), b.end(), [](float v) { return v == 0.0f; }), "the fronts expire without a residual bend");
}

void checkDistanceAttenuation()
{
    using namespace XmbRibbon;
    constexpr int origin = 128;
    constexpr float pixelsPerColumn = 30.0f;
    const Field flat{};
    const Geometry geometry{flat, flat, 1, pixelsPerColumn, 540.0f};
    Wakes forward, backward;
    Field a{}, b{};
    forward.hit(0, origin, 0.10f);
    backward.hit(0, origin, 0.10f);
    forward.advance(330.0f / 1800.0f, geometry);
    for (int i = 0; i < 11; ++i)
        backward.advance(30.0f / 1800.0f, geometry);
    forward.render(pixelsPerColumn, a);
    backward.render(pixelsPerColumn, b);
    const float samePath = a[origin - 11] / 0.68f;
    check(samePath > 0.0f && std::abs(samePath - b[origin + 11] / 0.32f) < 1e-5f,
          "equal distances attenuate equally in either direction and independent of step subdivision");
    forward.advance(330.0f / 1800.0f, geometry);
    forward.render(pixelsPerColumn, a);
    check(a[origin - 22] > 0.0f && a[origin - 22] / 0.68f < samePath,
          "a front loses amplitude as the traveled distance increases");

    Field sloped{};
    for (int x = 0; x < columns; ++x)
        sloped[x] = float(x - origin) * (pixelsPerColumn / 540.0f);
    Wakes curved;
    curved.hit(0, origin, 0.10f);
    curved.advance(330.0f / 1800.0f, {sloped, flat, 1, pixelsPerColumn, 540.0f});
    curved.render(pixelsPerColumn, b);
    check(b[origin - 11] > 0.0f && b[origin - 11] / 0.68f < samePath,
          "a longer path at the same horizontal distance attenuates more");

    Field deeper;
    deeper.fill(0.1f);
    Wakes distant;
    distant.hit(0, origin, 0.10f);
    distant.advance(330.0f / 1800.0f, {flat, deeper, 1, pixelsPerColumn, 540.0f});
    distant.render(pixelsPerColumn, b);
    check(b[origin - 11] > 0.0f && b[origin - 11] / 0.68f < samePath - 1e-4f,
          "the same projected distance covers more of a flat guide at positive depth");
}

void checkWideRibbonSampling()
{
    using namespace XmbRibbon;
    constexpr int origin = 128;
    constexpr float pixelsPerColumn = 70.0f, dt = 1.0f / 60.0f;
    const Field flat{};
    Field wake{};
    Wakes wakes;
    wakes.hit(0, origin, 0.1f);
    float previous = 1.0f;
    for (int tick = 10; tick <= 25; ++tick) {
        wakes.advance(tick == 10 ? dt * 10.0f : dt, {flat, flat, 1, pixelsPerColumn, 540.0f});
        wakes.render(pixelsPerColumn, wake);
        const float peak = *std::max_element(wake.begin() + origin, wake.begin() + columns);
        check(peak > 0.0f && peak <= previous + 1e-6f,
              "the sampled crest must not brighten between steps on a wide desktop");
        previous = peak;
    }

    constexpr float widerPitch = 105.0f;
    Wakes wider;
    wider.hit(0, origin, 0.1f);
    wider.render(widerPitch, wake);
    const float initialShoulder = wake[origin - 1] / wake[origin];
    wider.advance(420.0f / 1800.0f, {flat, flat, 1, widerPitch, 540.0f});
    wider.render(widerPitch, wake);
    check(wake[origin - 5] / wake[origin - 4] > initialShoulder + 0.025f,
          "the front must widen even where the sampling grid sets its minimum width");
}

void checkRibbonTransfer()
{
    using namespace XmbRibbon;
    constexpr int origin = 134, meeting = 116;
    constexpr float pixelsPerColumn = 20.0f, dt = 1.0f / 60.0f;
    Field y{}, z{}, out{}, unshared{};
    for (int x = 0; x < columns; ++x) {
        y[columns + x] = std::clamp(float(x - meeting) * 0.038f, -0.6f, 0.6f);
        z[2 * columns + x] = 0.35f; // Coincides with the source in Y only.
    }
    const Geometry coupled{y, z, 3, pixelsPerColumn, 540.0f};
    const Geometry isolated{y, z, 1, pixelsPerColumn, 540.0f};
    Wakes crossingRibbons, singleRibbon;
    crossingRibbons.hit(0, origin, 0.10f);
    singleRibbon.hit(0, origin, 0.10f);
    const auto rowPeak = [](const Field &field, int row) {
        return std::max_element(field.begin() + row * columns, field.begin() + (row + 1) * columns);
    };

    for (int tick = 1; tick <= 25; ++tick) {
        crossingRibbons.advance(dt, coupled);
        singleRibbon.advance(dt, isolated);
        crossingRibbons.render(pixelsPerColumn, out);
        singleRibbon.render(pixelsPerColumn, unshared);
        check(*rowPeak(out, 2) == 0.0f, "screen overlap alone cannot transfer a wake across depth");
        if (tick == 4)
            check(*rowPeak(out, 1) == 0.0f, "transfer cannot start before the approaching front reaches the crossing");
        if (tick == 18) {
            const int frontColumn = origin - 27;
            const auto transmitted = rowPeak(out, 1);
            check(transmitted == out.begin() + columns + frontColumn && *transmitted > 0.004f,
                  "the receiving pulse continues beyond the intersection instead of lighting it in place");
            check(*transmitted < out[frontColumn] && out[frontColumn] + *transmitted < unshared[frontColumn],
                  "the transmitting front loses amplitude and the crossing dissipates part of it");
        }
    }
    for (int tick = 0; tick < 60; ++tick)
        crossingRibbons.advance(dt, coupled);
    crossingRibbons.render(pixelsPerColumn, out);
    check(*rowPeak(out, 1) > 0.0f, "the transferred wave continues to the edge");
    crossingRibbons.advance(0.5f, coupled);
    crossingRibbons.render(pixelsPerColumn, out);
    check(*rowPeak(out, 0) == 0.0f && *rowPeak(out, 1) == 0.0f, "transfer cannot prolong the original pulse indefinitely");
}

Interaction aimedAt(const Settings &settings, const Pose &pose)
{
    const auto p = pose.position;
    const float perspective = particlePerspective(p.z());
    Interaction input;
    input.pointer = {float(settings.virtualSize.width() * 0.5 + p.x() * perspective * settings.referenceSize.width() * 0.5 + 55),
                     float(settings.virtualSize.height() * 0.5 - p.y() * perspective * settings.referenceSize.height() * 0.5)};
    input.strength = 1.0f;
    return input;
}

void checkLaneCapture()
{
    Settings settings;
    settings.virtualSize = settings.referenceSize = {1920, 1080};
    settings.count = 800;
    settings.stride = 1;
    settings.center = 3;
    settings.upper = settings.lower = 0;
    settings.spacing = 0.36f;
    settings.style = 1;
    const auto sweep = [&](float strength) {
        Motion motion(settings);
        Frame initial, frame;
        advance(motion, 137.0);
        motion.frame(137.0, 1.0f, initial);
        Frame previous = initial;
        int switches = 0;
        int retained = 0;
        for (int tick = 1; tick <= 200; ++tick) {
            Interaction input;
            if (tick <= 140) {
                input.pointer = {960.0f + 610.0f * std::sin(tick * 0.040f),
                                 540.0f + 190.0f * std::cos(tick * 0.13f)};
                input.flow = {-8.0f, 0.0f};
                input.radius = 2.5f;
                input.strength = strength;
            }
            const double t = 137.0 + tick / 60.0;
            advance(motion, t, input);
            motion.frame(t, 1.0f, frame);
            for (std::size_t i = 0; i < frame.sprites.size(); ++i) {
                const auto &head = frame.sprites[i];
                const auto &old = previous.sprites[i];
                if (head.lane != old.lane && head.pose.drift >= old.pose.drift) {
                    ++switches;
                    check(distance(head.pose, old.pose) < 0.075f,
                          "capture changes the carrier without teleporting the particle");
                    const auto lane = XmbRibbon::lane(1, int(head.lane), 3, settings.groupOffset, settings.spacing);
                    const auto guide = [&](const Pose &pose, float time) {
                        const float u = 0.5f + pose.position.x() * 0.5f;
                        const float column = XmbRibbon::column(u, 0.0f, 1.0f);
                        const auto at = [&](float x) {
                            const float sampleU = x / float(XmbRibbon::columns - 1);
                            return XmbRibbon::centerline(sampleU, sampleU * 2.0f - 1.0f, time, settings.waveSpeed, false, lane);
                        };
                        const float left = std::floor(column);
                        return QVector2D(std::lerp(at(left), at(std::min(left + 1.0f, float(XmbRibbon::columns - 1))), column - left),
                            XmbRibbon::centerDepth(u, time, settings.waveSpeed, false, lane));
                    };
                    const auto v = (head.pose.position - old.pose.position) * 60.0f;
                    const auto carrier = (guide(head.pose, (tick - 1) / 60.0f) - guide(old.pose, (tick - 2) / 60.0f)) * 60.0f;
                    check((QVector2D(v.y(), v.z()) - carrier).length() <= 0.191f - 0.90f * v.x(),
                          "capture requires compatible motion relative to the moving guide");
                    for (std::size_t slot = i * fragmentSlots; slot < (i + 1) * fragmentSlots; ++slot) {
                        const auto &fragment = frame.fragments[slot];
                        const auto &before = previous.fragments[slot];
                        if (fragment.alpha > 0.05f && before.alpha > 0.05f && before.lane == old.lane) {
                            check(fragment.lane == before.lane && distance(fragment.pose, before.pose) < 0.04f,
                                  "a live fragment keeps its motion and birth lane when its emitter switches");
                            ++retained;
                        }
                    }
                }
            }
            std::swap(previous, frame);
        }
        if (switches)
            check(retained > 0, "the capture fixture must observe previously shed fragments");
        return switches;
    };
    check(sweep(0.65f) == 0, "a weak sweep never changes ownership");
    check(sweep(2.1f) > 0, "a strong sweep can detach a particle and hand it to a nearby flow");
}

void checkDetachedReturn()
{
    Settings settings;
    settings.virtualSize = settings.referenceSize = {1920, 1080};
    settings.count = settings.stride = 100;
    settings.upper = settings.lower = 0;
    settings.center = 1;
    settings.speed = 0.0f;
    settings.style = 1;
    Motion motion(settings);
    Frame frame;
    constexpr double start = 137.0;
    const auto step = [&](int tick, const Interaction &input) {
        const double time = start + tick / 60.0;
        motion.advance(time, input, 0.0);
        motion.frame(time, 1.0f, frame);
        return frame.sprites.front().pose;
    };
    const auto origin = step(0, {});
    Interaction input = aimedAt(settings, origin);
    input.pointer += QVector2D(-55.0f, 160.0f);
    input.strength = 3.0f;
    input.radius = 2.5f;
    for (int tick = 1; tick <= 10; ++tick)
        step(tick, input);
    const auto released = step(11, {});
    auto peak = distance(released, origin);
    for (int tick = 12; tick <= 23; ++tick)
        peak = std::max(peak, distance(step(tick, {}), origin));
    check(peak > distance(released, origin) + 0.06f,
          "a strong gesture leaves enough momentum to keep moving after release");
    for (int tick = 24; tick <= 185; ++tick)
        step(tick, {});
    check(distance(frame.sprites.front().pose, origin) >= peak - 1e-4f,
          "a detached particle must not spring back after release");
}

void checkWorldSpaceHandoff()
{
    Settings settings;
    settings.virtualSize = settings.referenceSize = {1920, 1080};
    settings.count = settings.stride = 100;
    settings.upper = settings.lower = 0;
    settings.center = 1;
    settings.speed = 0.0f;
    settings.style = 1;
    Motion motion(settings);
    Frame actual, expected;
    constexpr double start = 137.0;
    advance(motion, start);
    motion.frame(start, 1.0f, actual);
    auto input = aimedAt(settings, actual.sprites.front().pose);
    input.pointer += QVector2D(-55.0f, 160.0f);
    input.strength = 3.0f;
    input.radius = 2.5f;
    for (int tick = 1; tick <= 80; ++tick) {
        const double time = start + tick / 60.0;
        const auto gesture = tick <= 10 ? input : Interaction{};
        if (MotionTestAccess::flight(motion) != 22) {
            advance(motion, time, gesture);
            continue;
        }
        Motion coasting = motion;
        MotionTestAccess::prolongFlight(coasting);
        advance(motion, time, gesture);
        advance(coasting, time, gesture);
        check(MotionTestAccess::reattach(motion) > 0 && MotionTestAccess::flight(coasting) > 0,
              "the replay must reach a real handoff while the comparison head is still flying");
        advance(motion, time + 1.0 / 60.0);
        advance(coasting, time + 1.0 / 60.0);
        motion.frame(time + 2.0 / 60.0, 1.0f, actual);
        coasting.frame(time + 2.0 / 60.0, 1.0f, expected);
        check(distance(actual.sprites.front().pose, expected.sprites.front().pose) < 1e-5f,
              "the first post-handoff step must coast in world space even when the guide moves");
        return;
    }
    check(false, "the fixture must actually detach the particle before testing the handoff");
}

void checkLinkedSweep()
{
    Settings s;
    s.virtualSize = {4480, 1080};
    s.referenceSize = {1920, 1080};
    s.domainLeft = -1.5f;
    s.domainRight = 2.5f;
    s.count = 100;
    s.speed = 0;
    s.wakeWrap = true;
    s.reaction = {true, true, 2, 0.5f, 2, 3};
    auto shared = std::make_shared<LinkedSweep>();
    Motion source(s, shared);
    s.reaction = {};
    Motion other(s, shared), isolated(s);
    Frame a, b, c;
    bool left = false, right = false, calm = false;
    for (int tick = 0; tick <= 420; ++tick) {
        const double time = 137.0 + tick / 60.0;
        advance(source, time);
        if (tick < 30) {
            for (int x = 16; x < 256; x += 32) {
                MotionTestAccess::hit(source, x - 0.25f);
                MotionTestAccess::hit(source, x + 0.25f);
            }
        }
        if (tick % 2)
            continue;
        advance(other, time);
        advance(isolated, time);
        source.frame(time, 1, a);
        other.frame(time, 1, b);
        isolated.frame(time, 1, c);
        check(c.sweep.w() == 0 && c.calm == 0, "independent desktops never receive a linked event");
        check(std::abs(a.calm - b.calm) < 0.001f, "linked recovery follows the source duration");
        calm |= b.calm > 0.95f;
        if (a.sweep.w() > 0.01f)
            check((a.sweep - b.sweep).length() < 0.001f, "different monitor settings must share the same sweep");
        left |= b.wake[110] > 0.45f;
        right |= b.wake[145] > 0.45f;
    }
    check(left && right && calm && b.calm == 0, "the shared crest must cross both outputs and recover");
}

void checkReactionFromParticles()
{
    Settings s;
    s.virtualSize = s.referenceSize = {1920, 1080};
    s.domainLeft = -1.5f;
    s.domainRight = 2.5f;
    s.reaction = {true, true};
    s.stride = 800;
    Motion motion(s);
    Frame frame;
    bool swept = false;
    for (int tick = 0; tick < 600; ++tick) {
        const float t = tick / 60.0f;
        const Interaction gesture{.pointer = {960 + 780 * std::sin(3*t), 540 + 320 * std::sin(5*t)},
                                  .zoomOffset = {576, 324}, .zoom = 0.4f, .radius = 2.5f, .strength = 2.05f};
        const double time = 137.0 + tick / 60.0;
        motion.advance(time, gesture, t);
        motion.frame(time, 1, frame);
        swept |= frame.sweep.w() > 0.25f;
        if (swept && frame.calm > 0.95f)
            return;
    }
    check(false, "particle crossings must drive the sweep and calm even with sparse trails");
}

void checkReaction()
{
    using namespace XmbRibbon;
    Field flat{}, depth{}, out{};
    std::fill_n(depth.begin() + columns, columns, 1.0f);
    const Geometry g{flat, depth, 2, 30.0f, 540.0f};
    constexpr float dt = 1.0f / 60.0f;
    for (bool wrap : {false, true}) {
        const ReactionSettings settings{true, true, 2.0f, 0.5f, 1.0f, 2.0f};
        Wakes local(wrap, settings), spread(wrap, settings), chainOnly(wrap, {true});
        for (int i = 0; i < 8; ++i) {
            for (float dx : {-1.0f, 1.0f}) {
                local.hit(0, 80 + dx, 0.11f);
                spread.hit(0, 16 + 32 * i + dx, 0.11f);
                chainOnly.hit(0, 16 + 32 * i + dx, 0.11f);
            }
        }
        local.advance(dt, g);
        check(!local.critical(), "a single hotspot cannot cause global criticality");
        Wakes standard(wrap, {true, true});
        for (int x = 16; x < 256; x += 32) {
            standard.hit(0, x - 1, 0.11f);
            standard.hit(0, x + 1, 0.11f);
        }
        for (int i = 0; i < 600; ++i) {
            standard.advance(dt, g);
            check(!standard.critical(), "a single burst must not sustain its own critical reaction");
        }
        bool triggered = false, swept = false;
        for (int i = 0; i < 360; ++i) {
            spread.advance(dt, g);
            chainOnly.advance(dt, g);
            check(!chainOnly.critical(), "chain reactions alone cannot trigger the reset");
            triggered |= spread.critical();
            spread.render(30, out);
            for (float v : out)
                check(std::isfinite(v) && std::abs(v) <= 0.65f, "reaction remains bounded");
            swept |= *std::max_element(out.begin() + columns, out.begin() + 2 * columns) > 0.16f;
        }
        check(triggered, "distributed collisions must trigger criticality");
        check(swept, "mega wave reaches even a depth-isolated ribbon");
        check(spread.empty() && !spread.critical(), "recovery clears all circulating waves");
        spread.hit(0, 10, 0.1f);
        spread.render(30, out);
        check(out[10] > 0.09f, "ordinary hits resume after recovery");
    }
}

void checkWaveCollisions()
{
    using namespace XmbRibbon;
    Field flat{}, depth{}, out{}, single{}, normal{}, separated{};
    std::fill_n(depth.begin() + columns, columns, 1.0f);
    const Geometry geometry{flat, depth, 2, 30.0f, 540.0f};
    for (bool wrap : {false, true}) {
        Wakes pair(wrap), isolated(wrap), separate(wrap);
        pair.hit(0, 108, 0.06f);
        pair.hit(0, 148, -0.06f);
        isolated.hit(0, 148, -0.06f);
        separate.hit(1, 108, 0.06f);
        separate.hit(0, 148, -0.06f);
        for (int tick = 1; tick <= 50; ++tick) {
            for (auto *waves : {&pair, &isolated, &separate})
                waves->advance(1.0f / 60.0f, geometry);
            pair.render(30, out);
            if (tick == 19)
                check(out[128] < 0, "approaching crests must not trigger an early shock");
            if (tick == 20)
                check(out[128] < -0.025f, "opposite signed waves produce a shock at contact");
        }
        isolated.render(30, single);
        separate.render(30, separated);
        check(std::equal(single.begin(), single.begin() + columns, separated.begin()),
              "waves on separate ribbons do not collide");
        check(out[83] < -0.003f && out[173] < -0.003f && out[128] == 0,
              "the new wave radiates both ways beyond the original crests");
        if (!wrap)
            normal = single;
        else
            check(std::abs(single[98]) > 1.5f * std::abs(normal[98]),
                  "Pac-Man waves retain more strength along the ribbon");
        Wakes seam(wrap);
        seam.hit(0, 236, 0.06f);
        seam.hit(0, 20, 0.06f);
        seam.advance(50.0f / 60.0f, geometry);
        seam.render(30, out);
        check(wrap ? out[45] > 0.003f && out[211] > 0.003f : out[45] == 0 && out[211] == 0,
              "only wrapped waves collide across the seam and use the remaining substep");
    }
}

void checkWakeEdges()
{
    using namespace XmbRibbon;
    Settings settings;
    settings.virtualSize = settings.referenceSize = {1920, 1080};
    settings.domainLeft = -1.5f;
    settings.domainRight = 2.5f;
    settings.count = settings.stride = 100;
    settings.speed = 0.0f;
    settings.upper = settings.lower = 0;
    settings.center = 1;
    for (bool wrap : {false, true}) {
        settings.wakeWrap = wrap;
        for (int edge : {0, columns - 1}) {
            Motion motion(settings);
            motion.advance(137.0, {}, 0.0);
            MotionTestAccess::hit(motion, edge);
            Frame frame;
            for (int tick = 1; tick <= 275; ++tick) {
                const double time = 137.0 + tick / 60.0;
                motion.advance(time, {}, 0.0);
                motion.frame(time, 1.0f, frame);
                if (wrap)
                    check(std::abs(frame.wake[0] - frame.wake[columns - 1]) < 1e-5f,
                          "wrapped wave shoulders must match across the seam");
                if (tick == 16) {
                    const int opposite = edge == 0 ? columns - 17 : 16;
                    check(wrap ? frame.wake[opposite] > 0.01f : frame.wake[opposite] == 0.0f,
                          "only Pac-Man mode propagates across either edge");
                }
            }
            const float peak = *std::max_element(frame.wake.begin(), frame.wake.end());
            check(wrap ? peak > 0.0f && peak < 0.03f : peak == 0.0f,
                  "a full circuit retains attenuation, while open boundaries clear");
        }
    }

    Wakes busy(true);
    for (int i = 0; i < 192; ++i)
        busy.hit(0, 64.0f, 0.001f);
    busy.hit(1, 128.0f, -0.10f);
    Field field{};
    busy.render(30.0f, field);
    check(std::abs(field[columns + 128] + 0.13f) < 1e-6f,
          "circulating waves must not block new particle impacts at capacity");
}

void checkWakeAffectsOnlyRibbon()
{
    Settings settings;
    settings.virtualSize = settings.referenceSize = {1920, 1080};
    settings.count = settings.stride = 100;
    settings.upper = settings.lower = 0;
    settings.center = 1;
    settings.domainLeft = -1.5f;
    settings.domainRight = 2.5f;
    settings.speed = 0.0f;
    Motion pulse(settings);
    Frame view, comparison;
    constexpr double start = 137.0;
    pulse.advance(start, {}, 0.0);
    pulse.frame(start, 1.0f, view);
    const auto position = view.sprites.front().pose.position;
    const auto column = XmbRibbon::column(0.5f + position.x() * particlePerspective(position.z()) * 0.5f,
                                          settings.domainLeft, settings.domainRight);
    Motion control = pulse;
    MotionTestAccess::hit(pulse, column);
    for (int tick = 1; tick <= 8; ++tick) {
        const double time = start + tick / 60.0;
        pulse.advance(time, {}, 0.0);
        control.advance(time, {}, 0.0);
        pulse.frame(time + 1.0 / 60.0, 1.0f, view);
        control.frame(time + 1.0 / 60.0, 1.0f, comparison);
        if (tick == 1)
            check(XmbRibbon::sample(view.wake, 0, column) > 0.06f, "a collision must still bend the ribbon");
        for (std::size_t i = 0; i < view.sprites.size(); ++i)
            check(view.sprites[i].pose.position == comparison.sprites[i].pose.position,
                  "the ribbon wake must not move particles or their fog anchors");
        for (std::size_t i = 0; i < view.fragments.size(); ++i)
            check(view.fragments[i].pose.position == comparison.fragments[i].pose.position,
                  "the ribbon wake must not move particle trails");
    }
}

void checkClickReturn()
{
    Settings settings;
    settings.virtualSize = {4480, 1080};
    settings.referenceSize = {1920, 1080};
    settings.domainLeft = -1.5f;
    settings.domainRight = 2.5f;
    settings.speed = 1.5f;
    settings.waveSpeed = 0.2f;
    settings.count = XmbParticles::maximumCount;
    settings.stride = 100;
    settings.style = 2;
    settings.upper = settings.center = settings.lower = 3;
    settings.groupOffset = 1.35f;
    settings.spacing = 0.7f;
    const auto project = [](const Pose &pose) {
        const auto p = pose.position;
        return QVector2D(960.0f * p.x(), -540.0f * p.y()) * (0.4f * particlePerspective(p.z()));
    };
    Motion motion(settings);
    Frame earlier, previous, current;
    std::vector<bool> wasReturning(settings.count);
    float strength = 0.0f;
    float depthChange = 0.0f, lateReturnChange = 0.0f;
    int crossings = 0;
    int lateReturnSamples = 0;
    constexpr int releaseTick = 84;
    for (int tick = 0; tick <= releaseTick + 150; ++tick) {
        const bool pressed = tick >= 70 && tick < releaseTick;
        strength += ((pressed ? 0.0f : 2.05f) - strength)
            * (1.0f - std::exp(-(pressed ? 11.0f : 3.0f) / 60.0f));
        const float sweep = std::min(tick, 68) * 0.072f;
        const Interaction input{.pointer = {2240.0f + 480.0f * std::sin(sweep), 540.0f + 100.0f * std::cos(sweep)},
                                .zoomOffset = {1344.0f, 324.0f}, .zoom = 0.4f, .radius = 2.5f, .strength = strength};
        advance(motion, 137.0 + tick / 60.0, input);
        motion.frame(137.0 + tick / 60.0, 2.0f, current);
        check(current.sprites.size() == std::size_t(settings.count), "the motion frame must contain all configured particles");
        if (tick >= 70) {
            for (std::size_t i = 0; i < current.sprites.size(); ++i) {
                const bool returning = MotionTestAccess::reattach(motion, i) > 0;
                const bool checkReturn = tick >= releaseTick + 30 && wasReturning[i];
                wasReturning[i] = returning;
                const auto &a = earlier.sprites[i].pose;
                const auto &b = previous.sprites[i].pose;
                const auto &c = current.sprites[i].pose;
                const bool checkDepth = tick <= 100 && a.position.z() < -1.2f && c.position.z() >= -1.2f;
                if (c.drift < a.drift || (!checkDepth && !checkReturn))
                    continue;
                const auto position = project(c);
                if (std::abs(position.x()) < 2240.0f && std::abs(position.y()) < 540.0f) {
                    const float change = (position - 2.0f * project(b) + project(a)).length();
                    if (checkDepth) {
                        depthChange = std::max(depthChange, change);
                        ++crossings;
                    }
                    if (checkReturn) {
                        lateReturnChange = std::max(lateReturnChange, change);
                        ++lateReturnSamples;
                    }
                }
            }
        }
        std::swap(earlier, previous);
        std::swap(previous, current);
    }
    check(crossings > 0, "the click fixture must bring visible particles back across the old depth limit");
    check(depthChange < 4.0f, "visible particles returning after a click must not kick at the depth limit");
    check(lateReturnSamples > 0, "the click replay must include visible particles settling late after release");
    check(lateReturnChange < 2.0f, "the return spring must not brake visible particles abruptly as hover settles");
}

void checkFlightAtTransportWrap()
{
    Settings settings;
    settings.virtualSize = {4480, 1080};
    settings.referenceSize = {1920, 1080};
    settings.domainLeft = -1.5f;
    settings.domainRight = 2.5f;
    settings.count = 800;
    settings.speed = 4.0f;
    settings.style = 1;
    settings.upper = settings.lower = 0;
    settings.center = 1;
    Motion control(settings), motion(settings);
    constexpr std::size_t particle = 448;
    const auto seeds = build(settings.count, false, 1.0).spriteVertices;
    const double rate = 0.16 * settings.speed * (0.055 + seeds[particle * 4] * 0.035)
        * settings.referenceSize.width() / settings.virtualSize.width();
    const double phase = seeds[particle * 4 + 1] * 50.0;
    const double wrap = (std::ceil(phase + 6.0 * rate) - phase) / rate;
    const double start = (std::floor(wrap * 60.0) - 18.0) / 60.0;
    Frame idle, active;
    control.advance(start, {}, 0.0);
    motion.advance(start, {}, 0.0);
    motion.frame(start, 1.0f, active);
    const auto screen = [](const Pose &pose) {
        const auto p = pose.position;
        const float perspective = particlePerspective(p.z());
        return (QVector2D(2240.0f, 540.0f) + QVector2D(960.0f * p.x(), -540.0f * p.y()) * perspective)
            * 0.5f + QVector2D(3060.0f, 270.0f);
    };
    bool faded = false, respawned = false;
    for (int tick = 1; tick <= 50; ++tick) {
        const auto previous = active.sprites[particle];
        Interaction input;
        if (tick <= 26) {
            input = {.pointer = screen(previous.pose) + QVector2D(0.0f, -160.0f), .zoomOffset = {3060.0f, 270.0f},
                     .zoom = 0.5f, .radius = 2.5f, .strength = 3.0f};
        }
        const double elapsed = tick / 60.0;
        control.advance(start + elapsed, {}, elapsed);
        control.frame(start + elapsed, 1.0f, idle);
        motion.advance(start + elapsed, input, elapsed);
        motion.frame(start + elapsed, 1.0f, active);
        const auto &head = active.sprites[particle];
        if (head.alpha < 1.0f && head.pose.drift > 0.9f && idle.sprites[particle].pose.drift < 0.1f) {
            check(distance(head.pose, previous.pose) < 0.075f && head.alpha <= previous.alpha,
                  "the old head continues in world space while fading after transport wraps");
            faded = true;
        }
        if (faded && head.pose.drift < 0.1f && head.alpha > 0.0f) {
            check(previous.alpha < 0.001f, "a flying head must reach zero opacity before respawn");
            respawned = true;
            break;
        }
    }
    check(faded && respawned, "the fixture must hit and finish a wrap during flight");
}

void checkCursorProducesImpact()
{
    Settings settings;
    settings.virtualSize = settings.referenceSize = {1920, 1080};
    settings.count = 100;
    settings.stride = 100;
    settings.upper = settings.lower = 0;
    settings.center = 1;
    settings.speed = 0.0f;
    settings.style = 1;
    Motion motion(settings);
    Frame frame;
    constexpr double begin = 137.0;
    motion.advance(begin, {}, 0.0);
    motion.frame(begin, 1.0f, frame);
    const auto p = frame.sprites[0].pose.position;
    const auto lane = XmbRibbon::lane(1, 0, 1, settings.groupOffset, settings.spacing);
    const float guide = XmbRibbon::centerline(0.5f + p.x() * 0.5f, p.x(), 0.0f, 1.0f, false, lane);
    const float yPush = p.y() < guide ? -100.0f : 100.0f;
    bool emitted = false;
    for (int i = 1; i <= 30 && !emitted; ++i) {
        auto input = aimedAt(settings, frame.sprites[0].pose);
        input.pointer += QVector2D(-55.0f, yPush);
        input.strength = 4.0f;
        input.radius = 2.5f;
        const double time = begin + i / 60.0;
        motion.advance(time, input, 0.0);
        motion.frame(time, 1.0f, frame);
        emitted = std::any_of(frame.wake.begin(), frame.wake.begin() + XmbRibbon::columns,
                              [](float h) { return std::abs(h) > 0.025f; });
    }
    check(emitted, "a cursor-driven crossing emits a visible impulse through the simulation");
    const auto peak = std::max_element(frame.wake.begin(), frame.wake.begin() + XmbRibbon::columns,
        [](float a, float b) { return std::abs(a) < std::abs(b); });
    const auto hitPose = frame.sprites[0].pose.position;
    const float projectedU = 0.5f + 0.5f * hitPose.x() * particlePerspective(hitPose.z());
    check(std::abs(float(peak - frame.wake.begin()) - XmbRibbon::column(projectedU, 0.0f, 1.0f)) < 2.0f,
          "the impulse starts at the projected head rather than the unprojected particle position");
    motion.advance(begin + 5.0, {}, 0.0);
    motion.frame(begin + 5.0, 1.0f, frame);
    check(std::all_of(frame.wake.begin(), frame.wake.end(), [](float h) { return h == 0.0f; }),
          "resuming after a gap does not resurrect an impact");
}

void checkLongGapResetMatchesFreshWorld()
{
    Settings settings;
    settings.virtualSize = settings.referenceSize = {1920, 1080};
    settings.count = 100;
    settings.stride = 100;
    Motion resumed(settings), fresh(settings);
    Interaction impulse;
    impulse.pointer = {960.0f, 540.0f};
    impulse.flow = {30.0f, -12.0f};
    impulse.strength = 1.8f;
    advance(resumed, 137.0);
    advance(resumed, 137.1, impulse);
    advance(resumed, 137.2, impulse);

    // A long gap resets temporal samples even when transport has wrapped meanwhile.
    advance(resumed, 160.0);
    advance(fresh, 160.0);
    Frame resumedFrame, freshFrame;
    resumed.frame(160.0, 1.0f, resumedFrame);
    fresh.frame(160.0, 1.0f, freshFrame);
    check(resumedFrame.sprites.size() == freshFrame.sprites.size()
              && resumedFrame.fragments.size() == freshFrame.fragments.size(),
          "a long-gap reset preserves the fresh world's frame dimensions");
    for (std::size_t i = 0; i < resumedFrame.sprites.size(); ++i) {
        check(distance(resumedFrame.sprites[i].pose, freshFrame.sprites[i].pose) < 1e-6f
                  && resumedFrame.sprites[i].alpha == freshFrame.sprites[i].alpha
                  && resumedFrame.sprites[i].lane == freshFrame.sprites[i].lane,
              "a long-gap reset discards stale particle samples, cycles and flight state");
    }
    for (std::size_t i = 0; i < resumedFrame.fragments.size(); ++i) {
        check(distance(resumedFrame.fragments[i].pose, freshFrame.fragments[i].pose) < 1e-6f
                  && resumedFrame.fragments[i].alpha == freshFrame.fragments[i].alpha
                  && resumedFrame.fragments[i].size == freshFrame.fragments[i].size,
              "a long-gap reset discards stale fragments");
    }
    for (std::size_t i = 0; i < resumedFrame.wake.size(); ++i) {
        check(resumedFrame.wake[i] == freshFrame.wake[i],
              "a long-gap reset discards stale wakes");
    }
}

void checkParticleFrameFallbackPolicy()
{
    using XmbParticles::FrameRenderMode;
    using XmbParticles::frameRenderMode;
    Frame complete;
    complete.sprites.resize(4);
    complete.fragments.resize(2);
    check(frameRenderMode(true, true, complete, 4, 2) == FrameRenderMode::Volumetric,
          "a complete volumetric snapshot uses volumetric rendering");
    check(frameRenderMode(true, true, complete, 5, 2) == FrameRenderMode::Pseudo2D,
          "an incomplete volumetric snapshot falls back without hiding particles");
    check(frameRenderMode(false, true, complete, 4, 2) == FrameRenderMode::Pseudo2D,
          "pseudo-2D rendering does not require a motion snapshot");
    check(frameRenderMode(true, false, complete, 4, 2) == FrameRenderMode::Pseudo2D,
          "a complete but invalidated old snapshot cannot be rendered as current");
}

void checkTrailPacking()
{
    using namespace XmbParticles;
    std::vector<MotionVertex> fragments(fragmentSlots * 2);
    for (auto &fragment : fragments)
        fragment.alpha = 0.0f;
    fragments[1] = {{{1.0f, 2.0f, 3.0f}, 0.0f}, 0.3f, 0.9f, 1.0f};
    fragments[fragmentSlots + 2] = {{{4.0f, 5.0f, 6.0f}, 0.0f}, 0.7f, 0.8f, 2.0f};
    fragments[fragmentSlots + 3] = {{{50.0f, 5.0f, 6.0f}, 0.0f}, 0.7f, 0.8f, 2.0f};

    const std::vector<float> seeds{0.1f, 0.2f, 0.3f, 0.4f, 0.5f, 0.6f};
    std::vector<TrailVertex> packed;
    const ParticleBounds bounds{-10.0f, 10.0f, -10.0f, 10.0f};
    packTrails(fragments, seeds, bounds, packed);
    check(packed.size() == 2, "only live trail slots in range are packed");
    check(packed[0].seed == QVector3D(0.1f, 0.2f, 0.3f) &&
              packed[1].seed == QVector3D(0.4f, 0.5f, 0.6f),
          "compaction keeps emitter seeds and draw order across empty slots");
    const auto &last = fragments[fragmentSlots + 2];
    check(packed[1].position == last.pose.position && packed[1].alpha == last.alpha &&
              packed[1].size == last.size && packed[1].lane == last.lane,
          "compaction preserves trail motion and appearance");

    fragments[1].alpha = 0.0f;
    fragments[fragmentSlots + 2].alpha = 0.0f;
    packTrails(fragments, seeds, bounds, packed);
    check(packed.empty(), "expired trails are removed from the reused buffer");
}

void checkParticleViewportCulling()
{
    using namespace XmbParticles;
    const QSize framebuffer{3200, 1800};
    const QPointF origin{1920, 360};
    const QSizeF viewport{2560, 1440};
    const QSizeF scene{4480, 1800};
    const QSizeF reference{1920, 1080};
    const QVector2D offset{300, -230};
    for (float zoom : {0.4f, 1.0f, 3.5f}) {
        for (bool mirrored : {false, true}) {
            const ParticleView view{scene, reference, viewport, origin, offset, zoom, mirrored};
            const auto sprites = view.spriteBounds(framebuffer, {3.0f, 8.0f, 12.0f}, 3, 0);
            const auto trails = view.trailBounds(framebuffer, {3.0f, 8.0f, 12.0f}, 3);
            for (float z : {-1.6f, 0.0f, 1.6f}) {
                const double scale = zoom * particlePerspective(z);
                const auto positionAt = [&](double x, double y) {
                    return QVector3D(
                        float((x - offset.x() - scene.width() * 0.5 * zoom) / (reference.width() * 0.5 * scale)),
                        (mirrored ? 1.f : -1.f) *
                            float((y - offset.y() - scene.height() * 0.5 * zoom) / (reference.height() * 0.5 * scale)),
                        z);
                };
                const double left = origin.x(), right = left + viewport.width();
                const double top = origin.y(), bottom = top + viewport.height();
                check(sprites.contains(positionAt(left, top)) && sprites.contains(positionAt(right, bottom)),
                      "sprite centers on output edges survive projection and rounding");
                check(sprites.contains(positionAt(left - 3.0, top)) && sprites.contains(positionAt(right, bottom + 3.0)),
                      "sprite footprints near both output edges are retained");
                check(!sprites.contains(positionAt(left - 200.0, top)) && !sprites.contains(positionAt(right, bottom + 200.0)),
                      "distant sprites are culled");
                check(trails.contains(positionAt(left - 3.0, top)) && trails.contains(positionAt(right, bottom + 3.0)),
                      "trail footprints near both output edges are retained");
                check(!trails.contains(positionAt(left - 200.0, top)) && !trails.contains(positionAt(right, bottom + 200.0)),
                      "distant trails are culled");
            }
        }
    }

    const std::vector<MotionVertex> sprites{{{{6, 0, 0}, 0.1f}, 0.2f, 1.0f, 0.0f},
                                           {{{0, 1, 0}, 0.3f}, 0.4f, 1.0f, 1.0f}};
    const std::vector<float> seeds{0.1f, 0.2f, 0.3f, 0.0f, 0.4f, 0.5f, 0.6f, 1.0f};
    std::vector<SpriteVertex> packed;
    packVisibleSprites(sprites, seeds, {-1, 1, -1, 1}, packed);
    check(packed.size() == 1 && packed.front().seed == QVector3D(0.4f, 0.5f, 0.6f)
              && packed.front().emitter == 1.0f && packed.front().motion.pose.drift == 0.3f,
          "compacted sprites retain seed, emitter flag and drift from the same source slot");
}
}

int main()
{
    checkDistanceAttenuation();
    checkWideRibbonSampling();
    checkRibbonTransfer();
    checkWaveCoupling();
    checkFragments();
    checkPropagatingImpact();
    checkCursorProducesImpact();
    checkLongGapResetMatchesFreshWorld();
    checkParticleFrameFallbackPolicy();
    checkTrailPacking();
    checkParticleViewportCulling();
    checkLaneCapture();
    checkDetachedReturn();
    checkWaveCollisions();
    checkReaction();
    checkLinkedSweep();
    checkReactionFromParticles();
    checkWakeEdges();
    checkWakeAffectsOnlyRibbon();
    checkWorldSpaceHandoff();
    checkClickReturn();
    checkFlightAtTransportWrap();
    Settings settings;
    settings.virtualSize = settings.referenceSize = QSizeF(1920, 1080);
    settings.count = 100;
    settings.stride = 100;
    Motion control(settings), disturbed(settings), repeat(settings);
    Frame start, idle, active, other;
    constexpr double startTime = 137.0;
    advance(control, startTime);
    advance(disturbed, startTime);
    advance(repeat, startTime);
    control.frame(startTime, 1.0f, start);
    check(start.sprites.size() == 100, "all heads are rendered before the first emission");
    const Interaction impulse = aimedAt(settings, start.sprites[0].pose);
    Frame recorded;
    for (int step = 1; step <= 30; ++step) {
        const double time = startTime + step / 60.0;
        advance(control, time);
        advance(disturbed, time, step <= 8 ? impulse : Interaction{});
        // Deliver the same fixed steps in pairs, as a 30 FPS renderer would.
        if (step % 2 == 0)
            advance(repeat, time, step <= 8 ? impulse : Interaction{});
        if (step == 14) {
            disturbed.frame(time, 1.0f, recorded);
            control.frame(time, 1.0f, idle);
            check(distance(idle.sprites[0].pose, recorded.sprites[0].pose) > 0.001f,
                  "a particle retains a displacement after the cursor leaves");
        }
    }
    disturbed.frame(startTime + 0.5, 1.0f, active);
    repeat.frame(startTime + 0.5, 1.0f, other);
    check(distance(active.sprites[0].pose, other.sprites[0].pose) < 1e-6f,
          "constant input yields the same motion at different render rates");

    for (std::size_t i = 0; i < active.fragments.size(); ++i) {
        check(active.fragments[i].alpha == other.fragments[i].alpha
                  && distance(active.fragments[i].pose, other.fragments[i].pose) < 1e-6f,
              "emission and fragment motion are independent of render rate");
    }

    for (int step = 31; step <= 150; ++step) {
        const double time = startTime + step / 60.0;
        advance(control, time);
        advance(disturbed, time);
    }
    control.frame(startTime + 2.5, 1.0f, idle);
    disturbed.frame(startTime + 2.5, 1.0f, active);
    const auto displacement = active.sprites[0].pose.position - idle.sprites[0].pose.position;
    check(displacement.length() > 0.001f, "drag must leave a persistent displacement");
    for (int step = 151; step <= 180; ++step) {
        const double time = startTime + step / 60.0;
        advance(control, time);
        advance(disturbed, time);
    }
    control.frame(startTime + 3.0, 1.0f, idle);
    disturbed.frame(startTime + 3.0, 1.0f, active);
    check((active.sprites[0].pose.position - idle.sprites[0].pose.position - displacement).length() < 1e-4f,
          "natural motion must continue from the displaced position");

    // Existing fragments stay at the old edge when the emitter respawns.
    settings.stride = 1;
    settings.speed = 4.0f;
    Motion wraps(settings);
    bool sawRespawn = false;
    std::vector<float> lastDrift;
    for (int step = 0; step <= 360; ++step) {
        const double time = startTime + step / 60.0;
        advance(wraps, time);
        wraps.frame(time, 2.0f, active);
        if (lastDrift.empty())
            lastDrift.resize(active.sprites.size());
        for (std::size_t i = 0; i < lastDrift.size(); ++i) {
            const auto &head = active.sprites[i].pose;
            if (lastDrift[i] > 0.9f && head.drift < 0.1f) {
                sawRespawn = true;
                for (std::size_t slot = i * fragmentSlots; slot < (i + 1) * fragmentSlots; ++slot) {
                    const auto &a = other.fragments[slot];
                    const auto &b = active.fragments[slot];
                    if (a.alpha > 0.01f && b.alpha > 0.01f)
                        check(distance(a.pose, b.pose) < 0.05f, "a live fragment cannot jump with a respawning head");
                }
            }
            lastDrift[i] = head.drift;
        }
        other.fragments = active.fragments;
    }
    check(sawRespawn, "fixture must exercise an actual wrap");
}
