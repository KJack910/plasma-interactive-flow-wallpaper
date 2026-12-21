#include "entropy.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace XmbEntropy {
namespace {
float unit(float x) { return std::clamp(x, 0.f, 1.f); }
float noise(uint32_t n)
{
    n ^= n >> 16;
    n *= 0x7feb352du;
    n ^= n >> 15;
    n *= 0x846ca68bu;
    return (n >> 8) * (1.f / 16777216.f);
}

using Weights = std::array<float,8>;
Weights forces(const Settings &s, int mode, float e, float distance, float strain)
{
    // Magnet, gravity, resonance, zipper, reverse, evolution, cohesion, repulsion.
    switch (mode) {
    case Magnetic: return {1,0,0,0,0,0,.4f,.3f};
    case Gravity: return {0,1,0,0,0,0,.25f,0};
    case Resonance: return {0,0,1,0,0,0,.6f,0};
    case Zipper: return {0,0,0,1,0,0,.25f,0};
    case Reverse: return {0,0,0,0,1,0,.4f,0};
    case Evolution: return {0,0,0,0,0,1,.4f,.25f};
    case Hybrid: return {unit(2-6*std::abs(e-.61f)),0,unit(5*e-3),unit(3-4*e),0,0,.4f,.1f};
    case Adaptive: return {1-e,strain,e*(1-strain),1-e,distance,strain*e,.6f,e};
    default: return s.mix;
    }
}
}

void Simulation::step(const Settings &s, const Input &in)
{
    if (!s.enabled) { reset(); return; }
    if (in.frozen && !restoring) return;
    const int count = std::clamp(s.strands, 1, 128);
    const int lanes = std::clamp(in.lanes, 1, maxLanes);
    const bool blast = in.amplitude > 0 && in.radius >= 0;
    const bool pointer = in.strength > 0 && in.pointerX >= 0 && in.pointerX <= 1;
    if (!strings.empty() && (output.strands != count || output.lanes != lanes)) reset();
    if (strings.empty() && !blast && !(pointer && s.manual)) { restoring = false; return; }
    const bool newBlast = blast && (previousRadius < 0 || in.radius < previousRadius);
    if (newBlast || (strings.empty() && !blast)) ++event;
    if (newBlast) origin = in.origin;
    else if (strings.empty()) origin = in.pointerX;
    const int mode = s.mode == Random ? int(noise(event)*7) : s.mode;
    const float start = newBlast ? in.radius : previousRadius;
    previousRadius = blast ? in.radius : -1;
    if (strings.empty()) {
        groups.resize(31*columns);
        cells.resize(lanes * columns);
        output.strands = count;
        output.lanes = lanes;
        output.points.resize(count * lanes * columns);
        velocity.resize(output.points.size());
        for (int i = 0; i < count * lanes; ++i)
            strings.push_back({6.28f * noise(i+1), .6f + noise(i+2000), .75f + .5f * noise(i+4000),
                               noise(i+6000), 0, 0});
    }
    // One fixed 60 Hz tick. Decay the old fronts before injecting new energy;
    // max transfer cannot create a self-sustaining diffusion loop.
    ++tick;
    const float loss = restoring ? .012f : s.persistent ? 0.f : s.dissipation*s.speed/(60*s.persistence);
    auto decay = [loss](float a) { return std::max(0.f,a-loss); };
    float peak = 0;
    const float motion = std::hypot(in.flowX,in.flowY);
    const float turn = std::clamp(12*(previousX*in.flowY-previousY*in.flowX),-1.f,1.f);
    const bool alternate = previousX*in.flowX+previousY*in.flowY < -.001f;
    previousX = pointer ? in.flowX : 0;
    previousY = pointer ? in.flowY : 0;
    for (int l=0;l<lanes;++l) {
        float lanePeak = 0, wake = 0;
        auto *line = cells.data()+l*columns;
        float left = 0;
        for (int x=0;x<columns;++x) {
            Cell &a = line[x];
            const int k = l*columns+x;
            const float u = float(x)/(columns-1);
            const float d = std::abs(u-in.origin);
            const float gap = std::max(start-d,d-in.radius);
            const float front = blast ? unit(in.amplitude*unit(1-gap/std::max(.004f,in.width))) : 0;
            const float dx = (u-in.pointerX)/std::max(.001f,in.radiusX);
            const float dy = (in.guide[k]-in.pointerY)/std::max(.001f,in.radiusY);
            const float contact = a.cursor;
            a.cursor = pointer && (s.interact || s.manual) && !restoring ? unit(in.strength*unit(1-dx*dx-dy*dy)) : 0;
            a.spin = std::clamp(.96f*a.spin+a.cursor*turn,-1.f,1.f);
            if (std::abs(a.spin)<1e-6f) a.spin = 0;
            a.drive = restoring ? 0 : std::max(front,s.manual ? a.cursor*std::max(contact>0 ? 0.f : .35f,unit(2*motion)) : 0.f);
            a.impulse = a.drive;
            if (s.manual) a.drive = std::max(a.drive,.35f*a.cursor);
            const float near = std::max(left,x+1<columns ? line[x+1].local : 0.f);
            left = a.local;
            // With no shared scope selected, retain the direct local response.
            const bool local = s.local || (!s.perFlow && !s.global);
            a.local = local ? std::max(a.drive,decay(std::max(left,s.propagation ? .92f*near : 0.f))) : 0;
            wake = std::max(wake,a.drive*unit(std::abs(in.wake[k])));
            lanePeak = std::max(lanePeak,a.drive);
        }
        flow[l] = s.perFlow ? std::max(decay(flow[l]),(s.local ? .25f : 1.f)*lanePeak+.2f*wake) : 0;
        peak = std::max(peak,lanePeak);
    }
    global = s.global ? std::max(decay(global),(s.local || s.perFlow ? .12f : 1.f)*peak) : 0;
    output.energy = output.entropy = 0;
    output.freeStrands = output.nuclei = 0;
    for (int l=0;l<lanes;++l) {
        for (int x=0;x<columns;++x) {
            Cell &a = cells[l*columns+x];
            const float e = std::max({a.local,global,flow[l]});
            const float u = float(x)/(columns-1);
            // The overscan extends far outside both monitors. Keep the closure
            // on the desktop, rather than spending most of its time offscreen.
            const float half = .5f/in.desktopSpan;
            const float edge = .5f+(u<origin ? -half : half);
            const float d = unit(std::abs(u-origin)/std::max(.001f,std::abs(edge-origin)));
            const float along = (u-.5f)*in.desktopSpan;
            const float clock = tick*(s.speed/60.f);
            const float phase = 12.56637f*along + .81f*l - 1.65f*clock;
            a.wave = std::sin(phase);
            a.quadrature = std::cos(phase);
            a.drift = std::sin(6.28318f*along + .63f*clock + l);
            const float well = .5f+.5f*std::cos(18.84956f*along + 1.4f*a.drift + .7f*l);
            a.focus = well*well*well*well;
            const float strain = unit(4*std::abs(a.local-cells[l*columns+std::max(0,x-1)].local)+a.cursor);
            a.weights = forces(s,mode,e,d,strain);
            if (mode == Adaptive) {
                // Local gestures should align nearby threads, not launch a desktop-wide seam.
                // Measure the previous frame before any strand in this lane
                // moves. Dispersed groups orbit; coherent groups phase-lock.
                float spread = 0;
                const Point &anchor = output.points[l*count*columns+x];
                for (int j=1; j<count; ++j) {
                    const Point &other = output.points[(l*count+j)*columns+x];
                    spread += std::abs(other.y-anchor.y)+std::abs(other.z-anchor.z);
                }
                const float scattered = unit(2*spread/count);
                a.weights[1] = std::max(strain, scattered*e);
                a.weights[2] *= 1-.85f*scattered;
                const float widespread = unit((global-.04f)*16);
                a.weights[3] *= widespread;
                a.weights[4] *= widespread;
            }
            // Each side reaches its own domain edge even for off-centre blasts.
            // Only the moving seam glows; behind it the surface actually closes.
            // Weak disturbances start with their own peak, not halfway through a sweep.
            a.peak = e > 0 ? std::max(e, a.peak) : 0;
            const float progress = a.peak > 0 ? unit((.92f-e/a.peak)/.92f) : 0;
            const float travel = mode == Hybrid ? unit((progress-.2f)*1.8f) : progress;
            const float outward = travel*s.gain[Zipper]-d;
            const float inward = progress*s.gain[Reverse]-(1-d);
            const float stitch = a.weights[3]*unit(4*outward);
            const float echo = a.weights[4]*unit(4*inward);
            a.crest = unit(progress*12)*std::max(a.weights[3]*unit(1-12*std::abs(outward)),
                                                a.weights[4]*unit(1-12*std::abs(inward)));
            const float travelling = std::max(a.weights[3],a.weights[4]);
            a.aperture = travelling*(1-std::max(stitch,echo));
            a.disorder = e*(1-.95f*std::max(stitch,echo));
            a.weights[3] = stitch;
            a.weights[4] = echo;
            a.weights[0] *= s.gain[Magnetic];
            a.weights[1] *= s.gain[Gravity];
            a.weights[2] *= s.gain[Resonance];
            a.weights[5] *= s.gain[Evolution];
            // Sparse two-column sites, stable throughout an event. A vortex
            // outlives its initiating pulse; fusion only lasts a short window.
            const unsigned site = (x/2 + 11*l + 7*event)%23;
            a.knot = s.nodes && site==0 && e>.15f ? 1.f : 0.f;
            a.rotation = s.vortices && site==1 && e>0 ? std::max(a.drive,s.persistent ? a.rotation : .997f*a.rotation) : 0;
            a.split = s.rupture && site==2 && e>.65f ? 1.f : 0.f;
            a.fuse = s.fusion && site==3 && e>.25f && (s.persistent ? tick%180<45 : e<.7f) ? 1.f : 0.f;
            a.sync = s.harmony && site==4 && e>.15f && e<.55f ? 1.f : 0.f;
            a.pinch = s.collapse && site==5 && e<.35f ? 1.f : 0.f;
            a.light = s.residual && site==6 && (a.drive>0 || a.light>.0001f) ? std::max(a.drive,a.light*.995f) : 0;
            output.nuclei += a.knot>0 || (a.weights[1]>.2f && e>.1f && x%16==8);
        }
        // Binary reductions give each leaf its pair, bundle, cord and ribbon
        // centroids from the SAME time slice, even in a partial final block.
        for (int first=0;first<count;first+=16) {
            const int n = std::min(count-first,16);
            const int offset = l*count+first;
            for (int j=0;j<n;++j) {
                const Point *src = output.points.data()+(offset+j)*columns;
                Group *dst = groups.data()+(15+j)*columns;
                for (int x=0;x<columns;++x) dst[x] = {src[x].y,src[x].z};
            }
            for (int size=2;size<=16;size*=2) {
                for (int j=0;j<n;j+=size) {
                    const int root = 16/size-1+j/size;
                    Group *dst = groups.data()+root*columns;
                    const Group *a = groups.data()+(2*root+1)*columns;
                    const Group *b = a+columns;
                    const float w = std::max(0,std::min(size,n-j)-size/2)/float(std::min(size,n-j));
                    for (int x=0;x<columns;++x)
                        dst[x] = {a[x].y+w*(b[x].y-a[x].y),a[x].z+w*(b[x].z-a[x].z)};
                }
            }
    // A mirrored permutation exchanges oscillator and position traits without
    // a partner search. Keep the oscillator snapshot independent of row order.
    std::array<Group,16> phases{};
    for (int j=0;j<n;++j) phases[j] = {strings[offset+j].y,strings[offset+j].z};
    for (int j=0;j<n;++j) {
        const int peer = (n-1-j+int((tick/30)%n))%n;
        const int row = offset+j;
        auto &r = strings[row];
        r.phase += .05f*s.speed*(.7f+r.affinity);
        if (r.phase > 6.283185f) r.phase -= 6.283185f;
        r.y = std::sin(r.phase);
        r.z = std::cos(r.phase);
        bool free = false;
        // Four neighbouring strings share a centre; opposite pairs wind
        // around it. Compute their angular offsets once, not per vertex.
        const float bundle = (row%count)/4 * 2.39996f;
        const float sy = std::sin(bundle), sz = std::cos(bundle);
        const float parent = (row%count)/8 * 2.39996f;
        const float parentY = std::sin(parent), parentZ = std::cos(parent);
        const float polarity = j%2 ? -1.f : 1.f;
        const float fan = 2.f*((row%count)+.5f)/count-1.f;

        Point *line = output.points.data()+row*columns;
        Point left{};
        for (int x=0;x<columns;++x) {
            const int k = l*columns+x;
            const Cell &a = cells[k];
            Point &p = line[x];
            auto &v = velocity[row*columns+x];
            const float e = a.disorder;
            const Point old = p;
            if (!e) { p = {}; v = {}; left = old; continue; }
            const Point &right = x+1<columns ? line[x+1] : p;
            if (!x) left = p;
            const float fast = unit(motion*2);
            const float align = a.cursor*(1-fast);
            const auto &[magnet,gravity,resonance,zip,reverse,evolve,cohesion,repel] = a.weights;
            const int level = std::min(3,int((1-e)*4));
            const Group &group = groups[((8>>level)-1+(j>>(level+1)))*columns+x];
            const Group &pair = groups[(7+j/2)*columns+x];
            const Group &core = groups[(x/16*16+8 < columns ? x/16*16+8 : columns-1)];

            const Group &donor = groups[(15+peer)*columns+x];
            const float spring = (1-a.split)* .025f*r.tension*s.tension*(1+int(alternate)*a.cursor);
            const float swirl = .014f*s.vortex*std::clamp(a.spin+a.rotation,-1.f,1.f);
            const float kick = .025f*a.impulse + .001f*s.turbulence + .015f*fast*a.cursor;
            float fy = spring*(left.y+right.y-2*p.y) + kick*r.y*s.dispersion - swirl*p.z;
            float fz = spring*(left.z+right.z-2*p.z) + kick*r.z*s.depth + swirl*p.y;
            fy += align*.025f*(in.pointerY-in.guide[k]-p.y) + (restoring ? 0.f : .002f*in.wake[k]);
            fz -= align*.025f*p.z;
            const float by = group.y-p.y, bz = group.z-p.z;
            const float pull = s.attraction*(.02f*s.aggregation+.035f*cohesion+.055f*magnet*(.5f+r.affinity)+.1f*a.knot);
            const float push = .05f*s.repulsion*(repel+a.split)*unit(1-12*(by*by+bz*bz));
            const float bind = pull-push;
            const float lock = .06f*resonance+.12f*a.sync;
            const Group partner = phases[(j^1)<n ? (j^1) : j];
            const float exchange = .045f*evolve*(.25f+r.affinity);
            const float twist = s.intertwine ? .014f*(r.affinity-.5f) : 0;
            fy += bind*by-twist*bz + .06f*gravity*(core.y-p.y) + exchange*(donor.y-p.y+.04f*phases[peer].y)
                + lock*(pair.y-p.y+.04f*(r.y+partner.y)) + .13f*a.fuse*(pair.y-p.y);
            fz += bind*bz+twist*by + .06f*gravity*(core.z-p.z) + exchange*(donor.z-p.z+.04f*phases[peer].z)
                + lock*(pair.z-p.z+.04f*(r.z+partner.z)) + .13f*a.fuse*(pair.z-p.z);
            // Steer the existing velocity field. No replacement mesh or
            // position reset when the local reconstruction strategy changes.
            // Merge adjacent four-strand cords into a single wider ribbon.
            const float gather = unit((.60f-e)*3.2f);
            const float axisY = std::lerp(sy,parentY,gather);
            const float axisZ = std::lerp(sz,parentZ,gather);
            const float arch = a.wave*axisZ+a.quadrature*axisY;
            const float depth = a.quadrature*axisZ-a.wave*axisY;
            const float orbitY = a.wave*r.z+a.quadrature*r.y;
            const float orbitZ = a.quadrature*r.z-a.wave*r.y;
            const float radius = .43f*(1-.94f*a.focus);
            const float braid = s.intertwine ? polarity : 1.f;
            const float sync = unit((1-e)*2.6f*resonance);
            const float open = a.aperture*(.39f+.06f*a.crest);
            // Opposite helices exchange sides, with the oscillator's own
            // phase spreading individual fibres along each cord.
            const float helixY = a.wave + .35f*fan*a.quadrature + .08f*orbitY;
            const float helixZ = a.quadrature - .35f*fan*a.wave + .08f*orbitZ;
            const float scale = .082f*(1-align)/(1+.45f*(magnet+gravity+resonance+evolve));
            fy += scale*s.dispersion*(
                magnet*(.40f*arch+.035f*polarity*depth)
                + gravity*(radius*orbitY+.25f*a.drift)
                + resonance*(.44f*std::lerp(orbitY,a.wave,sync)+.10f*fan)
                + evolve*(.39f*braid*helixY+.12f*a.drift)
                + open*(fan+.2f*orbitY));
            fz += scale*s.depth*(
                magnet*(.36f*depth-.035f*polarity*arch)
                + gravity*radius*orbitZ
                + resonance*.32f*std::lerp(orbitZ,a.quadrature,sync)
                + evolve*.49f*braid*helixZ + open*orbitZ);
            const float plane = .02f+.04f*align+.08f*zip+.15f*a.pinch+.03f*(1-e);
            const float drag = .88f-.2f*align-.28f*reverse-.15f*zip;
            const float mass = .5f+.5f*s.inertia*r.mass;
            v.y = drag*v.y + (e*fy-plane*p.y-reverse*.02f*r.y)/mass;
            v.z = drag*v.z + (e*fz-plane*p.z-reverse*.02f*r.z)/mass;
            left = old;
            p.y = std::clamp(p.y+v.y,-e*s.dispersion,e*s.dispersion);
            p.z = std::clamp(p.z+v.z,-e*s.depth,e*s.depth);
            p.entropy = e*(.8f+.2f*r.affinity);
            const float highlight = gravity*a.focus + .32f*sync*a.wave*a.wave
                + .4f*evolve*depth*depth + .25f*magnet*std::abs(arch);
            p.glow = unit(a.light+e*(.15f+.6f*a.knot+.4f*a.sync+.3f*a.fuse+.45f*a.split+highlight)+a.crest);
            output.entropy += p.entropy;
            output.energy += v.y*v.y+v.z*v.z+.02f*(p.y*p.y+p.z*p.z);
            free |= e > .35f;
        }
        output.freeStrands += free;
    }
        }
    }
    if (!output.entropy) {
        const unsigned serial = event;
        reset();
        event = serial;
        return;
    }
    output.entropy /= output.points.size();
    output.energy = std::sqrt(output.energy/output.points.size());
}
}
