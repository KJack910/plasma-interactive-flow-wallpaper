#pragma once

#include "ribbonfield.h"
#include "entropytypes.h"

#include <QSizeF>
#include <QString>
#include <QVector2D>
#include <QVector3D>
#include <QVector4D>

#include <cstdint>
#include <memory>
#include <vector>

namespace XmbParticles
{
float particlePerspective(float z);

struct Settings
{
    QSizeF virtualSize{1, 1};
    QSizeF referenceSize{1, 1};
    float domainLeft = 0.0f;
    float domainRight = 1.0f;
    float speed = 1.0f;
    float waveSpeed = 1.0f;
    float groupOffset = 1.28f;
    float spacing = 0.68f;
    int count = 12000;
    int stride = 200;
    int upper = 1;
    int center = 0;
    int lower = 1;
    int style = 0;
    bool mirrored = false;
    bool wakeWrap = false;
    XmbRibbon::ReactionSettings reaction;
    XmbEntropy::Settings entropy;

    bool operator==(const Settings &) const = default;
};

struct Interaction
{
    QVector2D pointer;
    QVector2D flow;
    QVector2D zoomOffset;
    QVector2D sign{1.0f, 1.0f};
    float zoom = 1.0f;
    float radius = 1.0f;
    float strength = 0.0f;
};

struct Pose
{
    QVector3D position;
    float drift = 0.0f;
};

struct MotionVertex
{
    Pose pose;
    float alpha = 1.0f;
    float size = 1.0f;
    float lane = 0.0f;
};

struct Frame
{
    std::vector<MotionVertex> sprites;
    std::vector<MotionVertex> fragments;
    XmbRibbon::Field wake{};
    QVector4D sweep{};
    float calm = 0;
    XmbEntropy::Frame entropy;
};

struct EntropyWorld;
struct LinkedSweep
{
    std::int64_t start = -1;
    float origin = 0, intensity = 1, recovery = 3;
    std::weak_ptr<EntropyWorld> entropy;
    quint64 cancellation = 0;
};

class Motion
{
public:
    explicit Motion(const Settings &settings, std::shared_ptr<LinkedSweep> sweep = {});
    const Settings &settings() const { return m_settings; }
    void entropyCommand(const QString &command, quint64 serial);
    const XmbEntropy::Frame &entropyFrame() const;
    void advance(double seconds, const Interaction &interaction, double waveSeconds);
    void frame(double seconds, float trailLength, Frame &out) const;
private:
    friend struct MotionTestAccess;
    static constexpr int ticksPerSecond = 60;
    struct Sample
    {
        Pose pose;
        int cycle = 0;
        int lane = 0;
        float opacity = 1.0f;
    };
    struct Particle
    {
        float a, b, c;
        int lane, initialLane;
        QVector3D offset{}, velocity{}, gestureOrigin{};
        Sample previous{}, current{};
        int flightTicks = 0;
        int reattachTicks = 0;
        int wrapFadeTicks = 0;
    };
    struct Contact
    {
        float distance = 0.0f;
        std::int64_t nextImpact = 0;
    };
    struct Emitter
    {
        std::int64_t nextFragment = 0;
        int fragmentSlot = 0;
    };
    struct Fragment
    {
        QVector3D previous, position, velocity;
        std::int64_t born = -1;
        int lane = 0;
        float life = 0.0f;
        float size = 0.0f;
    };
    void step(std::int64_t tick, const Interaction &interaction, float waveTime, bool reset);
    Sample basePose(const Particle &particle, float time, const XmbRibbon::Field &guide) const;
    int receivingLane(const Particle &particle, const QVector3D &position, float waveTime, float widthRatio) const;
    void advanceFragments(std::int64_t tick, float widthRatio);
    std::shared_ptr<EntropyWorld> entropyWorld() const;
    void advanceEntropy(std::int64_t tick, const Interaction &interaction, float waveTime);
    void emitFragment(int emitter, Emitter &contact, const Particle &particle, std::int64_t tick);

    Settings m_settings;
    std::shared_ptr<LinkedSweep> m_linkedSweep;
    std::shared_ptr<EntropyWorld> m_entropy;
    quint64 m_cancellation = 0;
    std::array<XmbRibbon::Lane, XmbRibbon::maxLanes> m_lanes{};
    int m_laneCount = 0;
    XmbRibbon::Field m_guide{}, m_wake{}, m_previousWake{};
    XmbRibbon::Field m_previousGuide{};
    float m_previousWaveTime = 0.0f;
    XmbRibbon::Wakes m_impacts;
    QVector4D m_sweep{}, m_previousSweep{};
    std::vector<Particle> m_particles;
    std::vector<Contact> m_contacts;
    int m_contactStride = 1;
    std::vector<Emitter> m_emitters;
    std::vector<Fragment> m_fragments;
    std::int64_t m_tick = -1;
    std::int64_t m_firstTick = 0;
};
}
