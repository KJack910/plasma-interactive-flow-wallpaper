#include "entropy.h"
#include <cmath>
#include <iostream>
#include <set>
using namespace XmbEntropy;
#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x << '\n'; return 1; } } while(false)
int main()
{
    Settings s;
    Input hit;
    hit.radius = .25f;
    hit.amplitude = 1;
    Simulation sim;
    sim.step(s, hit);
    CHECK(sim.frame().points.empty());
    s.enabled = true;
    s.strands = 8;
    s.global = s.perFlow = false;
    sim.step(s, hit);
    const auto &f = sim.frame();
    CHECK(f.points.size() == 8 * columns);
    CHECK(f.points[32].entropy > 0 && f.points[96].entropy > 0 && !f.points[64].entropy);
    CHECK(f.points[32].y != f.points[columns+32].y && f.energy > 0);
    Input idle;
    auto copy = sim;
    sim.step(s, idle);
    CHECK(f.points[32].entropy > 0 && f.points[32].y != copy.frame().points[32].y);
    CHECK(f.points[40].entropy > 0);
    copy.step(s, idle);
    CHECK(f.points[32].y == copy.frame().points[32].y);
    s.persistent = true;
    for (int i=0;i<1000;++i) sim.step(s,idle);
    CHECK(f.entropy > 0 && f.freeStrands > 0);
    idle.frozen = true;
    float old = f.points[32].y;
    sim.step(s,idle);
    CHECK(old == f.points[32].y);
    sim.restore();
    for (int i=0;i<240;++i) sim.step(s,idle);
    CHECK(f.points.empty() && f.energy == 0);
    idle.frozen = false;
    s.persistent = false;
    s.manual = true;
    idle.pointerX = .5f;
    idle.strength = 1;
    sim.step(s,idle);
    CHECK(f.entropy > 0 && f.points[64].entropy > 0);
    sim.reset();
    CHECK(f.points.empty());
    s.persistence = 1;
    s.global = s.perFlow = true;
    sim.step(s,hit);
    CHECK(f.points[0].entropy > 0);
    for (int i=0;i<300;++i) sim.step(s,{});
    CHECK(f.points.empty());
    s.persistence = 6;
    auto sample = [&](Settings settings) {
        Simulation run;
        run.step(settings,hit);
        double result = 0;
        for (int i=0;i<320;++i) {
            run.step(settings,{});
            for (auto p : run.frame().points) result += p.y + .37*p.z + p.glow;
        }
        return result;
    };
    std::set<double> signatures;
    for (int m=Magnetic;m<=Custom;++m) {
        s.mode = m;
        const auto value = sample(s);
        CHECK(value == sample(s));
        if (m != Random) CHECK(signatures.insert(value).second);
    }
    for (int m=Magnetic; m<=Evolution; ++m) {
        Settings tuned = s;
        tuned.mode = m;
        const double normal = sample(tuned);
        tuned.gain[(m+1)%6] = 2;
        CHECK(sample(tuned) == normal);
        tuned.gain[m] = 2;
        CHECK(sample(tuned) != normal);
    }
    // At equal initial disorder the two travelling closures must rebuild
    // different regions first, not merely change the velocity of the threads.
    for (int m : {Zipper, Reverse}) {
        Settings wave = s;
        wave.mode = m;
        Input pulse;
        pulse.radius = 0;
        pulse.amplitude = 1;
        pulse.width = 100;
        Simulation run;
        run.step(wave, pulse);
        for (int i=0; i<180; ++i) run.step(wave, {});
        const auto &points = run.frame().points;
        CHECK(!points.empty());
        const float delta = points[64].entropy - points[0].entropy;
        CHECK(m == Zipper ? delta < -.15f : delta > .15f);
    }
    // Compare spatial silhouettes, not just differences in the total energy.
    auto silhouette = [](int mode) {
        Simulation run;
        Settings setup;
        setup.enabled = true;
        setup.mode = mode;
        setup.strands = 24;
        Input front;
        front.radius = 0;
        front.width = 100;
        front.amplitude = 1;
        run.step(setup, front);
        for (int t=0; t<240; ++t) run.step(setup, {});
        return run.frame();
    };
    auto separation = [](const Frame &shape, int a, int b) {
        float sum = 0;
        for (int x=0; x<columns; ++x)
            sum += std::abs(shape.points[a*columns+x].y - shape.points[b*columns+x].y);
        return sum/columns;
    };
    const auto hybrid = silhouette(Hybrid);
    CHECK(hybrid.points[64].entropy < hybrid.points[0].entropy);
    const auto adaptive = silhouette(Adaptive);
    CHECK(adaptive.nuclei > 0);
    const auto cords = silhouette(Magnetic);
    CHECK(separation(cords,0,6) > .09f);
    CHECK(separation(cords,0,1) < .4f*separation(cords,0,6));
    const auto harmony = silhouette(Resonance);
    const auto orbit = silhouette(Gravity);
    const auto braid = silhouette(Evolution);
    float swing = 0, focus = 0, winding = 0;
    for (int x=0; x<columns; ++x) {
        float mean = 0;
        for (int j=0; j<24; ++j) mean += harmony.points[j*columns+x].y/24;
        swing = std::max(swing, std::abs(mean));
        focus = std::max(focus, orbit.points[x].glow);
        if (x) {
            const auto &p = braid.points[x-1], &q = braid.points[x];
            winding += std::abs(p.y*q.z-p.z*q.y);
        }
    }
    CHECK(swing > .12f && focus > .65f && winding > .15f);
    s.mix.fill(0);
    double baseline = sample(s);
    for (auto &w : s.mix) {
        w = 1;
        CHECK(sample(s) != baseline);
        w = 0;
    }
    for (auto flag : {&Settings::nodes,&Settings::vortices,&Settings::fusion,&Settings::rupture,
                      &Settings::harmony,&Settings::residual,&Settings::collapse}) {
        s.*flag = false;
        CHECK(sample(s) != baseline);
        s.*flag = true;
    }
    Settings stress;
    stress.enabled = true;
    stress.strands = 128;
    stress.inertia = .1f;
    stress.dispersion = stress.depth = stress.tension = stress.speed = 3;
    hit.lanes = maxLanes;
    hit.width = 1;
    for (int i=0;i<30;++i) sim.step(stress,hit);
    CHECK(f.points.size() == maxLanes*128*columns);
    for (auto p : f.points) {
        CHECK(std::abs(p.y)<=3 && std::abs(p.z)<=3);
        CHECK(p.entropy>=0 && p.entropy<=1 && p.glow>=0 && p.glow<=1);
    }
    CHECK(f.nuclei > 0);
    stress.enabled = false;
    sim.step(stress,hit);
    CHECK(f.points.empty());
    Settings gesture;
    gesture.enabled = gesture.manual = true;
    gesture.local = gesture.global = false;
    idle.lanes = 2;
    idle.guide.fill(2);
    idle.guide[64] = 0;
    sim.step(gesture,idle);
    CHECK(f.points[0].entropy>0 && !f.points[columns*gesture.strands].entropy);
    gesture.global = true;
    sim.step(gesture,idle);
    CHECK(f.points[columns*gesture.strands].entropy>0);
    sim.reset();
    gesture.manual = false;
    sim.step(gesture,idle);
    CHECK(f.points.empty());
    gesture.manual = true;
    gesture.local = true;
    idle.flowX = 1;
    sim.step(gesture,idle);
    auto straight = sim;
    auto turn = sim;
    sim.step(gesture,idle);
    idle.flowX = -1;
    straight.step(gesture,idle);
    idle.flowX = 0;
    idle.flowY = 1;
    turn.step(gesture,idle);
    CHECK(f.points[64].y != straight.frame().points[64].y);
    CHECK(f.points[64].z != turn.frame().points[64].z);
    // After a fray, holding still should align instead of continually kicking.
    idle.flowY = 0;
    auto held = sim;
    auto released = sim;
    for (int i=0;i<60;++i) {
        held.step(gesture,idle);
        Input off = idle;
        off.strength = 0;
        released.step(gesture,off);
    }
    CHECK(held.frame().energy < released.frame().energy);
    sim.reset();
    gesture.global = gesture.local = false;
    hit.width = .05f;
    hit.lanes = 2;
    auto quiet = sim;
    quiet.step(gesture,hit);
    for (int i=0;i<columns;++i) hit.wake[i] = 1;
    sim.step(gesture,hit);
    CHECK(f.points[0].entropy > quiet.frame().points[0].entropy);
    Settings unscoped;
    unscoped.enabled = true;
    unscoped.local = unscoped.perFlow = unscoped.global = false;
    Simulation fallback;
    fallback.step(unscoped, hit);
    CHECK(fallback.frame().freeStrands > 0);
    std::cout << "entropy checks passed\n";
}
