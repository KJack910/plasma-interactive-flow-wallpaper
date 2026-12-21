#pragma once
#include "entropytypes.h"
namespace XmbEntropy {
class Simulation {
public:
    void step(const Settings &, const Input &);
    void reset() { *this = {}; }
    void restore() { restoring = true; }
    const Frame &frame() const { return output; }
private:
    struct String {
        float phase, tension, mass, affinity, y, z;
    };
    struct Velocity { float y = 0, z = 0; };
    struct Cell {
        float wave = 0, quadrature = 0, focus = 0, drift = 0, aperture = 0;
        float disorder = 0, crest = 0, peak = 0;
        std::array<float, 8> weights{};
        float knot = 0, rotation = 0, split = 0, fuse = 0, sync = 0, pinch = 0, light = 0;
        float local = 0, drive = 0, impulse = 0, cursor = 0, spin = 0;
    };
    struct Group { float y = 0, z = 0; };
    std::vector<Group> groups;
    float origin = .5f;
    std::vector<Cell> cells;
    std::array<float, maxLanes> flow{};
    float global = 0, previousRadius = -1, previousX = 0, previousY = 0;
    unsigned event = 0, tick = 0;
    std::vector<String> strings;
    std::vector<Velocity> velocity;
    Frame output;
    bool restoring = false;
};
}
