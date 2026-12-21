#pragma once

namespace XmbNebula
{
inline constexpr const char *streamStrike = R"GLSL(
uniform vec4 uStreamStrike; // Projected world X/Y, seconds since impact, and ribbon index.

float strikeDisplacement(float worldX, int lane) {
    if (uStreamStrike.z < 0.0 || lane != int(uStreamStrike.w))
        return 0.0;
    float distance = abs(worldX - uStreamStrike.x);
    float age = uStreamStrike.z - distance / 610.0;
    if (age <= 0.0)
        return 0.0;
    float envelope = smoothstep(0.0, 0.045, age) * exp(-4.3 * age - distance / 235.0);
    return sin(age * 43.0) * 21.0 * envelope;
}
)GLSL";

inline constexpr const char *integrate = R"GLSL(
#version 330 core
in vec2 vUvYDown;
out vec4 oGas;

uniform sampler3D uFogNoise;
const int maxStreams = 9;
uniform int uStreamCount;
uniform vec4 uStreamShape[maxStreams]; // depth, vertical offset, spread, density
uniform vec3 uStreamPrimary[maxStreams];
uniform vec3 uStreamSecondary[maxStreams];
uniform vec2 uStreamMotion[maxStreams]; // speed, phase
uniform float uGasTime;
uniform vec4 uCriticalSweep;
uniform int uFogDetail;
uniform vec2 uViewportOriginPx;
uniform vec2 uViewportSizePx;
uniform vec2 uVirtualSizePx;
uniform vec2 uReferenceSizePx;
uniform vec2 uZoomOffset;
uniform vec2 uPointer;
uniform vec2 uFlow;
uniform float uPointerStrength;
uniform float uInteractionRadius;
uniform float uZoom;

vec2 fogAxis(float x, vec4 shape) {
    // The groups bend together. Individual speed and phase advect the gas
    // within each band without moving its center into a neighboring band.
    return vec2(0.086 * sin(x * 2.67 + 0.26 * uGasTime)
                    + 0.032 * sin(x * 5.54 - 0.13 * uGasTime) - shape.y,
                0.160 * cos(x * 2.43 + 0.17 * uGasTime)
                    + 0.060 * sin(x * 4.85 - 0.16 * uGasTime));
}

float fogNoise(vec3 p) {
    return textureLod(uFogNoise, p, 0.0).r;
}

float turbulence(vec3 p) {
    float broad = fogNoise(p * vec3(0.092, 0.22, 0.20));
    float curl = fogNoise(p * vec3(0.15, 0.25, 0.24) + vec3(0.43, 0.25, 0.17));
    vec3 fold = p + vec3(broad - curl, curl - 0.5, 0.5 - broad) * 0.16;
    float wisps = fogNoise(fold * vec3(0.20, 0.58, 0.46) + vec3(0.17, 0.4, 0.63));
    float noise = broad * 0.56 + wisps * 0.44;
    if (uFogDetail > 0) {
        float detail = fogNoise(fold * vec3(0.42, 0.91, 0.77) + vec3(0.3, 0.7, 0.2));
        noise = mix(noise, detail, 0.26);
    }
    if (uFogDetail > 1) {
        float dust = fogNoise(fold * vec3(0.86, 1.77, 1.42) + vec3(0.5, 0.3, 0.7));
        noise = mix(noise, dust, 0.12);
    }
    return noise;
}

// Return density-weighted radiance and extinction for one continuous stream.
vec4 sampleStream(vec3 p, int stream) {
    vec4 shape = uStreamShape[stream];
    float clock = uGasTime * uStreamMotion[stream].x;
    float phase = uStreamMotion[stream].y;
    float along = p.x + clock * 0.083;
    vec2 relative = p.yz - fogAxis(p.x, shape);
    float taper = 1.0 + 0.18 * cos(along * 2.36 + phase) + 0.07 * sin(along * 6.91);
    vec2 crossSection = relative / vec2(0.133 * shape.z * taper, 0.255 * shape.x * shape.z);
    if (dot(crossSection, crossSection) >= 1.0)
        return vec4(0.0);

    float angle = along * 3.65 - clock * 0.22 + phase;
    float cs = cos(angle);
    float sn = sin(angle);
    vec2 local = mat2(cs, sn, -sn, cs) * crossSection;
    local.x *= 1.22;
    float radius = dot(local, local);
    if (radius >= 1.0)
        return vec4(0.0);

    vec3 sampleAt = vec3(along, local.x * 0.16, local.y * 0.24)
        + vec3(phase * 0.43, clock * 0.004, -clock * 0.006);
    float fine = turbulence(sampleAt);
    float envelope = (1.0 - radius) * (1.0 - radius * 0.34);
    float threads = smoothstep(0.31, 0.71, fine + envelope * 0.08);
    float core = envelope * (0.14 + 0.24 * envelope);
    vec2 ridgeA = local - vec2(0.38, 0.16);
    vec2 ridgeB = local + vec2(0.39, 0.19);
    float braid = max(exp(-dot(ridgeA, ridgeA) * 11.0), exp(-dot(ridgeB, ridgeB) * 9.0));
    float wisps = threads * (0.35 + 0.55 * threads) + braid * (0.12 + 0.34 * threads);
    float density = (core + envelope * wisps) * shape.w * 6.1;

    const vec3 light = vec3(-0.49, 0.70, -0.52);
    float towardLight = fogNoise((sampleAt + light * 0.063) * vec3(0.092, 0.22, 0.20));
    float shade = exp(-envelope * smoothstep(0.25, 0.78, towardLight) * 1.38);
    float scatter = clamp((0.42 + 0.50 * dot(vec3(0.0, crossSection), light)
                          + (fine - towardLight) * 1.55) * shade + 0.16, 0.0, 1.0);
    float tint = smoothstep(0.29, 0.78, fine + p.z * 0.47 - local.y * 0.11);
    vec3 gas = mix(uStreamPrimary[stream], uStreamSecondary[stream], tint);
    vec3 lit = mix(gas * 0.46, mix(gas, vec3(1.0), 0.30) * 1.25, scatter);
    lit *= clamp(0.92 - 0.62 * p.z, 0.46, 1.34);
    return vec4(lit * density, density);
}

// Intersect the stirred ray with a conservative box around the curved stream.
vec2 streamDepthRange(vec4 shape, vec2 center, float slopeY, vec2 axis, vec2 swing) {
    // fogAxis oscillates by at most 0.118 in Y and 0.220 in Z.
    // sampleStream's taper is at most 1 + 0.18 + 0.07.
    vec2 radius = vec2(0.133 * 1.25, 0.255 * shape.x) * shape.z + 0.0001;
    vec2 lower = max(vec2(-0.118, -0.220), axis - swing) - radius;
    vec2 upper = min(vec2(0.118, 0.220), axis + swing) + radius;
    float relativeY = center.y + shape.y;
    if (abs(slopeY) <= 0.0001) {
        // The entire stream lies within one unit of depth.
        if (relativeY < lower.x - 0.0001 || relativeY > upper.x + 0.0001)
            return vec2(1.0, -1.0);
        return vec2(lower.y, upper.y);
    }
    vec2 yHits = (vec2(lower.x, upper.x) - relativeY) / slopeY;
    return vec2(max(lower.y, min(yHits.x, yHits.y)),
                min(upper.y, max(yHits.x, yHits.y)));
}

void main() {
    vec2 screen = uViewportOriginPx + vUvYDown * uViewportSizePx;
    float reference = max(uReferenceSizePx.y, 1.0);
    vec2 world = (screen - uZoomOffset) / uZoom - uVirtualSizePx * 0.5;
    vec2 image = vec2(world.x, -world.y) / reference;
    float camera = mix(0.60, 0.75, smoothstep(1.0, 3.5, uZoom));
    vec3 rayStep = vec3(image * camera, 1.0);
    float openPath = 1.0;
    vec2 stirring = vec2(0.0);
    if (uPointerStrength > 0.0) {
        float radius = clamp(uReferenceSizePx.x * 0.085 * uInteractionRadius, 48.0, 290.0);
        vec2 delta = (screen - uPointer) / radius;
        float distance = dot(delta, delta);
        float speed = length(uFlow);
        vec2 direction = uFlow / max(speed, 0.001);
        vec2 normal = vec2(-direction.y, direction.x);
        vec2 trail = vec2(dot(delta, direction) + 0.46, dot(delta, normal)) * vec2(1.5, 6.2);
        float incision = exp(-distance * 5.7) * 0.85
            + exp(-dot(trail, trail)) * min(speed * 0.16, 1.0) * 0.72;
        openPath -= clamp(incision * uPointerStrength, 0.0, 0.94);
        vec2 swirl = delta * 0.55 + vec2(-delta.y, delta.x) * 0.77 + uFlow * 0.062;
        stirring = vec2(swirl.x, -swirl.y) * (radius / (reference * uZoom))
            * exp(-distance * 2.4) * min(uPointerStrength, 1.35);
    }

    if (uCriticalSweep.w > 0.0) {
        float delta = world.x / max(uVirtualSizePx.x, 1.0) + 0.5 - uCriticalSweep.x;
        float d = (abs(delta) - uCriticalSweep.y) / max(uCriticalSweep.z, 0.0001);
        float crest = max(0.0, 1.0 - d * d);
        stirring += vec2(sign(delta) * 0.16, 0.46) * uCriticalSweep.w * crest * crest;
    }

    // Cull each stream's envelope, then integrate them together along each
    // perspective ray. Colors and extinction mix where densities overlap.
    int candidates = 0;
    float thickness = 0.0;
    vec2 occupiedDepth = vec2(1.0, -1.0);
    // p.xy after stirring is center + slope * depth.
    vec2 center = image - stirring;
    vec2 slope = rayStep.xy - stirring * 0.5;
    vec2 axis = fogAxis(center.x, vec4(0.0));
    // Sum amplitude * frequency for each component of fogAxis to bound
    // its change along X. Allow for float rounding of the animation phase.
    vec2 maxSlope = abs(slope.x) * vec2(0.086 * 2.67 + 0.032 * 5.54,
                                       0.160 * 2.43 + 0.060 * 4.85);
    float phaseMargin = 0.00001 + (abs(uGasTime) + abs(center.x)) * 0.0000001;
    for (int stream = 0; stream < uStreamCount; ++stream) {
        vec4 shape = uStreamShape[stream];
        if (shape.w <= 0.0)
            continue;
        float limit = 0.225 + 0.255 * shape.z * shape.x;
        vec2 edges = image.y * (1.0 + camera * vec2(-limit, limit));
        float extent = 0.17 + shape.z * 0.24 + abs(stirring.y) * 1.6;
        if (min(edges.x, edges.y) + shape.y <= extent && max(edges.x, edges.y) + shape.y >= -extent) {
            // Keep the original step size and sample positions even when a
            // stream passes the broad test but misses the tighter bounds.
            thickness = max(thickness, limit);
            vec2 range = streamDepthRange(shape, center, slope.y, axis, maxSlope * limit + phaseMargin);
            if (range.x <= range.y) {
                candidates |= 1 << stream;
                occupiedDepth.x = min(occupiedDepth.x, range.x);
                occupiedDepth.y = max(occupiedDepth.y, range.y);
            }
        }
    }
    if (candidates == 0) {
        oGas = vec4(0.0);
        return;
    }

    int steps = 30 + uFogDetail * 10;
    float stepDepth = 2.0 * thickness / float(steps);
    float distancePerStep = stepDepth * length(rayStep);
    float depth = -thickness + stepDepth * 0.5;
    vec3 radiance = vec3(0.0);
    float transmission = 1.0;
    for (int i = 0; i < steps; ++i, depth += stepDepth) {
        if (depth < occupiedDepth.x)
            continue;
        if (depth > occupiedDepth.y)
            break;
        vec3 p = vec3(image, 0.0) + rayStep * depth;
        p.xy -= stirring * (1.0 + depth * 0.50);
        vec4 gas = vec4(0.0);
        // Keep all nine stream indices constant for uniform array lookups.
        // Accumulate in the original order, skipping streams outside the ray.
        if ((candidates & (1 << 0)) != 0)
            gas += sampleStream(p, 0);
        if ((candidates & (1 << 1)) != 0)
            gas += sampleStream(p, 1);
        if ((candidates & (1 << 2)) != 0)
            gas += sampleStream(p, 2);
        if ((candidates & (1 << 3)) != 0)
            gas += sampleStream(p, 3);
        if ((candidates & (1 << 4)) != 0)
            gas += sampleStream(p, 4);
        if ((candidates & (1 << 5)) != 0)
            gas += sampleStream(p, 5);
        if ((candidates & (1 << 6)) != 0)
            gas += sampleStream(p, 6);
        if ((candidates & (1 << 7)) != 0)
            gas += sampleStream(p, 7);
        if ((candidates & (1 << 8)) != 0)
            gas += sampleStream(p, 8);
        if (gas.a > 0.0) {
            float segmentTransmission = exp(-gas.a * distancePerStep * openPath);
            radiance += transmission * (1.0 - segmentTransmission) * gas.rgb / gas.a;
            transmission *= segmentTransmission;
            if (transmission < 0.025)
                break;
        }
    }
    oGas = vec4(radiance, 1.0 - transmission);
}
)GLSL";

inline constexpr const char *composite = R"GLSL(
uniform bool uNebulaFog;
uniform sampler2D uFogVolume;
uniform vec4 uStreamStrike;
uniform vec2 uStrikeOrigin;
uniform vec3 uLightning;
uniform vec2 uFogZoomOffset;
uniform float uFogZoom;

float lightningKnot(float knot, float seed) {
    return fract(sin(knot * 37.19 + seed * 12.39) * 43758.5453) - 0.5;
}

float lightningPath(float height, float seed) {
    float k = height * 13.0;
    float fine = height * 43.0;
    float bend = mix(lightningKnot(floor(k), seed), lightningKnot(floor(k) + 1.0, seed), fract(k));
    float crackle = mix(lightningKnot(floor(fine), seed + 7.0), lightningKnot(floor(fine) + 1.0, seed + 7.0), fract(fine));
    return bend * 0.30 + crackle * 0.095;
}

vec2 impactBolt(vec2 world) {
    float age = uStreamStrike.z;
    if (age < 0.0 || age > 0.47)
        return vec2(0.0);

    float span = max(uStreamStrike.y - uStrikeOrigin.y, 1.0);
    float progress = (world.y - uStrikeOrigin.y) / span;
    if (progress < 0.0 || progress > 1.0)
        return vec2(0.0);
    float visible = smoothstep(0.0, 0.08, progress) * (1.0 - smoothstep(0.965, 1.0, progress));
    float seed = 41.0 + uStrikeOrigin.x * 0.053;
    float wobble = lightningPath(progress, seed)
        - mix(lightningPath(0.0, seed), lightningPath(1.0, seed), progress);
    float curve = mix(uStrikeOrigin.x, uStreamStrike.x, progress) + wobble * span * 1.18;
    float distance = abs(world.x - curve);
    float flash = exp(-age * 15.0) + 0.56 * exp(-abs(age - 0.14) * 27.0);
    float line = exp(-distance / 2.5) * visible;
    float glow = exp(-distance / 19.0) * visible;
    return vec2(line, glow) * flash;
}

vec3 compositeFog(vec3 base, vec2 uv, vec2 screen, vec2 viewportOrigin, vec2 viewportSize) {
    vec4 gas = texture(uFogVolume, uv);
    vec3 lit = base * (1.0 - gas.a) + gas.rgb;
    vec2 world = (screen - uFogZoomOffset) / uFogZoom;
    vec2 bolt = impactBolt(world);
    if (max(bolt.x, bolt.y) < 0.0001)
        return lit;

    // When the source is on this output, require actual visible gas there.
    // This also suppresses a discharge through a gap opened by the pointer.
    vec2 sourceUv = (uStrikeOrigin * uFogZoom + uFogZoomOffset - viewportOrigin) / viewportSize;
    if (all(greaterThanEqual(sourceUv, vec2(0.0))) && all(lessThanEqual(sourceUv, vec2(1.0)))) {
        float sourceGas = texture(uFogVolume, vec2(sourceUv.x, 1.0 - sourceUv.y)).a;
        bolt *= smoothstep(0.012, 0.065, sourceGas);
    }
    float mist = smoothstep(0.009, 0.20, gas.a);
    float channel = mix(0.44, 1.0, mist);
    return lit + uLightning * (bolt.x * 1.4 * channel + bolt.y * 0.51 * mist);
}
)GLSL";
}
