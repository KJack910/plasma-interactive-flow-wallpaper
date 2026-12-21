#include "xmbrendereritem.h"
#include "entropyoptions.h"
#include "settingsfile.h"
#include "zoomconstraints.h"
#include "meshvisibility.h"
#include "meshquality.h"
#include "meshgeometry.h"
#include "nebulaprofiles.h"
#include "nebulashader.h"
#include "outputvisibilitycontroller.h"
#include "splinetexture.h"
#include "splinetexturecache.h"
#include "splinetexturegpu.h"
#include "particlegeometry.h"
#include "particleframepolicy.h"
#include "particlemotion.h"
#include "palettecolor.h"

#include <QEvent>
#include <QWheelEvent>
#include <QCursor>
#include <QCryptographicHash>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QHash>
#include <QImage>
#include <QPainter>
#include <QString>
#include <QOpenGLContext>
#include <QPointer>
#include <QOpenGLFramebufferObject>
#include <QOpenGLFunctions_3_3_Core>
#include <QOpenGLShaderProgram>
#include <QOpenGLVersionFunctionsFactory>
#include <QRandomGenerator>
#include <QScreen>
#include <QQuickWindow>
#include <QVarLengthArray>
#include <QVector3D>
#include <QVector4D>
#include <QDebug>
#include <QtMath>

#include <algorithm>
#include <array>
#include <cmath>
#include <chrono>
#include <cstddef>

#include <tuple>
#include <vector>
#include <memory>

namespace
{

    int flowParticlePalette(int wavePalette)
    {
        switch (wavePalette) {
            case 1: // Aurora
            case 2: // Ice
                return 1; // Cool
            case 3: // Sunset
                return 2; // Warm
            case 4: // Neon
                return 3; // Rainbow
            case 5: // Custom flow colors
                return 4; // Custom particle colors
            case 0:
            default:
                return 0; // Original
        }
    }

    QString normalizedHexColor(const QString &value)
    {
        return XmbPaletteColor::isHexRgb(value) ? value.toUpper() : QStringLiteral("#FFFFFF");
    }

    constexpr int kSplineTexW = XmbSpline::width;
    constexpr int kSplineTexH = XmbSpline::height;
    constexpr int kHashValueCount = 256;
    constexpr int kHashDigits = 16;
    constexpr int kFlowGlyphCount = 81;
    constexpr int kHashGlyphSize = 48;
    constexpr int kHashStrands = 22;
    constexpr double kHashGlyphSpacing = 4.9; // Unzoomed desktop pixels.

    struct NebulaStream
    {
        XmbNebula::Profile profile;
        float phase;
    };
    using NebulaStreams = QVarLengthArray<NebulaStream, XmbNebula::maxStreams>;

    QByteArray withShaderSource(QByteArray shader, const char *source)
    {
        const auto versionEnd = shader.indexOf('\n', shader.indexOf("#version"));
        shader.insert(versionEnd + 1, source);
        return shader;
    }

    QImage makeHashGlyphAtlas()
    {
        QImage mask(kHashGlyphSize, kHashGlyphSize * kFlowGlyphCount, QImage::Format_Grayscale8);
        mask.fill(0);
        QPainter painter(&mask);
        auto font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
        font.setPixelSize(38);
        font.setWeight(QFont::DemiBold);
        painter.setFont(font);
        painter.setPen(Qt::white);
        const auto alphabet = QStringLiteral("0123456789ABCDEF") + QStringLiteral(".:-=+*#%@") + QStringLiteral("GHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz!?/|<>[]{}");
        for (int i = 0; i < alphabet.size(); ++i) {
            const QRect tile(0, i * kHashGlyphSize, kHashGlyphSize, kHashGlyphSize);
            painter.drawText(tile, Qt::AlignCenter, alphabet.mid(i, 1));
        }
        painter.end();

        // Encode signed distance to the outline for each glyph independently.
        // The range covers six pixels on either side of the outline.
        constexpr int range = 6;
        QImage atlas(mask.size(), QImage::Format_Grayscale8);
        for (int glyph = 0; glyph < kFlowGlyphCount; ++glyph) {
            const int top = glyph * kHashGlyphSize;
            for (int y = 0; y < kHashGlyphSize; ++y) {
                auto *output = atlas.scanLine(top + y);
                for (int x = 0; x < kHashGlyphSize; ++x) {
                    const bool inside = mask.constScanLine(top + y)[x] >= 128;
                    int closest = range * range;
                    for (int sy = std::max(y - range, 0); sy <= std::min(y + range, kHashGlyphSize - 1); ++sy) {
                        const auto *line = mask.constScanLine(top + sy);
                        for (int sx = std::max(x - range, 0); sx <= std::min(x + range, kHashGlyphSize - 1); ++sx) {
                            if ((line[sx] >= 128) != inside) {
                                const int dx = sx - x;
                                const int dy = sy - y;
                                closest = std::min(closest, dx * dx + dy * dy);
                            }
                        }
                    }
                    const float distance = std::sqrt(float(closest)) - 0.5f;
                    output[x] = uchar(std::round(127.5f + (inside ? -distance : distance) * 127.5f / range));
                }
            }
        }
        return atlas;
    }

    std::array<quint8, kHashValueCount * kHashDigits> makeHashValues()
    {
        std::array<quint8, kHashValueCount * kHashDigits> values{};
        for (int i = 0; i < kHashValueCount; ++i) {
            const auto seed = QByteArrayLiteral("xmb-flow/") + QByteArray::number(i);
            const auto digest = QCryptographicHash::hash(seed, QCryptographicHash::Sha256);
            for (int j = 0; j < kHashDigits / 2; ++j) {
                const auto byte = quint8(digest.at(j));
                values[i * kHashDigits + j * 2] = byte >> 4;
                values[i * kHashDigits + j * 2 + 1] = byte & 0x0F;
            }
        }
        return values;
    }

    static constexpr const char *kBgVertex = R"GLSL(
#version 330 core
layout(location=0) in vec2 aPos;
out vec2 vUvYDown;
void main() {
    vUvYDown = vec2(aPos.x * 0.5 + 0.5, 1.0 - (aPos.y * 0.5 + 0.5));
    gl_Position = vec4(aPos, 0.0, 1.0);
}
)GLSL";

    static constexpr const char *kBgFragment = R"GLSL(
#version 330 core
in vec2 vUvYDown;
out vec4 oColor;
uniform vec3 uColorStart;
uniform vec3 uColorEnd;
uniform vec2 uDir;
uniform float uTMin;
uniform float uTSpan;
uniform vec2 uViewportOriginPx;
uniform vec2 uViewportSizePx;
uniform vec2 uVirtualSizePx;
uniform vec2 uReferenceSizePx;
uniform float uMultiscreenDebug;

float gridLine(float worldX, float spacing, float widthPx) {
    float m = mod(worldX, spacing);
    float d = min(m, spacing - m);
    return 1.0 - smoothstep(widthPx, widthPx + 1.0, d);
}

void main() {
    vec2 world = uViewportOriginPx + vUvYDown * uViewportSizePx;
    vec2 worldUv = world / max(uVirtualSizePx, vec2(1.0));
    float t = dot(worldUv, uDir);
    float u = clamp((t - uTMin) / max(uTSpan, 1e-6), 0.0, 1.0);
    float g = u * u * (3.0 - 2.0 * u);
    vec3 base = mix(uColorStart, uColorEnd, g);
    if (uNebulaFog)
        base = compositeFog(base, vec2(vUvYDown.x, 1.0 - vUvYDown.y), world,
                            uViewportOriginPx, uViewportSizePx);

    if (uMultiscreenDebug > 0.5) {
        float minor = max(
            gridLine(world.x, max(uReferenceSizePx.x / 4.0, 1.0), 1.0),
            gridLine(world.y, max(uReferenceSizePx.y / 4.0, 1.0), 1.0));
        float major = max(
            gridLine(world.x, max(uReferenceSizePx.x, 1.0), 2.0),
            gridLine(world.y, max(uReferenceSizePx.y, 1.0), 2.0));
        float virtualEdge = max(max(
            1.0 - smoothstep(0.0, 2.0, abs(world.x)),
            1.0 - smoothstep(0.0, 2.0, abs(world.x - uVirtualSizePx.x))), max(
            1.0 - smoothstep(0.0, 2.0, abs(world.y)),
            1.0 - smoothstep(0.0, 2.0, abs(world.y - uVirtualSizePx.y))));
        base = mix(base, vec3(0.62), minor * 0.22);
        base = mix(base, vec3(0.92), major * 0.62);
        base = mix(base, vec3(1.0), virtualEdge * 0.85);
    }

    oColor = vec4(base, 1.0);
}
)GLSL";

    static constexpr const char *kWaveVertex = R"GLSL(
#version 330 core
layout(location=0) in vec2 aPos;
uniform sampler2D uSplineTex;
uniform sampler2D uRibbonWake;
uniform bool uRibbonWakeEnabled;
uniform float uReactionCalm;
uniform int uRibbonLane;
uniform sampler2D uEntropyField;
uniform int uEntropyStrands;
uniform int uStripSegments;
out vec2 vStrip;
uniform float uTime;
uniform float flowSpeed;
uniform float tension;
uniform float damping;
uniform float uSplineLength;
uniform float spacing;
uniform float perturbation;
uniform float perturbationScale;
uniform float timeStep;
uniform float waveCosAmp;
uniform float waveBias;
uniform float waveHeightScale;
uniform float waveSoftClip;
uniform float ffdYAmp;
uniform float ffdZAmp;
uniform float zDetailScale;
uniform vec3 ffdScale1;
uniform vec3 ffdScale2;
uniform vec3 ffdOffset;
uniform vec2 uPointer;
uniform vec2 uInteractionCenter;
uniform float uInteractionRadius;
uniform vec2 uInteractionSign;
uniform vec2 uFlow;
uniform vec2 uViewport;
uniform float uPointerStrength;
uniform float uWaveVariant;
uniform float uWaveYOffset;
uniform float uZoom;
uniform vec2 uHorizontalDomain;
uniform vec2 uZoomOffsetPx;
uniform vec2 uViewportOriginPx;
uniform vec2 uViewportSizePx;
uniform vec2 uVirtualSizePx;
uniform vec2 uReferenceSizePx;
uniform int uRenderStyle;
uniform int uParticleStyle;
uniform bool uHashFlows;
uniform int uAsciiMode;
uniform int uHashLane;
uniform int uHashStrands;
uniform int uHashFirstColumn;
uniform int uHashColumnCount;
uniform float uHashSpacing;
uniform float uHashTravel;
uniform usampler2D uHashValues;
out vec3 vPos;
out float vFilament;
out float vDepth;
out float vWakeGlow;
out vec2 vHashPlane;
flat out float vHashGlyph;
flat out float vAsciiPulse;
flat out mat3 vHashViewToLocal;
flat out float vHashDepthScale;
uniform int uStripBands;
vec4 strandState(float x, int strand) {
    vec2 size = vec2(textureSize(uEntropyField, 0));
    int row = uRibbonLane * uEntropyStrands + strand;
    // Cubic B-spline using two linear fetches along the same strand.
    // Convex weights prevent overshoot at the boundary with an intact plane.
    float column = x * (size.x - 1.0);
    float t = fract(column), h = 1.0 - t;
    vec4 w = vec4(h*h*h, 4.0 - 6.0*t*t + 3.0*t*t*t,
                  4.0 - 6.0*h*h + 3.0*h*h*h, t*t*t) / 6.0;
    vec2 pair = w.xz + w.yw;
    vec2 xs = (floor(column) + vec2(-0.5, 1.5) + w.yw / pair) / size.x;
    float rowY = (float(row) + 0.5) / size.y;
    return pair.x * texture(uEntropyField, vec2(xs.x, rowY))
               + pair.y * texture(uEntropyField, vec2(xs.y, rowY));
}
void main() {
    vec2 uv = (aPos + 1.0) * 0.5;
    float edge = 0.0;
    float loose = 0.0;
    vec4 state = vec4(0.0);
    if (uStripSegments > 0) {
        // Partition the normal mesh into contiguous ribbons. Each ribbon
        // owns both boundaries; once settled, neighbours share identical UVs.
        int strand = gl_InstanceID * uEntropyStrands / uStripBands;
        int first = (strand * uStripBands + uEntropyStrands - 1) / uEntropyStrands;
        int end = ((strand + 1) * uStripBands + uEntropyStrands - 1) / uEntropyStrands;
        int boundary = gl_InstanceID + 1 - (gl_VertexID & 1);
        edge = 2.0 * float(boundary - first) / float(end - first) - 1.0;
        uv.x = float(gl_VertexID / 2) / float(uStripSegments);
        state = strandState(uv.x, strand);
        loose = smoothstep(0.035, 0.48, state.z);
        float rest = float(boundary) / float(uStripBands);
        float centre = (float(strand) + 0.5) / float(uEntropyStrands);
        uv.y = mix(rest, centre, loose);
    }
    float sourceDepth = uStripSegments > 0 ? uv.y * 2.0 - 1.0 : aPos.y;
    float strandPhase = 0.0;
    if (uHashFlows) {
        int strand = gl_InstanceID / uHashColumnCount;
        int column = uHashFirstColumn + gl_InstanceID % uHashColumnCount;
        ivec2 shape = textureSize(uHashValues, 0);
        int block = int(floor(float(column) / float(shape.x)));
        int digit = column - block * shape.x;
        int value = ((block * 67 + strand * 43 + uHashLane * 131) % shape.y + shape.y) % shape.y;
        vHashGlyph = float(texelFetch(uHashValues, ivec2(digit, value), 0).r);
        vAsciiPulse = 1.0;
        if (uAsciiMode == 2 || uAsciiMode == 3) {
            float tick = uAsciiMode == 2 ? floor(uTime * 0.8 + float(strand) * 0.37 + float(column) * 0.013) : 0.0;
            float seed = fract(sin(float(column) * 12.9898 + float(strand) * 78.233 + tick * 3.17) * 43758.5453);
            vHashGlyph = min(80.0, floor(seed * 81.0));
            vAsciiPulse = pow(1.0 - fract(float(column) * 0.075 + float(strand) * 0.37 + uTime * 0.65), 2.0);
        }
        strandPhase = float(strand) * 2.40 + float(uHashLane) * 0.79;
        float stagger = fract(sin(float(strand) * 78.233 + float(uHashLane) * 3.13) * 43758.5453);
        // Keep digit spacing even within the digest and leave a narrow gutter at its boundary.
        float x = (float(column) + stagger - 0.18 * float(digit) / float(shape.x - 1))
            * uHashSpacing + uHashTravel;
        float desktopU = x / max(uVirtualSizePx.x, 1.0);
        uv.x = (desktopU - uHorizontalDomain.x) / (uHorizontalDomain.y - uHorizontalDomain.x);
        uv.y = (float(strand) + 0.5) / float(uHashStrands);
        if (uv.x < 0.0 || uv.x > 1.0) {
            gl_Position = vec4(2.0, 2.0, 0.0, 1.0);
            return;
        }
        sourceDepth = uv.y * 2.0 - 1.0;
    }

    // Build one complete virtual-desktop mesh in every renderer. Projection is
    // performed in this shared scene before the result is converted to the
    // local output NDC, so perspective and zoom cannot restart at a seam.
    // Keep a horizontal overscan so waves continue beyond both screen edges.
    // Wide source domain prevents dynamic zoom from exhausting the mesh at
    // either horizontal edge (the visible viewport still performs clipping).
    float worldX = (uv.x * (uHorizontalDomain.y - uHorizontalDomain.x) + uHorizontalDomain.x) * uVirtualSizePx.x;
    float desktopU = worldX / max(uVirtualSizePx.x, 1.0);
    float phaseU = worldX / max(uReferenceSizePx.x, 1.0);
    float waveX = phaseU * 2.0 - 1.0;
    float sceneX = (worldX - uVirtualSizePx.x * 0.5)
        * 2.0 / max(uReferenceSizePx.x, 1.0);
    vec3 p = vec3(sceneX, 0.0, sourceDepth);
    // Wrap the spline outside the virtual desktop instead of clamping its
    // last texel; clamping was the source of the stretched outer mesh.
    vec2 splineUv = vec2(fract(desktopU), uv.y);

    float splineHeight = texture(uSplineTex, splineUv).r;
    p.y = splineHeight;
    vec3 waveP = vec3(waveX, p.y, p.z);
    vec3 ffd1 = waveP * ffdScale1 + ffdOffset;
    vec3 ffd2 = waveP * ffdScale2 + ffdOffset;
    p.y += sin(ffd1.x + uTime * flowSpeed * mix(1.2, 1.34, uWaveVariant) + uWaveVariant * 0.8) * ffdYAmp;
    p.z += cos(ffd2.z + uTime * flowSpeed * mix(1.1, 1.27, uWaveVariant) + uWaveVariant * 1.1) * ffdZAmp;
    float baseWave = cos(waveX * 2.0 + uTime * mix(0.62, 0.78, uWaveVariant) * timeStep + uWaveVariant * 1.2) * waveCosAmp + waveBias;
    baseWave *= (1.0 - damping);
    baseWave += tension * sin(waveX * uSplineLength + uTime * flowSpeed * timeStep * mix(0.42, 0.58, uWaveVariant) + uWaveVariant * 1.4);
    float structured = perturbation * perturbationScale * (
        sin((waveX * uSplineLength * 6.0 + p.z * 0.5) * spacing * 0.01 + uTime * flowSpeed * timeStep * mix(0.92, 1.06, uWaveVariant) + uWaveVariant * 0.9) * 0.5 +
        sin((waveX * uSplineLength * 10.0 - p.z * 0.8) * spacing * 0.005 + uTime * flowSpeed * timeStep * mix(0.44, 0.61, uWaveVariant) + uWaveVariant * 1.3) * 0.25
    );
    float totalWave = (baseWave + structured) * waveHeightScale;
    totalWave = waveSoftClip * tanh(totalWave / max(waveSoftClip, 1e-4));
    p.y -= totalWave * (1.0 - 0.85 * uReactionCalm);
    vec2 uv2 = splineUv;
    uv2.x = fract(uv2.x + uTime * flowSpeed * 0.06 * timeStep);
    p.z -= texture(uSplineTex, uv2).r * zDetailScale;
    p.y += sin(waveX * 3.1 + uTime * flowSpeed * 0.8 + uWaveVariant * 1.6) * 0.012 * uWaveVariant;
    p.y += uWaveYOffset;

    float renderYSign = (uRenderStyle == 1) ? -1.0 : 1.0;
    float filamentPhase = uv.y * 24.0 + sin(phaseU * 7.5 - uTime * flowSpeed * 0.7) * 0.09;
    float filament = pow(0.5 + 0.5 * cos(filamentPhase * 6.28318530718), 4.0);
    if (uPointerStrength != 0.0) {
        float basePerspective = 1.0 / (1.0 + clamp(p.z, -1.1, 1.1) * 0.085);
        vec2 projectedBase = p.xy * basePerspective;
        vec2 interactionBaseWorld = vec2(
            uVirtualSizePx.x * 0.5 + projectedBase.x * uReferenceSizePx.x * 0.5,
            uVirtualSizePx.y * 0.5 - renderYSign * projectedBase.y * uReferenceSizePx.y * 0.5);
        vec2 screen = interactionBaseWorld * uZoom + uZoomOffsetPx;
        vec2 offset = screen - uPointer;
        float radius = clamp(uReferenceSizePx.x * 0.09 * uInteractionRadius, 40.0, 320.0);
        vec2 contactOffset = offset / vec2(1.25, 1.0);
        float distanceSquared = dot(contactOffset, contactOffset);
        float outerRadius = radius * 1.5;
        // Beyond the smoothstep endpoint the cursor has no effect on the wave.
        if (distanceSquared < outerRadius * outerRadius) {
            float influence = exp(-distanceSquared / (radius * radius))
                * (1.0 - smoothstep(radius * 0.65, outerRadius, sqrt(distanceSquared)));
            float filamentResponse = 0.92 + filament * 0.28;
            vec2 stretch = (offset * 0.36 + uFlow * 0.04)
                * influence * uPointerStrength * filamentResponse;
            p.xy += vec2(stretch.x, -renderYSign * stretch.y) * uInteractionSign * 2.0
                / (uReferenceSizePx * sqrt(clamp(uZoom, 0.40, 3.50)));

            float depthPolarity = sin((filamentPhase + phaseU * 0.31) * 6.28318530718);
            float gestureDepth = 0.045 + min(sqrt(dot(uFlow, uFlow)) / 42.0, 1.0) * 0.085;
            p.z += depthPolarity * gestureDepth * influence * uPointerStrength;
        }
    }
    float perspective = 1.0 / (1.0 + clamp(p.z, -1.2, 1.2) * 0.095);
    vWakeGlow = 0.0;
    if (uRibbonWakeEnabled) {
        // Match the particle's displayed X after cursor deformation and perspective,
        // but before the shared camera or output clipping is applied.
        float projectedU = 0.5 + p.x * perspective * uReferenceSizePx.x / (2.0 * max(uVirtualSizePx.x, 1.0));
        float wakeX = (projectedU - uHorizontalDomain.x) / (uHorizontalDomain.y - uHorizontalDomain.x);
        if (wakeX >= 0.0 && wakeX <= 1.0) {
            vec2 wakeSize = vec2(textureSize(uRibbonWake, 0));
            vec2 wakeUv = vec2(wakeX * (wakeSize.x - 1.0) + 0.5, float(uRibbonLane) + 0.5) / wakeSize;
            float wake = texture(uRibbonWake, wakeUv).r * (1.0 - 0.65 * sourceDepth * sourceDepth);
            p.y += wake;
            vWakeGlow = smoothstep(0.003, 0.043, abs(wake));
        }
    }
    vStrip = vec2(loose, edge);
    if (uStripSegments > 0) {
        float release = smoothstep(0.035, 0.24, state.z);
        p.yz += release * state.xy;
        p.y += loose * 0.86 * (texture(uSplineTex, vec2(splineUv.x, 0.5)).r - splineHeight);
        p.z -= loose * 0.84 * sourceDepth;
        p.y += loose * edge * (3.4 + 2.2 * state.w) / (max(uReferenceSizePx.y, 1.0) * sqrt(uZoom));
        vWakeGlow += release * state.w;
        perspective = 1.0 / (1.0 + clamp(p.z, -1.2, 1.2) * 0.095);
    } else if (uHashFlows && uEntropyStrands > 0) {
        int strand = min(int(uv.y * float(uEntropyStrands)), uEntropyStrands - 1);
        state = strandState(uv.x, strand);
        p.yz += state.xy;
        vWakeGlow += state.w;
        perspective = 1.0 / (1.0 + clamp(p.z, -1.2, 1.2) * 0.095);
    }
    vec2 projected = p.xy * perspective;
    vec2 projectedBaseWorld = vec2(
        uVirtualSizePx.x * 0.5 + projected.x * uReferenceSizePx.x * 0.5,
        uVirtualSizePx.y * 0.5 - renderYSign * projected.y * uReferenceSizePx.y * 0.5);
    if (uHashFlows && uZoom > 1.0) {
        // At reading distance, space the lines across the ribbon while keeping
        // its centerline, wave motion and per-character 3D perspective.
        float centerHeight = p.y - splineHeight + texture(uSplineTex, vec2(splineUv.x, 0.5)).r;
        float centerPerspective = 1.0 / (1.0 + clamp(p.z - sourceDepth, -1.2, 1.2) * 0.095);
        float lineY = uVirtualSizePx.y * 0.5
            + (sourceDepth * 0.102 - renderYSign * centerHeight * centerPerspective) * uReferenceSizePx.y * 0.5;
        projectedBaseWorld.y = mix(projectedBaseWorld.y, lineY, 0.94 * smoothstep(1.0, 3.3, uZoom));
    }
    projectedBaseWorld.y += strikeDisplacement(projectedBaseWorld.x, uRibbonLane);
    vec2 projectedWorld = projectedBaseWorld * uZoom + uZoomOffsetPx;
    if (uHashFlows) {
        if (uAsciiMode == 1) {
            float density = clamp(0.12 + 0.45 * filament + 0.23 * smoothstep(0.0, 0.35, abs(p.y)) + 0.20 * vWakeGlow, 0.0, 0.999);
            vHashGlyph = 16.0 + floor(density * 9.0);
        }
        // Build a local 3D frame for each character. The quad only bounds the
        // rays that can intersect the rotating solid, in shared desktop space.
        float motion = uTime * flowSpeed * 3.2;
        float yaw = 0.30 + 0.13 * sin(waveX * 1.6 + motion + strandPhase);
        float pitch = 0.12 * cos(strandPhase) + 0.14 * sin(waveX * 1.1 + motion);
        float roll = 0.07 * sin(waveX * 1.8 + strandPhase + motion * 0.65);
        float cy = cos(yaw), sy = sin(yaw);
        float cp = cos(pitch), sp = sin(pitch);
        float cr = cos(roll), sr = sin(roll);
        mat3 turn = mat3(cy, 0.0, -sy, 0.0, 1.0, 0.0, sy, 0.0, cy);
        mat3 nod = mat3(1.0, 0.0, 0.0, 0.0, cp, sp, 0.0, -sp, cp);
        mat3 bank = mat3(cr, sr, 0.0, -sr, cr, 0.0, 0.0, 0.0, 1.0);
        vHashViewToLocal = transpose(bank * nod * turn);
        vHashPlane = aPos * 1.28;
        float halfSize = mix(3.05, 3.42, smoothstep(1.0, 3.5, uZoom));
        projectedWorld += vec2(vHashPlane.x, -vHashPlane.y) * halfSize * uZoom * perspective;
        vHashDepthScale = 0.22 * halfSize / uReferenceSizePx.y;
    }
    vec2 localUv = (projectedWorld - uViewportOriginPx) / uViewportSizePx;
    vec2 localNdc = vec2(localUv.x * 2.0 - 1.0, 1.0 - localUv.y * 2.0);
    gl_Position = vec4(localNdc, clamp(p.z * 0.22, -0.95, 0.95), 1.0);
    vPos = p;
    vFilament = filament;
    vDepth = p.z;
}
)GLSL";

    static constexpr const char *kWaveFragment = R"GLSL(
#version 330 core
in vec3 vPos;
in float vFilament;
in float vDepth;
in float vWakeGlow;
in vec2 vStrip;
uniform int uStripSegments;
in vec2 vHashPlane;
flat in float vHashGlyph;
flat in float vAsciiPulse;
flat in mat3 vHashViewToLocal;
flat in float vHashDepthScale;
out vec4 oColor;
uniform float opacity;
uniform float brightness;
uniform float fresnelPower;
uniform float fresnelScale;
uniform int uWaveColorPalette;
uniform bool uWaveGroupColors;
uniform int uWaveGroup;
uniform float uFlowColorGradient;
uniform float uFlowColorSaturation;
uniform float uFlowColorBrightness;
uniform bool uFlowColorAnimation;
uniform float uFlowColorAnimationTime;
uniform vec3 uFlowUpperColor;
uniform vec3 uFlowCenterColor;
uniform vec3 uFlowLowerColor;
uniform bool uHashFlows;
uniform int uAsciiMode;
uniform float uZoom;
uniform sampler2DArray uHashAtlas;

float glyphDistance(vec3 p) {
    vec2 uv = vec2(p.x, -p.y) * 0.5 + 0.5;
    float outline = (textureLod(uHashAtlas, vec3(uv, vHashGlyph), 0.0).r - 0.5) * 0.50;
    outline = max(outline, max(abs(p.x), abs(p.y)) - 1.0);
    vec2 sides = vec2(outline, abs(p.z) - 0.19);
    return length(max(sides, 0.0)) + min(max(sides.x, sides.y), 0.0) - 0.023;
}

bool traceGlyph(out vec3 hit, out float travel) {
    const float rayStart = -1.40;
    vec3 origin = vHashViewToLocal * vec3(vHashPlane, rayStart);
    vec3 direction = vHashViewToLocal[2];
    // Clip the ray to the local bounds before looking for the extruded outline.
    vec3 extent = vec3(0.70, 0.85, 0.27);
    vec3 inv = sign(direction + vec3(1e-8)) / max(abs(direction), vec3(1e-5));
    vec3 a = (-extent - origin) * inv;
    vec3 b = (extent - origin) * inv;
    vec3 start = min(a, b);
    vec3 end = max(a, b);
    travel = max(0.0, max(start.x, max(start.y, start.z)));
    float limit = min(end.x, min(end.y, end.z));
    float tolerance = mix(0.050, 0.017, smoothstep(1.0, 3.5, uZoom));
    for (int step = 0; step < 24 && travel <= limit; ++step) {
        hit = origin + direction * travel;
        float distance = glyphDistance(hit);
        if (distance <= tolerance) {
            travel += rayStart;
            return true;
        }
        travel += distance * 0.78;
    }
    return false;
}

vec3 glyphNormal(vec3 p) {
    const vec2 e = vec2(0.021, -0.021);
    vec3 gradient = e.xyy * glyphDistance(p + e.xyy)
        + e.yyx * glyphDistance(p + e.yyx)
        + e.yxy * glyphDistance(p + e.yxy)
        + e.xxx * glyphDistance(p + e.xxx);
    return transpose(vHashViewToLocal) * normalize(gradient);
}

void main() {
    gl_FragDepth = gl_FragCoord.z;
    float depthLight = mix(0.82, 1.14, clamp(0.5 - vDepth * 0.32, 0.0, 1.0));
    vec3 paletteColor;
    switch (uWaveColorPalette) {
        case 1: // Aurora
            paletteColor = uWaveGroupColors && uWaveGroup == 0 ? vec3(0.28, 0.88, 0.72)
                : (uWaveGroupColors && uWaveGroup == 2 ? vec3(0.12, 0.78, 0.58) : vec3(0.18, 1.00, 0.70));
            break;
        case 2: // Ice
            paletteColor = uWaveGroupColors && uWaveGroup == 0 ? vec3(0.46, 0.84, 1.00)
                : (uWaveGroupColors && uWaveGroup == 2 ? vec3(0.20, 0.62, 0.92) : vec3(0.30, 0.78, 1.00));
            break;
        case 3: // Sunset
            paletteColor = uWaveGroupColors && uWaveGroup == 0 ? vec3(1.00, 0.55, 0.28)
                : (uWaveGroupColors && uWaveGroup == 2 ? vec3(0.92, 0.28, 0.22) : vec3(1.00, 0.40, 0.18));
            break;
        case 4: // Neon
            paletteColor = uWaveGroupColors && uWaveGroup == 0 ? vec3(1.00, 0.38, 0.88)
                : (uWaveGroupColors && uWaveGroup == 2 ? vec3(0.68, 0.20, 1.00) : vec3(0.94, 0.24, 1.00));
            break;
        case 5: // User-editable group colors
            paletteColor = uWaveGroup == 0 ? uFlowUpperColor
                : (uWaveGroup == 2 ? uFlowLowerColor : uFlowCenterColor);
            break;
        case 0:
        default: paletteColor = vec3(1.0); break; // Original: neutral white
    }
    if (uFlowColorGradient > 0.0) {
        float highlight = uFlowColorGradient * clamp(vFilament, 0.0, 1.0) * 0.35;
        paletteColor = mix(paletteColor, min(vec3(1.0), paletteColor * 1.25 + vec3(0.08)), highlight);
    }
    float colorLuma = dot(paletteColor, vec3(0.2126, 0.7152, 0.0722));
    paletteColor = mix(vec3(colorLuma), paletteColor, uFlowColorSaturation) * uFlowColorBrightness;
    if (uFlowColorAnimation && uWaveColorPalette != 0) {
        float hueAngle = 6.28318530718 * mod(uFlowColorAnimationTime / 60.0, 1.0);
        float hueCos = cos(hueAngle);
        float hueSin = sin(hueAngle);
        vec3 yiq = vec3(
            dot(paletteColor, vec3(0.299, 0.587, 0.114)),
            dot(paletteColor, vec3(0.596, -0.274, -0.322)),
            dot(paletteColor, vec3(0.211, -0.523, 0.312)));
        float rotatedI = yiq.y * hueCos - yiq.z * hueSin;
        float rotatedQ = yiq.y * hueSin + yiq.z * hueCos;
        paletteColor = vec3(yiq.x) + rotatedI * vec3(0.956, -0.272, -1.106)
            + rotatedQ * vec3(0.621, -0.647, 1.703);
    }
    if (uHashFlows) {
        if (uAsciiMode == 1 || uAsciiMode == 2) {
            vec2 uv = vec2(vHashPlane.x, -vHashPlane.y) * 0.5 + 0.5;
            if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) discard;
            float sdf = texture(uHashAtlas, vec3(uv, vHashGlyph)).r;
            float aa = max(fwidth(sdf), 0.015);
            float coverage = 1.0 - smoothstep(0.5 - aa, 0.5 + aa, sdf);
            if (coverage < 0.05) discard;
            vec3 ink = clamp(paletteColor, 0.0, 1.0);
            if (uAsciiMode == 2) ink = mix(ink * 0.28, mix(ink, vec3(0.85, 1.0, 0.9), 0.6), vAsciiPulse);
            gl_FragDepth = gl_FragCoord.z;
            oColor = vec4(ink * (1.0 + 0.2 * vWakeGlow), coverage * clamp(sqrt(opacity), 0.0, 1.0));
            return;
        }
        vec3 hit;
        float travel;
        if (!traceGlyph(hit, travel))
            discard;

        vec3 normal = glyphNormal(hit);
        vec3 light = normalize(vec3(-0.65, 0.78, -0.85));
        float diffuse = max(dot(normal, light), 0.0);
        vec3 halfVector = normalize(light + vec3(0.0, 0.0, -1.0));
        float highlight = pow(max(dot(normal, halfVector), 0.0), 14.0);
        float rim = pow(1.0 - abs(normal.z), 2.0);
        vec3 color = clamp(paletteColor, 0.0, 1.0);
        if (uWaveColorPalette == 0) {
            color = mix(vec3(0.10, 0.66, 0.24), vec3(0.07, 0.52, 0.35),
                        clamp(0.48 - vDepth * 0.38 + vFilament * 0.17, 0.0, 1.0));
        } else {
            float peak = max(color.r, max(color.g, color.b));
            color /= max(0.58, peak);
        }
        vec3 lit = color * (0.42 + 0.77 * diffuse + 0.23 * rim + 0.18 * vWakeGlow);
        lit += mix(color, vec3(1.0), 0.45) * highlight * (uWaveColorPalette == 0 ? 0.16 : 0.46);
        if (uAsciiMode == 3) lit = mix(lit, vec3(0.48, 0.85, 1.0), clamp(rim * 0.65 + highlight * 0.35, 0.0, 1.0));
        gl_FragDepth = clamp(gl_FragCoord.z + travel * vHashDepthScale, 0.0, 1.0);
        oColor = vec4(lit, clamp((0.94 - vDepth * 0.18) * sqrt(opacity), 0.18, 1.0));
        return;
    }
    vec3 dx = dFdx(vPos);
    vec3 dy = dFdy(vPos);
    vec3 N = normalize(cross(dx, dy));
    float F = fresnelScale * pow(1.0 + dot(vec3(0.0, 0.0, -1.0), N), fresnelPower);
    float filamentBody = F * mix(0.92, 1.18, vFilament) + 0.032 * vFilament;
    // Mark the moving bend using the ribbon's own color, not a second particle trail.
    float crest = vWakeGlow * mix(0.055, 0.20, vFilament);
    float coverage = 1.0;
    if (uStripSegments > 0) {
        float radial = abs(vStrip.y);
        float core = 1.0 - smoothstep(0.0, 0.42, radial);
        float halo = 1.0 - smoothstep(0.0, 1.0, radial);
        // Change only the material of this same strip as its edges meet.
        coverage = mix(1.0, 0.72 * core + 0.19 * halo, vStrip.x);
        float thread = 0.35 + 0.18 * vFilament + 0.32 * min(vWakeGlow, 1.0);
        filamentBody = mix(filamentBody, thread, vStrip.x);
    }
    oColor = vec4(paletteColor * depthLight, coverage * min(1.0, (filamentBody + crest) * opacity * brightness * depthLight));
}
)GLSL";

    static constexpr const char *kParticleVertex = R"GLSL(
#version 330 core
layout(location=0) in vec3 aSeed;
layout(location=2) in float aEmitter;
layout(location=3) in vec4 aWorldPose;
layout(location=4) in vec3 aVisual; // fragment opacity, size, active lane
uniform float uTime;
uniform float flowSpeed;
uniform float ratio;
uniform float ptSizeBase;
uniform float ptSizeVar;
uniform vec2 uPointer;
uniform vec2 uInteractionCenter;
uniform float uInteractionRadius;
uniform vec2 uInteractionSign;
uniform vec2 uFlow;
uniform vec2 uViewport;
uniform float uPointerStrength;
uniform float uZoom;
uniform vec2 uHorizontalDomain;
uniform vec2 uZoomOffsetPx;
uniform int uUpperCount;
uniform int uCenterCount;
uniform int uLowerCount;
uniform vec2 uViewportOriginPx;
uniform vec2 uViewportSizePx;
uniform vec2 uVirtualSizePx;
uniform vec2 uReferenceSizePx;
uniform int uRenderStyle;
uniform int uParticleStyle;
uniform int uParticleSimulation;
uniform vec2 uFramebufferSizePx;
uniform vec3 uParticleSizes;
uniform int uParticleSizeBuckets;
uniform int uParticleColorStyle;
uniform vec3 uParticleCoreColor;
uniform vec3 uParticleTrailColor;
uniform int uWaveColorPalette;
uniform bool uWaveGroupColors;
uniform bool uLinkFlowParticleColors;
uniform float uFlowColorSaturation;
uniform float uFlowColorBrightness;
uniform bool uFlowColorAnimation;
uniform float uFlowColorAnimationTime;
uniform vec3 uFlowUpperColor;
uniform vec3 uFlowCenterColor;
uniform vec3 uFlowLowerColor;
uniform int uTrailPass;
uniform float uFlowGroupOffset;
uniform float uFlowSpacing;
out float vAlpha;
out vec2 vFragmentUv;

out vec3 vParticleColor;

vec3 particleTint(int style, vec3 seed, float timeValue)
{
    if (style == 1)
        return mix(vec3(0.30, 0.62, 1.0), vec3(0.68, 1.0, 1.0), seed.x);
    if (style == 2)
        return mix(vec3(1.0, 0.34, 0.08), vec3(1.0, 0.88, 0.38), seed.y);
    if (style == 3) {
        float hue = fract(seed.x * 0.67 + seed.y * 0.33 + timeValue * 0.025);
        return 0.58 + 0.42 * cos(6.2831853 * (hue + vec3(0.0, 0.3333333, 0.6666667)));
    }
    return vec3(1.0);
}

vec3 flowPaletteColor(int palette, int group)
{
    vec3 color;
    switch (palette) {
        case 1: // Aurora
            color = uWaveGroupColors && group == 0 ? vec3(0.28, 0.88, 0.72)
                : (uWaveGroupColors && group == 2 ? vec3(0.12, 0.78, 0.58) : vec3(0.18, 1.00, 0.70));
            break;
        case 2: // Ice
            color = uWaveGroupColors && group == 0 ? vec3(0.46, 0.84, 1.00)
                : (uWaveGroupColors && group == 2 ? vec3(0.20, 0.62, 0.92) : vec3(0.30, 0.78, 1.00));
            break;
        case 3: // Sunset
            color = uWaveGroupColors && group == 0 ? vec3(1.00, 0.55, 0.28)
                : (uWaveGroupColors && group == 2 ? vec3(0.92, 0.28, 0.22) : vec3(1.00, 0.40, 0.18));
            break;
        case 4: // Neon
            color = uWaveGroupColors && group == 0 ? vec3(1.00, 0.38, 0.88)
                : (uWaveGroupColors && group == 2 ? vec3(0.68, 0.20, 1.00) : vec3(0.94, 0.24, 1.00));
            break;
        case 5: // Custom: retain the established core/trail color mapping
            color = uTrailPass == 1 ? uFlowLowerColor : uFlowCenterColor;
            break;
        case 0:
        default:
            color = vec3(1.0);
            break;
    }

    float colorLuma = dot(color, vec3(0.2126, 0.7152, 0.0722));
    color = mix(vec3(colorLuma), color, uFlowColorSaturation) * uFlowColorBrightness;
    if (uFlowColorAnimation && palette != 0) {
        float hueAngle = 6.28318530718 * mod(uFlowColorAnimationTime / 60.0, 1.0);
        float hueCos = cos(hueAngle);
        float hueSin = sin(hueAngle);
        vec3 yiq = vec3(
            dot(color, vec3(0.299, 0.587, 0.114)),
            dot(color, vec3(0.596, -0.274, -0.322)),
            dot(color, vec3(0.211, -0.523, 0.312)));
        float rotatedI = yiq.y * hueCos - yiq.z * hueSin;
        float rotatedQ = yiq.y * hueSin + yiq.z * hueCos;
        color = vec3(yiq.x) + rotatedI * vec3(0.956, -0.272, -1.106)
            + rotatedQ * vec3(0.621, -0.647, 1.703);
    }
    return color;
}

void laneParameters(int lane, out float laneY, out float phase, out float variant)
{
    float upperBase = uFlowGroupOffset;
    float lowerBase = -uFlowGroupOffset;
    float regionalSpacing = uFlowSpacing;
    float centerSpacing = uFlowSpacing;

    if (lane < uUpperCount) {
        int i = lane;
        float centered = (uUpperCount > 1) ? (float(i) / float(uUpperCount - 1) - 0.5) : 0.0;
        laneY = upperBase + centered * regionalSpacing;
        float seed = fract(sin(float(11 + i) * 12.9898) * 43758.5453);
        phase = 0.20 + seed * 3.80;
        variant = 0.25 + seed * 2.40;
        return;
    }

    lane -= uUpperCount;
    if (lane < uCenterCount) {
        int i = lane;
        float centered = (uCenterCount > 1) ? (float(i) / float(uCenterCount - 1) - 0.5) : 0.0;
        laneY = centered * centerSpacing;
        float seed = fract(sin(float(101 + i) * 12.9898) * 43758.5453);
        phase = 0.20 + seed * 3.80;
        variant = 0.25 + seed * 2.40;
        return;
    }

    lane -= uCenterCount;
    int i = max(lane, 0);
    float centered = (uLowerCount > 1) ? (float(i) / float(uLowerCount - 1) - 0.5) : 0.0;
    laneY = lowerBase + centered * regionalSpacing;
    float seed = fract(sin(float(211 + i) * 12.9898) * 43758.5453);
    phase = 0.20 + seed * 3.80;
    variant = 0.25 + seed * 2.40;
}

// Match XmbParticles::particlePerspective so picking and impacts use the drawn X/Y.
float particlePerspective(float z) {
    float magnitude = abs(z);
    float edge = clamp((magnitude - 0.8) / 0.8, 0.0, 1.0);
    float depth = min(magnitude, 0.8) + 0.8 * edge * (1.0 - 0.5 * edge);
    return 1.0 / (1.0 + sign(z) * depth * 0.28);
}

void main() {
    int totalFlows = uUpperCount + uCenterCount + uLowerCount;
    bool fragment = uTrailPass == 1;
    vFragmentUv = vec2(0.0);
    if (totalFlows <= 0 || (fragment && aVisual.x <= 0.0)) {
        vAlpha = 0.0;
        gl_PointSize = 0.0;
        gl_Position = vec4(3.0, 3.0, 0.0, 1.0);
        return;
    }

    float sizeScale = (uParticleStyle == 1) ? 2.2 : (uParticleStyle == 2 ? (0.65 + aSeed.z * 1.8) : 0.8);
    bool configuredSize = uParticleSizes.x > 0.0;
    // The emitter's static seed is shared by its trails, so the selected
    // diameter stays the same during transport, interactions and respawns.
    int bucket = min(int(aSeed.x * float(uParticleSizeBuckets)), uParticleSizeBuckets - 1);
    float diameter = uParticleSizes[bucket];
    float pointSize = configuredSize ? diameter : (aSeed.z * ptSizeVar + ptSizeBase) * sizeScale;
    bool volumetric = uParticleSimulation == 1;
    float time = uTime * flowSpeed;
    // Every particle belongs to one of the active XMB flow lanes.
    int lane = volumetric ? int(aVisual.z) : min(totalFlows - 1,
        int(floor(fract(aSeed.x * 17.713 + aSeed.y * 31.117) * float(totalFlows))));

    int flowGroup = lane < uUpperCount ? 0
        : (lane < uUpperCount + uCenterCount ? 1 : 2);
    vParticleColor = uParticleColorStyle == 4
        ? (uTrailPass == 1 ? uParticleTrailColor : uParticleCoreColor)
        : particleTint(uParticleColorStyle, aSeed, uTime);
    if (uLinkFlowParticleColors && uFlowColorAnimation && uWaveColorPalette != 0) {
        vParticleColor = flowPaletteColor(uWaveColorPalette, flowGroup);
    }

    // The particle field also lives once in virtual-desktop world space.
    // Scale normalized travel speed so pixels/second remain close to the
    // original single-monitor behavior as virtual desktop width grows.
    float travelScale = uReferenceSizePx.x / max(uVirtualSizePx.x, 1.0);
    float drift = volumetric ? aWorldPose.w
        : fract(aSeed.y * 50.0 + time * (0.055 + aSeed.x * 0.035) * travelScale);
    float emitterLife = 1.0 - smoothstep(0.02, 0.99, drift);
    if (fragment)
        pointSize = (configuredSize ? diameter * (0.74 + aSeed.z * 0.12) : 2.5 + aSeed.z * 1.4) * aVisual.y;
    else if (volumetric && aEmitter > 0.0)
        pointSize *= 1.0 + 0.65 * emitterLife;
    vec3 p = aWorldPose.xyz;
    if (!volumetric) {
        float laneY;
        float lanePhase;
        float laneVariant;
        laneParameters(lane, laneY, lanePhase, laneVariant);
        float globalU = uHorizontalDomain.y - drift * (uHorizontalDomain.y - uHorizontalDomain.x);
        globalU += sin(time * 0.9 * travelScale + aSeed.y * 15.0 + aSeed.x * 9.0) * 0.0175;
        if (uHorizontalDomain.x == 0.0)
            globalU = clamp(globalU, 0.0, 1.0);
        float particleWorldX = globalU * uVirtualSizePx.x;
        float waveX = particleWorldX / max(uReferenceSizePx.x, 1.0) * 2.0 - 1.0;
        float carrier = sin(waveX * 3.1 + (uTime + lanePhase) * flowSpeed * 0.8 + laneVariant * 1.6)
            * (0.020 + 0.006 * laneVariant);
        carrier += sin(waveX * 6.4 + (uTime + lanePhase) * flowSpeed * 0.43) * 0.018;
        float seedPhase = aSeed.x * 31.0 + aSeed.y * 17.0;
        p = vec3((particleWorldX - uVirtualSizePx.x * 0.5) * 2.0 / max(uReferenceSizePx.x, 1.0),
                 laneY + carrier + (aSeed.z - 0.55) * 0.30 + sin(time * 0.31 + seedPhase) * 0.055,
                 (aSeed.z * 2.0 - 1.0) * 0.26 + sin(time * 0.21 + seedPhase) * 0.055);
    }

    float opVar = mix(
        sin(time * (aSeed.x + 0.5) * 12.0 + aSeed.y * 10.0),
        sin(time * (aSeed.y + 1.5) * 6.0 + aSeed.x * 4.0),
        clamp(p.y * 0.5 + 0.5, 0.0, 1.0)) * aSeed.x + aSeed.y;
    vAlpha = opVar * opVar * (1.0 - fract(aSeed.x + time * 0.00285));
    if (fragment)
        vAlpha = (0.42 + 0.22 * aSeed.y) * aVisual.x;
    else if (volumetric)
        vAlpha *= aVisual.x;
    float renderYSign = (uRenderStyle == 1) ? -1.0 : 1.0;
    if (!volumetric && uPointerStrength != 0.0) {
        // Preserve the original direct cursor deformation in Pseudo-2D.
        float basePerspective = 1.0 / (1.0 + clamp(p.z, -1.1, 1.1) * 0.085);
        vec2 projectedBase = p.xy * basePerspective;
        vec2 interactionBaseWorld = vec2(
            uVirtualSizePx.x * 0.5 + projectedBase.x * uReferenceSizePx.x * 0.5,
            uVirtualSizePx.y * 0.5 - renderYSign * projectedBase.y * uReferenceSizePx.y * 0.5);
        vec2 screen = interactionBaseWorld * uZoom + uZoomOffsetPx;
        vec2 offset = uPointer - screen;
        float radius = clamp(uReferenceSizePx.x * 0.07 * uInteractionRadius, 32.0, 260.0);
        vec2 contactOffset = offset / vec2(1.25, 1.0);
        float distanceSquared = dot(contactOffset, contactOffset);
        float outerRadius = radius * 1.5;
        if (distanceSquared < outerRadius * outerRadius) {
            float influence = exp(-distanceSquared / (radius * radius))
                * (1.0 - smoothstep(radius * 0.65, outerRadius, sqrt(distanceSquared)));
            float particleResponse = (0.90 + aSeed.z * 0.20)
                * (uParticleStyle == 1 ? 1.65 : (uParticleStyle == 2 ? 0.85 + aSeed.z * 0.95 : 0.75));
            vec2 stretch = (offset * 0.38 + uFlow * 0.06)
                * influence * uPointerStrength * particleResponse;
            p.xy += vec2(stretch.x, -renderYSign * stretch.y) * uInteractionSign * 2.0
                / (uReferenceSizePx * sqrt(clamp(uZoom, 0.40, 3.50)));

            float particleDepth = sin(aSeed.x * 47.0 + aSeed.y * 29.0);
            float gestureDepth = 0.04 + min(sqrt(dot(uFlow, uFlow)) / 42.0, 1.0) * 0.08;
            p.z += particleDepth * gestureDepth * influence * uPointerStrength;
        }
    }
    float perspective = volumetric ? particlePerspective(p.z)
        : 1.0 / (1.0 + clamp(p.z, -1.2, 1.2) * 0.095);

    vec2 projected = p.xy * perspective;
    vec2 projectedBaseWorld = vec2(
        uVirtualSizePx.x * 0.5 + projected.x * uReferenceSizePx.x * 0.5,
        uVirtualSizePx.y * 0.5 - renderYSign * projected.y * uReferenceSizePx.y * 0.5);
    vec2 projectedWorld = projectedBaseWorld * uZoom + uZoomOffsetPx;
    vec2 localUv = (projectedWorld - uViewportOriginPx) / uViewportSizePx;
    vec2 localNdc = vec2(localUv.x * 2.0 - 1.0, 1.0 - localUv.y * 2.0);
    float zoomParticleScale = clamp(pow(max(uZoom, 0.40), 0.65), 0.85, 2.40);
    if (configuredSize)
        pointSize *= uFramebufferSizePx.x / uViewportSizePx.x;
    gl_PointSize = pointSize * zoomParticleScale
        * clamp(perspective, uParticleSimulation == 1 ? 0.55 : 0.72,
            uParticleSimulation == 1 ? 1.75 : 1.28);
    // Clip the fragment's footprint at an output edge, not its center.
    if (fragment) {
        vFragmentUv = vec2(float(gl_VertexID & 1), float((gl_VertexID >> 1) & 1));
        localNdc += (vFragmentUv * 2.0 - 1.0) * max(1.0, gl_PointSize) / uFramebufferSizePx;
    }
    gl_Position = vec4(localNdc, clamp(p.z * 0.22, -0.95, 0.95), 1.0);
}
)GLSL";

    static constexpr const char *kParticleFragment = R"GLSL(
#version 330 core
in float vAlpha;
in vec2 vFragmentUv;

in vec3 vParticleColor;
out vec4 oColor;
uniform float particleOpacity;
uniform float uTrailIntensity;
uniform int uTrailPass;
void main() {
    vec2 c = (uTrailPass == 1 ? vFragmentUv : gl_PointCoord) * 2.0 - 1.0;
    float d = dot(c, c);
    float sparkle = d < 1.0 ? (1.0 - d) * (1.0 - d) : 0.0;
    if (sparkle < 0.002) discard;
    float a = vAlpha * particleOpacity * sparkle * (uTrailPass == 1 ? uTrailIntensity : 1.0);
    oColor = vec4(vParticleColor * a, 1.0);
}
)GLSL";

    struct GpuGrid
    {
        GLuint vao = 0;
        GLuint vbo = 0;
        GLuint ibo = 0;
        GLsizei indexCount = 0;
        int resolutionX = 0;
        int resolutionY = 0;
        int firstColumn = -1;
        int lastColumn = -1;
    };

    static qreal sharedAnimationSeconds()
    {
        using Clock = std::chrono::steady_clock;
        static const auto start = Clock::now();
        return std::chrono::duration<qreal>(Clock::now() - start).count();
    }

    // Only GUI ticks mutate this world; Qt blocks the GUI during synchronize().
    std::shared_ptr<XmbParticles::Motion> particleWorld(const QScreen *reference,
                                                       const XmbParticles::Settings &settings)
    {
        if (!reference)
            return std::make_shared<XmbParticles::Motion>(settings);
        struct Entry {
            const QScreen *reference;
            std::weak_ptr<XmbParticles::Motion> motion;
            std::shared_ptr<XmbParticles::LinkedSweep> sweep;
        };
        static std::vector<Entry> worlds;
        std::erase_if(worlds, [](const Entry &entry) { return entry.motion.expired(); });
        std::shared_ptr<XmbParticles::LinkedSweep> sweep;
        for (const auto &entry : worlds) {
            if (entry.reference == reference) {
                sweep = entry.sweep;
                if (auto world = entry.motion.lock(); world && world->settings() == settings)
                    return world;
            }
        }
        // Different per-output particle settings still share one desktop event.
        if (!sweep)
            sweep = std::make_shared<XmbParticles::LinkedSweep>();
        auto world = std::make_shared<XmbParticles::Motion>(settings, sweep);
        worlds.push_back({reference, world, sweep});
        return world;
    }

} // namespace

class XmbRenderer final : public QQuickFramebufferObject::Renderer
{
public:
    XmbRenderer() = default;
    ~XmbRenderer() override
    {
        if (m_context && QOpenGLContext::currentContext() == m_context.data())
            cleanup();
    }

    QOpenGLFramebufferObject *createFramebufferObject(const QSize &size) override
    {
        QOpenGLFramebufferObjectFormat format;
        format.setAttachment(QOpenGLFramebufferObject::CombinedDepthStencil);
        format.setInternalTextureFormat(GL_RGBA8);
        return new QOpenGLFramebufferObject(size, format);
    }

    void synchronize(QQuickFramebufferObject *item) override
    {
        auto *src = static_cast<XmbRendererItem *>(item);
        m_quality = src->m_quality;
        m_meshResolution = src->meshResolution();
        m_particleCount = src->m_particleCount;
        m_waveTime = src->m_waveTime;
        m_linkAcrossScreens = src->m_linkAcrossScreens;
        m_particleTime = src->m_particleTime;
        m_frozen = src->m_frozen;
        m_renderingPaused = src->m_renderingPaused;
        m_waveSpeedMul = src->m_waveSpeed;
        m_particleSpeedMul = src->m_particleSpeed;
        m_flow = src->m_flow;
        m_pointerStrength = src->m_mouseHoverEnabled ? src->m_interactionStrength : 0.0;
        m_viewportLogical = QSizeF(std::max<qreal>(1.0, src->width()), std::max<qreal>(1.0, src->height()));
        m_brightness = src->m_brightness;
        m_zoom = src->m_zoom;
        m_zoomOffsetPx = QVector2D(float(src->m_zoomOffset.x()), float(src->m_zoomOffset.y()));

        const qreal w = std::max<qreal>(1.0, src->m_referenceSizePx.width());
        const qreal h = std::max<qreal>(1.0, src->m_referenceSizePx.height());
        const qreal virtualW = std::max<qreal>(1.0, src->m_virtualSizePx.width());
        const qreal virtualH = std::max<qreal>(1.0, src->m_virtualSizePx.height());
        // uPointer and screen are both expressed as virtual-desktop pixels
        // with an origin at the top-left. Keep the sampled cursor position
        // untouched; applying the old legacy NDC conversion here mirrored the
        // interaction a second time after the global-surface conversion.
        m_pointer = src->m_pointer;
        const QVector2D pointerScene(
            float((src->m_pointer.x() - virtualW * 0.5) * 2.0 / w),
            float((virtualH * 0.5 - src->m_pointer.y()) * 2.0 / h));
        // The interaction center is the raw cursor scene position. The
        // projected vertex is zoomed separately, so comparing both in world
        // pixels keeps the field anchored to the actual cursor.
        m_interactionCenter = pointerScene;
        m_interactionRadius = src->m_interactionRadius;

        m_upperFlowCount = src->m_upperFlowCount;
        m_centerFlowCount = src->m_centerFlowCount;
        m_lowerFlowCount = src->m_lowerFlowCount;
        m_multiscreenDebug = src->m_multiscreenDebug;
        m_interactionDirection = src->m_interactionDirection;
        m_renderStyle = src->m_renderStyle;
        m_hashFlows = src->m_hashFlows;
        m_asciiMode = src->m_asciiMode;
        m_nebulaFlowEnabled = src->m_nebulaFlowEnabled;
        m_nebulaUpperFlowCount = src->m_nebulaUpperFlowCount;
        m_nebulaCenterFlowCount = src->m_nebulaCenterFlowCount;
        m_nebulaLowerFlowCount = src->m_nebulaLowerFlowCount;
        m_nebulaGroupOffset = src->m_nebulaGroupOffset;
        m_nebulaFlowSpacing = src->m_nebulaFlowSpacing;
        m_nebulaSpeed = src->m_nebulaSpeed;
        if (m_nebulaExtraStreams != src->m_nebulaExtraStreams) {
            m_nebulaExtraStreams = src->m_nebulaExtraStreams;
            m_nebulaExtras = XmbNebula::parseExtraProfiles(m_nebulaExtraStreams)
                .value_or(XmbNebula::defaultExtraProfiles());
        }
        m_mainFlowEnabled = src->m_mainFlowEnabled;
        m_particlesEnabled = src->m_particlesEnabled;
        m_nebulaDepth = src->m_nebulaDepth;
        m_nebulaOffset = src->m_nebulaOffset;
        m_nebulaDetail = src->m_nebulaDetail;
        m_nebulaPrimaryColor = src->m_nebulaPrimaryColor;
        m_nebulaSecondaryColor = src->m_nebulaSecondaryColor;
        m_nebulaLightningColor = src->m_nebulaLightningColor;
        m_nebulaLightningRate = src->m_nebulaLightningRate;
        m_splineBackend = src->m_splineBackend;
        m_particleStyle = src->m_particleStyle;
        m_particleSize = src->m_particleSize;
        m_particleMixedSizes = src->m_particleMixedSizes;
        m_particleSizeCount = src->m_particleSizeCount;
        m_particleSecondSize = src->m_particleSecondSize;
        m_particleThirdSize = src->m_particleThirdSize;
        m_nebulaIntensity = src->m_nebulaIntensity;
        m_nebulaSpread = src->m_nebulaSpread;
        m_particleSimulation = src->m_particleSimulation;
        m_trailIntensity = src->m_trailIntensity;
        m_trailDensity = src->m_trailDensity;
        m_trailLength = src->m_trailLength;
        m_particleColorStyle = src->m_particleColorStyle;
        m_waveColorPalette = src->m_waveColorPalette;
        m_waveGroupColors = src->m_waveGroupColors;
        m_linkFlowParticleColors = src->m_linkFlowParticleColors;
        m_flowColorGradient = src->m_flowColorGradient;
        m_flowColorSaturation = src->m_flowColorSaturation;
        m_flowColorBrightness = src->m_flowColorBrightness;
        m_flowColorAnimation = src->m_flowColorAnimation;
        m_particleCoreColor = src->m_particleCoreColor;
        m_particleTrailColor = src->m_particleTrailColor;
        m_flowUpperColor = src->m_flowUpperColor;
        m_flowCenterColor = src->m_flowCenterColor;
        m_flowLowerColor = src->m_flowLowerColor;
        m_flowGroupOffset = float(src->m_flowGroupOffset);
        m_flowSpacing = float(src->m_flowSpacing);
        m_viewportOriginPx = src->m_viewportOriginPx;
        m_viewportSizePx = src->m_viewportSizePx;
        m_virtualSizePx = src->m_virtualSizePx;
        m_referenceSizePx = src->m_referenceSizePx;
        if (m_particlesEnabled && m_particleSimulation == 1 && src->m_particleMotion && !m_frozen && !m_renderingPaused
            && src->m_particleMotion->settings() == src->particleMotionSettings()
            && src->m_motionReferenceScreen == (m_multiscreenDebug ? nullptr : src->m_particleReferenceScreen)) {
            src->m_particleMotion->frame(m_particleTime, float(m_trailLength), m_particleFrame);
            m_particleFrameReady = true;
            m_particleFrameDirty = true;
        } else {
            m_particleFrame.sprites.clear();
            m_particleFrame.fragments.clear();
            m_particleFrame.entropy = {};
            m_particleFrameReady = false;
            m_particleFrameDirty = false;
        }

        // Diagnostic mode isolates multiscreen geometry. It intentionally does
        // not change saved settings; it only suppresses interaction/zoom in the
        // render snapshot so seam validation is unambiguous.
        if (m_multiscreenDebug)
        {
            m_pointerStrength = 0.0;
            m_zoom = 1.0;
        }
    }

    void render() override
    {
        if (m_frozen || m_renderingPaused)
            return;

        if (!ensureInitialized())
        {
            return;
        }

        auto *f = m_gl;
        const QSize fbSize = framebufferObject()->size();
        f->glViewport(0, 0, fbSize.width(), fbSize.height());
        f->glDisable(GL_DEPTH_TEST);
        f->glDisable(GL_CULL_FACE);

        const auto streams = nebulaStreams();
        const bool fogEnabled = !streams.empty();
        if (!fogEnabled)
            m_fogBuffer.reset();
        m_fogActive = fogEnabled && renderNebula(fbSize, streams);
        m_streamStrike = streamStrike(streams, m_fogActive, m_nebulaStrikeOrigin);
        renderBackground();
        if (m_mainFlowEnabled || m_multiscreenDebug) {
            const GLuint splineTexture = updateSplineTexture();
            const bool hashFlows = (m_hashFlows || m_asciiMode != 0) && !m_multiscreenDebug;
            if (!hashFlows) {
                ensureGrid();
                updateGridVisibleRange();
            }
            // The FBO clips the shared source domain to the current output.
            renderWave(hashFlows, splineTexture);
        } else {
            releaseEntropy();
        }
        if (m_particlesEnabled) {
            ensureParticles();
            renderParticles();
        }

        f->glBindVertexArray(0);
        f->glUseProgram(0);

        // Only the GUI-thread frame timer requests another frame. Scheduling
        // one here keeps the render thread/GPU busy after that timer stops.
    }

private:
    bool compileProgram(QOpenGLShaderProgram &program, const QByteArray &vs, const QByteArray &fs)
    {
        if (!program.addShaderFromSourceCode(QOpenGLShader::Vertex, vs))
        {
            qWarning() << "XMB vertex shader:" << program.log();
            return false;
        }
        if (!program.addShaderFromSourceCode(QOpenGLShader::Fragment, fs))
        {
            qWarning() << "XMB fragment shader:" << program.log();
            return false;
        }
        if (!program.link())
        {
            qWarning() << "XMB shader link:" << program.log();
            return false;
        }
        return true;
    }

    bool ensureInitialized()
    {
        if (m_initialized)
            return true;
        auto *ctx = QOpenGLContext::currentContext();
        if (!ctx)
            return false;
        m_gl = QOpenGLVersionFunctionsFactory::get<QOpenGLFunctions_3_3_Core>(ctx);
        if (!m_gl)
        {
            qWarning() << "XMB wallpaper requires an OpenGL 3.3 context";
            return false;
        }
        m_context = ctx;
        m_gl->initializeOpenGLFunctions();

        const auto backgroundFragment = withShaderSource(kBgFragment, XmbNebula::composite);
        if (!compileProgram(m_bgProgram, kBgVertex, backgroundFragment) ||
            !compileProgram(m_waveProgram, withShaderSource(kWaveVertex, XmbNebula::streamStrike), kWaveFragment) ||
            !compileProgram(m_particleProgram, kParticleVertex, kParticleFragment) ||
            !compileProgram(m_nebulaProgram, kBgVertex, XmbNebula::integrate))
        {
            return false;
        }

        const std::array<float, 8> quad = {-1.f, -1.f, 1.f, -1.f, -1.f, 1.f, 1.f, 1.f};
        m_gl->glGenVertexArrays(1, &m_bgVao);
        m_gl->glGenBuffers(1, &m_bgVbo);
        m_gl->glBindVertexArray(m_bgVao);
        m_gl->glBindBuffer(GL_ARRAY_BUFFER, m_bgVbo);
        m_gl->glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(sizeof(quad)), quad.data(), GL_STATIC_DRAW);
        m_gl->glEnableVertexAttribArray(0);
        m_gl->glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
        m_gl->glBindVertexArray(0);

        m_gl->glGenTextures(1, &m_splineTex);
        m_gl->glBindTexture(GL_TEXTURE_2D, m_splineTex);
        m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        m_gl->glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, kSplineTexW, kSplineTexH, 0, GL_RED, GL_FLOAT, nullptr);
        m_gl->glGenTextures(1, &m_ribbonWakeTex);
        m_gl->glBindTexture(GL_TEXTURE_2D, m_ribbonWakeTex);
        m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        m_gl->glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, XmbRibbon::columns, XmbRibbon::maxLanes,
                           0, GL_RED, GL_FLOAT, nullptr);
        m_splineGpu = std::make_unique<XmbSpline::GpuGenerator>();
        if (!m_splineGpu->initialize(m_gl, m_splineTex))
        {
            m_splineGpu->cleanup();
            m_splineGpu.reset();
            qWarning() << "XMB GPU spline unavailable, using CPU path";
        }

        m_initialized = true;
        m_particleGpuTimersEnabled = qEnvironmentVariable("XMB_PARTICLE_GPU_TIMERS") == QStringLiteral("1");
        if (m_particleGpuTimersEnabled)
        {
            for (auto &slot : m_particleGpuQueries)
            {
                m_gl->glGenQueries(1, &slot.sprite);
                m_gl->glGenQueries(1, &slot.trail);
            }
            m_particleGpuDiagnosticClock.start();
            qInfo() << "XMB particle GPU timers enabled (set XMB_PARTICLE_GPU_TIMERS=1 before starting plasmashell)";
        }
        return true;
    }

    void cleanupGrid()
    {
        if (!m_gl)
            return;
        if (m_grid.ibo)
            m_gl->glDeleteBuffers(1, &m_grid.ibo);
        if (m_grid.vbo)
            m_gl->glDeleteBuffers(1, &m_grid.vbo);
        if (m_grid.vao)
            m_gl->glDeleteVertexArrays(1, &m_grid.vao);
        m_grid = {};
    }

    void cleanupParticles()
    {
        if (!m_gl)
            return;
        m_gl->glDeleteBuffers(1, &m_particleMotionVbo);
        m_gl->glDeleteBuffers(1, &m_trailMotionVbo);
        m_particleMotionVbo = m_trailMotionVbo = 0;

        if (m_particleTrailVbo)
            m_gl->glDeleteBuffers(1, &m_particleTrailVbo);
        if (m_particleTrailVao)
            m_gl->glDeleteVertexArrays(1, &m_particleTrailVao);
        if (m_particleVbo)
            m_gl->glDeleteBuffers(1, &m_particleVbo);
        if (m_particleVao)
            m_gl->glDeleteVertexArrays(1, &m_particleVao);
        m_particleTrailVbo = m_particleTrailVao = 0;
        m_particleVbo = m_particleVao = 0;
        m_builtParticleCount = 0;
        m_builtParticleBaseCount = 0;
        m_builtParticleSimulation = -1;
        m_builtTrailDensity = -1.0;
        m_particleFragmentCount = 0;
    }

    void cleanup()
    {
        if (!m_gl)
            return;
        cleanupGrid();
        cleanupParticles();
        m_fogBuffer.reset();
        if (m_fogNoise)
            m_gl->glDeleteTextures(1, &m_fogNoise);
        m_fogNoise = 0;
        if (m_particleGpuTimersEnabled)
        {
            for (auto &slot : m_particleGpuQueries)
            {
                if (slot.sprite)
                    m_gl->glDeleteQueries(1, &slot.sprite);
                if (slot.trail)
                    m_gl->glDeleteQueries(1, &slot.trail);
                slot = {};
            }
            m_particleGpuTimersEnabled = false;
        }
        if (m_splineGpu)
        {
            m_splineGpu->cleanup();
            m_splineGpu.reset();
        }
        m_splineFrame.reset();
        if (m_splineTex)
            m_gl->glDeleteTextures(1, &m_splineTex);
        releaseEntropy();
        if (m_ribbonWakeTex)
            m_gl->glDeleteTextures(1, &m_ribbonWakeTex);
        if (m_hashAtlas)
            m_gl->glDeleteTextures(1, &m_hashAtlas);
        if (m_hashValues)
            m_gl->glDeleteTextures(1, &m_hashValues);
        if (m_bgVbo)
            m_gl->glDeleteBuffers(1, &m_bgVbo);
        if (m_bgVao)
            m_gl->glDeleteVertexArrays(1, &m_bgVao);
        m_splineTex = m_ribbonWakeTex = m_hashAtlas = m_hashValues = m_bgVbo = m_bgVao = 0;
    }

    void ensureGrid()
    {
        const qreal horizontalSpan = m_virtualSizePx.width() / std::max<qreal>(1.0, m_referenceSizePx.width());
        // The wave source lattice covers the complete zoom/navigation envelope
        // The fixed expanded source domain is clipped by the output FBO.
        const int resX = XmbMesh::horizontalResolution(m_meshResolution, horizontalSpan);
        const int resY = XmbQuality::verticalResolution(m_quality);
        if (m_grid.resolutionX == resX && m_grid.resolutionY == resY && m_grid.vao)
            return;
        cleanupGrid();

        m_gl->glGenVertexArrays(1, &m_grid.vao);
        m_gl->glGenBuffers(1, &m_grid.vbo);
        m_gl->glGenBuffers(1, &m_grid.ibo);
        m_gl->glBindVertexArray(m_grid.vao);
        m_gl->glBindBuffer(GL_ARRAY_BUFFER, m_grid.vbo);
        m_gl->glBufferData(GL_ARRAY_BUFFER, 0, nullptr, GL_DYNAMIC_DRAW);
        m_gl->glEnableVertexAttribArray(0);
        m_gl->glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
        m_gl->glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_grid.ibo);
        m_gl->glBufferData(GL_ELEMENT_ARRAY_BUFFER, 0, nullptr, GL_DYNAMIC_DRAW);
        m_gl->glBindVertexArray(0);
        m_grid.indexCount = 0;
        m_grid.resolutionX = resX;
        m_grid.resolutionY = resY;
    }

    XmbMesh::HorizontalWindow visibleWaveWindow() const
    {
        const qreal zoom = std::max<qreal>(XmbZoom::minimum, m_zoom);
        // Invert the exact perspective bounds of the wave shader and reserve
        // only the interaction displacement required for this output.
        return XmbMesh::visibleWorldWindow(
            zoom, m_zoomOffsetPx.x(), m_viewportOriginPx.x(),
            m_viewportSizePx.width(), m_virtualSizePx.width(), m_referenceSizePx.width(),
            m_interactionRadius, m_pointerStrength);
    }

    void updateGridVisibleRange()
    {
        if (!m_grid.vao)
            return;
        const int resX = m_grid.resolutionX;
        const qreal width = std::max<qreal>(1.0, m_virtualSizePx.width());
        const auto visible = visibleWaveWindow();
        const auto columns = XmbMesh::visibleColumns(visible, width, resX);
        const int first = columns.first;
        const int last = columns.last;
        if (first < 0)
        {
            m_grid.indexCount = 0;
            m_grid.firstColumn = m_grid.lastColumn = -1;
            return;
        }
        if (first == m_grid.firstColumn && last == m_grid.lastColumn)
            return;
        const int compactColumns = last - first + 1;
        const auto vertices = XmbMesh::gridVertices(resX, m_grid.resolutionY, first, last);
        m_gl->glBindVertexArray(m_grid.vao);
        m_gl->glBindBuffer(GL_ARRAY_BUFFER, m_grid.vbo);
        m_gl->glBufferData(GL_ARRAY_BUFFER,
                           GLsizeiptr(vertices.size() * sizeof(float)),
                           vertices.data(), GL_DYNAMIC_DRAW);
        // The indices address the compact grid, regardless of where it is in the source.
        if (m_grid.indexCount == 0 || compactColumns != m_grid.lastColumn - m_grid.firstColumn + 1) {
            const auto indices = XmbMesh::gridIndices(compactColumns, m_grid.resolutionY,
                                                       0, compactColumns - 1);
            m_gl->glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_grid.ibo);
            m_gl->glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                               GLsizeiptr(indices.size() * sizeof(quint32)),
                               indices.data(), GL_DYNAMIC_DRAW);
            m_grid.indexCount = GLsizei(indices.size());
        }
        m_gl->glBindVertexArray(0);
        m_grid.firstColumn = first;
        m_grid.lastColumn = last;
    }

    void createMotionBuffer(GLuint &buffer, bool perInstance = false)
    {
        using XmbParticles::MotionVertex;
        static_assert(sizeof(MotionVertex) == 7 * sizeof(float));
        static_assert(offsetof(MotionVertex, alpha) == 4 * sizeof(float));
        m_gl->glGenBuffers(1, &buffer);
        m_gl->glBindBuffer(GL_ARRAY_BUFFER, buffer);
        m_gl->glEnableVertexAttribArray(3);
        m_gl->glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(MotionVertex), nullptr);
        m_gl->glEnableVertexAttribArray(4);
        m_gl->glVertexAttribPointer(4, 3, GL_FLOAT, GL_FALSE, sizeof(MotionVertex),
                                   reinterpret_cast<const void *>(offsetof(MotionVertex, alpha)));
        if (perInstance) {
            m_gl->glVertexAttribDivisor(3, 1);
            m_gl->glVertexAttribDivisor(4, 1);
        }
    }

    void ensureParticles()
    {
        const int count = std::clamp(m_particleCount, XmbParticles::minimumCount, XmbParticles::maximumCount);
        const bool volumetric = m_particleSimulation == 1;
        const double trailDensity = XmbParticles::clampTrailDensity(m_trailDensity);
        if (m_particleVao && m_builtParticleBaseCount == count
            && m_builtParticleSimulation == m_particleSimulation
            && qFuzzyCompare(m_builtTrailDensity, trailDensity))
            return;
        cleanupParticles();

        const XmbParticles::ParticleData data =
            XmbParticles::build(count, volumetric, trailDensity);

        m_gl->glGenVertexArrays(1, &m_particleVao);
        m_gl->glGenBuffers(1, &m_particleVbo);
        m_gl->glBindVertexArray(m_particleVao);
        m_gl->glBindBuffer(GL_ARRAY_BUFFER, m_particleVbo);
        m_gl->glBufferData(GL_ARRAY_BUFFER,
                           GLsizeiptr(data.spriteVertices.size() * sizeof(float)),
                           data.spriteVertices.data(), GL_STATIC_DRAW);
        m_gl->glEnableVertexAttribArray(0);
        m_gl->glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
        m_gl->glEnableVertexAttribArray(2);
        m_gl->glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                                    reinterpret_cast<const void *>(3 * sizeof(float)));
        if (volumetric) {
            createMotionBuffer(m_particleMotionVbo);
            const std::vector<XmbParticles::MotionVertex> initialMotion((static_cast<std::size_t>(count)));
            m_gl->glBindBuffer(GL_ARRAY_BUFFER, m_particleMotionVbo);
            m_gl->glBufferData(GL_ARRAY_BUFFER,
                GLsizeiptr(initialMotion.size() * sizeof(XmbParticles::MotionVertex)),
                initialMotion.data(), GL_STREAM_DRAW);
        }
        m_gl->glBindVertexArray(0);

        if (!data.fragmentVertices.empty())
        {
            m_gl->glGenVertexArrays(1, &m_particleTrailVao);
            m_gl->glGenBuffers(1, &m_particleTrailVbo);

            m_gl->glBindVertexArray(m_particleTrailVao);
            m_gl->glBindBuffer(GL_ARRAY_BUFFER, m_particleTrailVbo);
            m_gl->glBufferData(GL_ARRAY_BUFFER,
                               GLsizeiptr(data.fragmentVertices.size() * sizeof(float)),
                               data.fragmentVertices.data(), GL_STATIC_DRAW);
            m_gl->glEnableVertexAttribArray(0);
            m_gl->glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
            m_gl->glVertexAttribDivisor(0, 1);
            createMotionBuffer(m_trailMotionVbo, true);
            m_gl->glBindVertexArray(0);
            m_particleFragmentCount = GLsizei(data.trailCount * XmbParticles::fragmentSlots);
        }

        m_builtParticleCount = count;
        m_builtParticleBaseCount = count;
        m_builtParticleSimulation = m_particleSimulation;
        m_builtTrailDensity = trailDensity;
        m_particleFrameDirty = true;
    }

    GLuint updateSplineTexture()
    {
        const float t = float(m_waveTime);
        const float flow = t * 0.125f * float(m_waveSpeedMul);
        const bool linked = m_linkAcrossScreens && !m_multiscreenDebug;
        const bool gpu = m_splineBackend == 1 && m_splineGpu;
        if (!m_splineFrame)
            m_splineFrame = std::make_shared<XmbSpline::TextureFrame>();
        if (!m_splineFrame->matches(m_context.data(), flow, gpu)) {
            if (linked) {
                if (const GLuint texture = XmbSpline::reusableTexture(m_context.data(), flow, gpu))
                    return texture;
            }
            const bool renderedOnGpu = gpu && m_splineGpu->render(flow);
            if (!renderedOnGpu) {
                std::shared_ptr<const XmbSpline::Texture> shared;
                if (linked) {
                    shared = XmbSpline::sharedCpuTexture(flow);
                } else {
                    if (!m_localSplineData)
                        m_localSplineData = std::make_unique<XmbSpline::Texture>();
                    XmbSpline::generate(flow, m_localSplineData->data());
                }
                m_gl->glBindTexture(GL_TEXTURE_2D, m_splineTex);
                m_gl->glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
                m_gl->glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, kSplineTexW, kSplineTexH,
                                      GL_RED, GL_FLOAT, shared ? shared->data() : m_localSplineData->data());
            }
            *m_splineFrame = {m_context, m_splineTex, flow, renderedOnGpu, true};
        }
        if (linked)
            XmbSpline::recentTextures()[m_splineFrame->gpu] = m_splineFrame;
        else
            m_splineFrame->valid = false;
        return m_splineTex;
    }

    void ensureFogNoise()
    {
        if (m_fogNoise)
            return;

        constexpr int side = 64;
        std::vector<quint8> noise(side * side * side);
        QRandomGenerator rng(0x584D4246u);
        for (auto &value : noise)
            value = quint8(rng.generate() >> 24);
        m_gl->glGenTextures(1, &m_fogNoise);
        m_gl->glActiveTexture(GL_TEXTURE3);
        m_gl->glBindTexture(GL_TEXTURE_3D, m_fogNoise);
        m_gl->glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        m_gl->glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        m_gl->glTexImage3D(GL_TEXTURE_3D, 0, GL_R8, side, side, side,
                           0, GL_RED, GL_UNSIGNED_BYTE, noise.data());
        m_gl->glBindTexture(GL_TEXTURE_3D, 0);
        m_gl->glActiveTexture(GL_TEXTURE0);
    }

    bool renderNebula(const QSize &frameSize, const NebulaStreams &streams)
    {
        constexpr std::array detailScale{0.25, 0.34, 0.44};
        const int streamCount = int(streams.size());
        const double scale = detailScale[m_nebulaDetail] * std::min(1.0, std::sqrt(4.0 / streamCount));
        const QSize size = (frameSize * scale).expandedTo(QSize(1, 1));
        if (!m_fogBuffer || m_fogBuffer->size() != size) {
            QOpenGLFramebufferObjectFormat format;
            format.setInternalTextureFormat(GL_RGBA16F);
            m_fogBuffer = std::make_unique<QOpenGLFramebufferObject>(size, format);
            if (m_fogBuffer->isValid()) {
                m_gl->glActiveTexture(GL_TEXTURE0);
                m_gl->glBindTexture(GL_TEXTURE_2D, m_fogBuffer->texture());
                m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                m_gl->glBindTexture(GL_TEXTURE_2D, 0);
            }
        }
        if (!m_fogBuffer->bind()) {
            m_gl->glBindFramebuffer(GL_FRAMEBUFFER, framebufferObject()->handle());
            return false;
        }
        ensureFogNoise();
        m_gl->glViewport(0, 0, size.width(), size.height());
        m_gl->glDisable(GL_BLEND);
        m_nebulaProgram.bind();
        m_nebulaProgram.setUniformValue("uGasTime", float(m_waveTime));
        m_nebulaProgram.setUniformValue("uCriticalSweep", m_particleFrameReady ? m_particleFrame.sweep : QVector4D{});
        std::array<QVector4D, XmbNebula::maxStreams> shape;
        std::array<QVector3D, XmbNebula::maxStreams> primary, secondary;
        std::array<QVector2D, XmbNebula::maxStreams> motion;
        for (int i = 0; i < streamCount; ++i) {
            const auto &[p, phase] = streams[i];
            shape[i] = QVector4D(p.depth, p.offset, p.spread, p.intensity / std::sqrt(p.depth * p.spread));
            primary[i] = XmbPaletteColor::toVector3D(p.primary);
            secondary[i] = XmbPaletteColor::toVector3D(p.secondary);
            motion[i] = QVector2D(p.speed, phase);
        }
        m_nebulaProgram.setUniformValue("uStreamCount", streamCount);
        m_nebulaProgram.setUniformValueArray("uStreamShape", shape.data(), streamCount);
        m_nebulaProgram.setUniformValueArray("uStreamPrimary", primary.data(), streamCount);
        m_nebulaProgram.setUniformValueArray("uStreamSecondary", secondary.data(), streamCount);
        m_nebulaProgram.setUniformValueArray("uStreamMotion", motion.data(), streamCount);
        m_nebulaProgram.setUniformValue("uZoom", float(m_zoom));
        m_nebulaProgram.setUniformValue("uZoomOffset", m_zoomOffsetPx);
        m_nebulaProgram.setUniformValue("uViewportOriginPx", QVector2D(m_viewportOriginPx));
        m_nebulaProgram.setUniformValue("uViewportSizePx", QVector2D(m_viewportSizePx.width(), m_viewportSizePx.height()));
        m_nebulaProgram.setUniformValue("uVirtualSizePx", QVector2D(m_virtualSizePx.width(), m_virtualSizePx.height()));
        m_nebulaProgram.setUniformValue("uReferenceSizePx", QVector2D(m_referenceSizePx.width(), m_referenceSizePx.height()));
        m_nebulaProgram.setUniformValue("uPointer", QVector2D(m_pointer));
        m_nebulaProgram.setUniformValue("uFlow", m_flow);
        m_nebulaProgram.setUniformValue("uPointerStrength", float(m_pointerStrength));
        m_nebulaProgram.setUniformValue("uInteractionRadius", float(m_interactionRadius));
        m_nebulaProgram.setUniformValue("uFogDetail", m_nebulaDetail);
        m_nebulaProgram.setUniformValue("uFogNoise", 3);
        m_gl->glActiveTexture(GL_TEXTURE3);
        m_gl->glBindTexture(GL_TEXTURE_3D, m_fogNoise);
        m_gl->glBindVertexArray(m_bgVao);
        m_gl->glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        m_gl->glBindVertexArray(0);
        m_gl->glBindTexture(GL_TEXTURE_3D, 0);
        m_gl->glActiveTexture(GL_TEXTURE0);
        m_nebulaProgram.release();
        m_gl->glBindFramebuffer(GL_FRAMEBUFFER, framebufferObject()->handle());
        m_gl->glViewport(0, 0, frameSize.width(), frameSize.height());
        return true;
    }

    void renderBackground()
    {
        m_gl->glDisable(GL_BLEND);
        m_bgProgram.bind();
        m_gl->glBindVertexArray(m_bgVao);

        const float cr = 37.f / 255.f;
        const float cg = 89.f / 255.f;
        const float cb = 179.f / 255.f;
        const float b = float(m_brightness);
        m_bgProgram.setUniformValue("uColorStart", QVector3D(cr * 0.09f * b, cg * 0.09f * b, cb * 0.09f * 1.2f * b));
        m_bgProgram.setUniformValue("uColorEnd", QVector3D(cr * 0.62f * b, cg * 0.62f * b, cb * 0.62f * b));
        m_bgProgram.setUniformValue("uDir", QVector2D(0.f, 1.f));
        m_bgProgram.setUniformValue("uTMin", 0.f);
        m_bgProgram.setUniformValue("uTSpan", 1.f);
        m_bgProgram.setUniformValue("uViewportOriginPx", QVector2D(m_viewportOriginPx));
        m_bgProgram.setUniformValue("uViewportSizePx", QVector2D(m_viewportSizePx.width(), m_viewportSizePx.height()));
        m_bgProgram.setUniformValue("uVirtualSizePx", QVector2D(m_virtualSizePx.width(), m_virtualSizePx.height()));
        m_bgProgram.setUniformValue("uReferenceSizePx", QVector2D(m_referenceSizePx.width(), m_referenceSizePx.height()));
        m_bgProgram.setUniformValue("uMultiscreenDebug", m_multiscreenDebug ? 1.f : 0.f);
        m_bgProgram.setUniformValue("uNebulaFog", m_fogActive);
        if (m_fogActive) {
            m_gl->glActiveTexture(GL_TEXTURE0);
            m_gl->glBindTexture(GL_TEXTURE_2D, m_fogBuffer->texture());
            m_bgProgram.setUniformValue("uFogVolume", 0);
            m_bgProgram.setUniformValue("uFogZoom", float(m_zoom));
            m_bgProgram.setUniformValue("uFogZoomOffset", m_zoomOffsetPx);
            m_bgProgram.setUniformValue("uLightning", XmbPaletteColor::toVector3D(m_nebulaLightningColor));
            m_bgProgram.setUniformValue("uStreamStrike", m_streamStrike);
            m_bgProgram.setUniformValue("uStrikeOrigin", m_nebulaStrikeOrigin);
        }
        m_gl->glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        if (m_fogActive)
            m_gl->glBindTexture(GL_TEXTURE_2D, 0);
        m_gl->glBindVertexArray(0);
        m_bgProgram.release();
    }

    void setCommonWaveUniforms()
    {
        m_waveProgram.setUniformValue("flowSpeed", 0.125f * float(m_waveSpeedMul));
        m_waveProgram.setUniformValue("tension", 0.12f);
        m_waveProgram.setUniformValue("damping", 0.0001f);
        m_waveProgram.setUniformValue("uSplineLength", 0.306001f);
        m_waveProgram.setUniformValue("spacing", 407.658f);
        m_waveProgram.setUniformValue("perturbation", 0.0998587f);
        m_waveProgram.setUniformValue("perturbationScale", 0.07f);
        m_waveProgram.setUniformValue("timeStep", 1.0f);
        m_waveProgram.setUniformValue("waveCosAmp", 0.11f);
        m_waveProgram.setUniformValue("waveBias", -0.1f);
        m_waveProgram.setUniformValue("waveHeightScale", m_renderStyle == 1 ? 1.05f : 0.68f);
        m_waveProgram.setUniformValue("waveSoftClip", 0.22f);
        m_waveProgram.setUniformValue("ffdScale1", QVector3D(5.67726f, 1.00077f, 1.f));
        m_waveProgram.setUniformValue("ffdScale2", QVector3D(2.82755f, 1.27579f, 2.88782f));
        m_waveProgram.setUniformValue("ffdOffset", QVector3D(0.f, -0.469999f, 0.f));
        m_waveProgram.setUniformValue("ffdYAmp", m_renderStyle == 1 ? 0.13f : 0.075f);
        m_waveProgram.setUniformValue("ffdZAmp", m_renderStyle == 1 ? 0.14f : 0.078f);
        m_waveProgram.setUniformValue("zDetailScale", 0.095f);
        m_waveProgram.setUniformValue("brightness", 1.0f);
        m_waveProgram.setUniformValue("fresnelPower", 4.0f);
        m_waveProgram.setUniformValue("fresnelScale", m_renderStyle == 1 ? 0.72f : 0.5f);
        m_waveProgram.setUniformValue("uWaveColorPalette", m_waveColorPalette);
        m_waveProgram.setUniformValue("uWaveGroupColors", m_waveGroupColors && m_waveColorPalette != 0);
        m_waveProgram.setUniformValue("uFlowColorGradient", float(m_flowColorGradient));
        m_waveProgram.setUniformValue("uFlowColorSaturation", float(m_flowColorSaturation));
        m_waveProgram.setUniformValue("uFlowColorBrightness", float(m_flowColorBrightness));
        m_waveProgram.setUniformValue("uFlowColorAnimation", m_flowColorAnimation);
        m_waveProgram.setUniformValue("uFlowColorAnimationTime", float(m_waveTime));
        m_waveProgram.setUniformValue("uFlowUpperColor", XmbPaletteColor::toVector3D(m_flowUpperColor));
        m_waveProgram.setUniformValue("uFlowCenterColor", XmbPaletteColor::toVector3D(m_flowCenterColor));
        m_waveProgram.setUniformValue("uFlowLowerColor", XmbPaletteColor::toVector3D(m_flowLowerColor));
        m_waveProgram.setUniformValue("uPointer", QVector2D(float(m_pointer.x()), float(m_pointer.y())));
        m_waveProgram.setUniformValue("uFlow", m_flow);
        m_waveProgram.setUniformValue("uViewport", QVector2D(float(m_viewportLogical.width()), float(m_viewportLogical.height())));
        m_waveProgram.setUniformValue("uPointerStrength", float(m_pointerStrength));
        m_waveProgram.setUniformValue("uInteractionCenter", m_interactionCenter);
        m_waveProgram.setUniformValue("uInteractionRadius", float(m_interactionRadius));
        m_waveProgram.setUniformValue("uInteractionSign", interactionSign());
        m_waveProgram.setUniformValue("uRenderStyle", m_renderStyle);
        const auto domain = XmbMesh::sourceDomain();
        m_waveProgram.setUniformValue("uHorizontalDomain", QVector2D(float(domain.left), float(domain.right)));
        m_waveProgram.setUniformValue("uZoom", float(m_zoom));
        m_waveProgram.setUniformValue("uZoomOffsetPx", m_zoomOffsetPx);
        m_waveProgram.setUniformValue("uViewportOriginPx", QVector2D(m_viewportOriginPx));
        m_waveProgram.setUniformValue("uViewportSizePx", QVector2D(m_viewportSizePx.width(), m_viewportSizePx.height()));
        m_waveProgram.setUniformValue("uVirtualSizePx", QVector2D(m_virtualSizePx.width(), m_virtualSizePx.height()));
        m_waveProgram.setUniformValue("uReferenceSizePx", QVector2D(m_referenceSizePx.width(), m_referenceSizePx.height()));
        m_waveProgram.setUniformValue("uSplineTex", 0);
        m_waveProgram.setUniformValue("uStreamStrike", m_streamStrike);
    }

    void bindHashTextures()
    {
        m_gl->glActiveTexture(GL_TEXTURE2);
        if (m_hashAtlas) {
            m_gl->glBindTexture(GL_TEXTURE_2D_ARRAY, m_hashAtlas);
            m_gl->glActiveTexture(GL_TEXTURE3);
            m_gl->glBindTexture(GL_TEXTURE_2D, m_hashValues);
            return;
        }

        const auto atlas = makeHashGlyphAtlas();
        m_gl->glGenTextures(1, &m_hashAtlas);
        m_gl->glBindTexture(GL_TEXTURE_2D_ARRAY, m_hashAtlas);
        m_gl->glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        m_gl->glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        m_gl->glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        m_gl->glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        m_gl->glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_R8, kHashGlyphSize, kHashGlyphSize,
                           kFlowGlyphCount, 0, GL_RED, GL_UNSIGNED_BYTE, atlas.constBits());

        const auto values = makeHashValues();
        m_gl->glActiveTexture(GL_TEXTURE3);
        m_gl->glGenTextures(1, &m_hashValues);
        m_gl->glBindTexture(GL_TEXTURE_2D, m_hashValues);
        m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        m_gl->glTexImage2D(GL_TEXTURE_2D, 0, GL_R8UI, kHashDigits, kHashValueCount,
                           0, GL_RED_INTEGER, GL_UNSIGNED_BYTE, values.data());
    }

    void releaseEntropy()
    {
        if (m_entropyTex)
            m_gl->glDeleteTextures(1, &m_entropyTex);
        if (m_stripVao)
            m_gl->glDeleteVertexArrays(1, &m_stripVao);
        m_entropyTex = m_stripVao = 0;
        m_entropyRows = 0;
    }

    int bindEntropy()
    {
        static_assert(sizeof(XmbEntropy::Point) == 4 * sizeof(float));
        const auto &field = m_particleFrame.entropy;
        if (!m_particleFrameReady || m_multiscreenDebug || field.points.empty()
            || field.strands < 1 || field.strands > 128 || field.lanes < 1 || field.lanes > XmbEntropy::maxLanes
            || field.points.size() != size_t(field.strands * field.lanes * XmbEntropy::columns)) {
            releaseEntropy();
            return 0;
        }
        const int rows = field.strands * field.lanes;
        m_gl->glActiveTexture(GL_TEXTURE4);
        if (!m_entropyTex) {
            m_gl->glGenTextures(1, &m_entropyTex);
            m_gl->glBindTexture(GL_TEXTURE_2D, m_entropyTex);
            m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            m_gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            // No enabled attributes: procedural strips must not fetch past the grid VBO.
            m_gl->glGenVertexArrays(1, &m_stripVao);
        } else {
            m_gl->glBindTexture(GL_TEXTURE_2D, m_entropyTex);
        }
        if (rows != m_entropyRows) {
            m_gl->glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, XmbEntropy::columns, rows, 0,
                               GL_RGBA, GL_FLOAT, field.points.data());
            m_entropyRows = rows;
        } else {
            m_gl->glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, XmbEntropy::columns, rows,
                                  GL_RGBA, GL_FLOAT, field.points.data());
        }
        return field.strands;
    }

    void renderWave(bool hashFlows, GLuint splineTexture)
    {
        m_gl->glEnable(GL_BLEND);
        // Blend ribbons over the opaque background without reducing its alpha.
        m_gl->glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        m_waveProgram.bind();
        const int strands = bindEntropy();
        m_waveProgram.setUniformValue("uEntropyField", 4);
        m_waveProgram.setUniformValue("uEntropyStrands", strands);
        m_waveProgram.setUniformValue("uStripSegments", 0);
        const bool hasParticleReaction = m_particleSimulation == 1 && !m_multiscreenDebug
            && !m_particleFrame.sprites.empty();
        const auto &wake = m_particleFrame.wake;
        const float maxWake = hasParticleReaction ? std::abs(*std::max_element(wake.begin(), wake.end(),
            [](float a, float b) { return std::abs(a) < std::abs(b); })) : 0.0f;
        const bool hasWake = maxWake > 0.0f;
        const float calm = hasParticleReaction ? m_particleFrame.calm : 0.0f;
        m_waveProgram.setUniformValue("uRibbonWakeEnabled", hasWake);
        m_waveProgram.setUniformValue("uReactionCalm", calm);
        m_waveProgram.setUniformValue("uRibbonWake", 1);
        if (hasWake) {
            m_gl->glActiveTexture(GL_TEXTURE1);
            m_gl->glBindTexture(GL_TEXTURE_2D, m_ribbonWakeTex);
            m_gl->glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, XmbRibbon::columns, XmbRibbon::maxLanes,
                                  GL_RED, GL_FLOAT, wake.data());
        }
        m_waveProgram.setUniformValue("uHashFlows", hashFlows);
        m_waveProgram.setUniformValue("uAsciiMode", m_asciiMode);
        m_waveProgram.setUniformValue("uHashAtlas", 2);
        m_waveProgram.setUniformValue("uHashValues", 3);
        int hashColumnCount = 0;
        if (hashFlows) {
            bindHashTextures();
            const auto travel = std::fmod(m_waveTime * m_waveSpeedMul * 18.0,
                                          kHashGlyphSpacing * kHashDigits * kHashValueCount);
            const auto visible = visibleWaveWindow();
            const auto domain = XmbMesh::sourceDomain();
            const auto left = std::max(visible.left, domain.left * m_virtualSizePx.width());
            const auto right = std::min(visible.right, domain.right * m_virtualSizePx.width());
            const int first = int(std::floor((left - travel) / kHashGlyphSpacing)) - 1;
            const int last = int(std::ceil((right - travel) / kHashGlyphSpacing));
            hashColumnCount = std::max(0, last - first + 1);
            m_waveProgram.setUniformValue("uHashFirstColumn", first);
            m_waveProgram.setUniformValue("uHashColumnCount", hashColumnCount);
            m_waveProgram.setUniformValue("uHashStrands", kHashStrands);
            m_waveProgram.setUniformValue("uHashSpacing", float(kHashGlyphSpacing));
            m_waveProgram.setUniformValue("uHashTravel", float(travel));
            // Transparent gaps in glyphs let the deeper strands show through.
            m_gl->glEnable(GL_DEPTH_TEST);
            m_gl->glDepthFunc(GL_LESS);
            m_gl->glDepthMask(GL_TRUE);
            constexpr GLfloat clearDepth = 1.0f;
            m_gl->glClearBufferfv(GL_DEPTH, 0, &clearDepth);
        }
        m_gl->glActiveTexture(GL_TEXTURE0);
        m_gl->glBindTexture(GL_TEXTURE_2D, splineTexture);
        m_waveProgram.setUniformValue("uSplineTex", 0);
        setCommonWaveUniforms();
        m_gl->glBindVertexArray(hashFlows ? m_bgVao : m_grid.vao);

        const auto counts = flowCounts();
        const XmbMesh::WaveRowView rowView{m_zoom, m_zoomOffsetPx.y(), m_viewportOriginPx.y(),
            m_viewportSizePx.height(), m_virtualSizePx.height(), m_referenceSizePx.height(),
            m_referenceSizePx.width(), m_interactionRadius, m_pointerStrength, m_flow.y(), m_renderStyle == 1};
        const int stripStride = XmbMesh::gridStripStride(m_grid.lastColumn - m_grid.firstColumn + 1);
        constexpr std::array baseOpacity{0.68f, 0.74f, 0.64f};
        int row = 0;
        for (int group = 0; group < int(counts.size()); ++group) {
            for (int i = 0; i < counts[group]; ++i, ++row) {
                const auto lane = XmbRibbon::lane(group, i, counts[group], m_flowGroupOffset, m_flowSpacing);
                if (strands && row == m_particleFrame.entropy.lanes)
                    m_waveProgram.setUniformValue("uEntropyStrands", 0);
                // Detached strands can extend beyond the intact sheet's bounds.
                const bool detached = strands && row < m_particleFrame.entropy.lanes;
                if (!hashFlows && m_grid.indexCount == 0)
                    continue;
                XmbMesh::WaveStripRange strips;
                if (!hashFlows && !detached) {
                    const bool strike = m_streamStrike.z() >= 0.0f && row == int(m_streamStrike.w());
                    strips = XmbMesh::visibleWaveStrips(m_grid.resolutionY, rowView, lane.offset,
                                                        lane.variant, calm, maxWake, strike);
                    if (strips.count == 0)
                        continue;
                }
                m_waveProgram.setUniformValue("uRibbonLane", row);
                m_waveProgram.setUniformValue("uWaveGroup", group);
                m_waveProgram.setUniformValue("uTime", float(m_waveTime + lane.phase));
                m_waveProgram.setUniformValue("uWaveVariant", lane.variant);
                m_waveProgram.setUniformValue("uWaveYOffset", lane.offset);
                m_waveProgram.setUniformValue("opacity", baseOpacity[group] * std::pow(0.84f, float(i)));
                if (hashFlows) {
                    m_waveProgram.setUniformValue("uHashLane", group * 4 + i);
                    m_gl->glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, hashColumnCount * kHashStrands);
                } else if (detached) {
                    const int segments = m_grid.lastColumn - m_grid.firstColumn;
                    const int bands = std::max(strands, m_grid.resolutionY - 1);
                    m_gl->glBindVertexArray(m_stripVao);
                    m_waveProgram.setUniformValue("uStripBands", bands);
                    m_waveProgram.setUniformValue("uStripSegments", m_grid.resolutionX - 1);
                    m_gl->glDrawArraysInstanced(GL_TRIANGLE_STRIP, 2 * m_grid.firstColumn, 2 * (segments + 1), bands);
                    m_waveProgram.setUniformValue("uStripSegments", 0);
                    m_gl->glBindVertexArray(m_grid.vao);
                } else {
                    const auto byteOffset = std::size_t(strips.first * stripStride) * sizeof(quint32);
                    m_gl->glDrawElements(GL_TRIANGLE_STRIP, strips.count * stripStride - 2,
                                         GL_UNSIGNED_INT, reinterpret_cast<const void *>(byteOffset));
                }
            }
        }

        m_gl->glBindVertexArray(0);
        m_waveProgram.release();
        if (strands) {
            m_gl->glActiveTexture(GL_TEXTURE4);
            m_gl->glBindTexture(GL_TEXTURE_2D, 0);
            m_gl->glActiveTexture(GL_TEXTURE0);
        }
        if (hashFlows) {
            m_gl->glDisable(GL_DEPTH_TEST);
            m_gl->glActiveTexture(GL_TEXTURE3);
            m_gl->glBindTexture(GL_TEXTURE_2D, 0);
            m_gl->glActiveTexture(GL_TEXTURE2);
            m_gl->glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
            m_gl->glActiveTexture(GL_TEXTURE0);
        }
        if (hasWake) {
            m_gl->glActiveTexture(GL_TEXTURE1);
            m_gl->glBindTexture(GL_TEXTURE_2D, 0);
            m_gl->glActiveTexture(GL_TEXTURE0);
        }
    }

    struct ParticleGpuQuerySlot
    {
        GLuint sprite = 0;
        GLuint trail = 0;
        bool spritePending = false;
        bool trailPending = false;
    };

    int acquireParticleGpuQuerySlot()
    {
        for (int attempt = 0; attempt < int(m_particleGpuQueries.size()); ++attempt)
        {
            const int index = (m_particleGpuQueryCursor + attempt)
                % int(m_particleGpuQueries.size());
            const auto &slot = m_particleGpuQueries[std::size_t(index)];
            if (!slot.spritePending && !slot.trailPending)
            {
                m_particleGpuQueryCursor = (index + 1) % int(m_particleGpuQueries.size());
                return index;
            }
        }
        return -1;
    }

    void pollParticleGpuQueries()
    {
        if (!m_particleGpuTimersEnabled)
            return;

        for (auto &slot : m_particleGpuQueries)
        {
            if (slot.spritePending)
            {
                GLuint available = GL_FALSE;
                m_gl->glGetQueryObjectuiv(slot.sprite, GL_QUERY_RESULT_AVAILABLE, &available);
                if (available == GL_TRUE)
                {
                    GLuint64 elapsedNs = 0;
                    m_gl->glGetQueryObjectui64v(slot.sprite, GL_QUERY_RESULT, &elapsedNs);
                    m_particleSpriteGpuNs += elapsedNs;
                    ++m_particleSpriteGpuSamples;
                    slot.spritePending = false;
                }
            }
            if (slot.trailPending)
            {
                GLuint available = GL_FALSE;
                m_gl->glGetQueryObjectuiv(slot.trail, GL_QUERY_RESULT_AVAILABLE, &available);
                if (available == GL_TRUE)
                {
                    GLuint64 elapsedNs = 0;
                    m_gl->glGetQueryObjectui64v(slot.trail, GL_QUERY_RESULT, &elapsedNs);
                    m_particleTrailGpuNs += elapsedNs;
                    ++m_particleTrailGpuSamples;
                    slot.trailPending = false;
                }
            }
        }

        if (m_particleGpuDiagnosticClock.elapsed() >= 1000)
        {
            const double spriteMs = m_particleSpriteGpuSamples
                ? double(m_particleSpriteGpuNs) / double(m_particleSpriteGpuSamples) / 1.0e6 : 0.0;
            const double trailMs = m_particleTrailGpuSamples
                ? double(m_particleTrailGpuNs) / double(m_particleTrailGpuSamples) / 1.0e6 : 0.0;
            qInfo().nospace() << "XMB particle GPU avg ms/output: sprites=" << spriteMs
                              << " (" << m_particleSpriteGpuSamples << " samples), trails="
                              << trailMs << " (" << m_particleTrailGpuSamples << " samples)";
            m_particleSpriteGpuNs = m_particleTrailGpuNs = 0;
            m_particleSpriteGpuSamples = m_particleTrailGpuSamples = 0;
            m_particleGpuDiagnosticClock.restart();
        }
    }

    void renderParticles()
    {
        const auto frameMode = XmbParticles::frameRenderMode(
            m_particleSimulation == 1, m_particleFrameReady, m_particleFrame,
            std::size_t(m_builtParticleCount), std::size_t(m_particleFragmentCount));
        const bool volumetricFrame = frameMode == XmbParticles::FrameRenderMode::Volumetric;
        if (volumetricFrame && m_particleFrameDirty) {
            const auto upload = [this](GLuint buffer, const auto &vertices) {
                m_gl->glBindBuffer(GL_ARRAY_BUFFER, buffer);
                m_gl->glBufferData(GL_ARRAY_BUFFER,
                    GLsizeiptr(vertices.size() * sizeof(XmbParticles::MotionVertex)), vertices.data(), GL_STREAM_DRAW);
            };
            upload(m_particleMotionVbo, m_particleFrame.sprites);
            if (m_trailMotionVbo)
                upload(m_trailMotionVbo, m_particleFrame.fragments);
            m_gl->glBindBuffer(GL_ARRAY_BUFFER, 0);
            m_particleFrameDirty = false;
        }
        m_gl->glEnable(GL_BLEND);
        m_gl->glBlendFunc(GL_ONE, GL_ONE);
        m_particleProgram.bind();
        const float aspect = float(m_viewportLogical.width() / std::max<qreal>(1.0, m_viewportLogical.height()));
        const float ratio = std::max(1.f, std::min(aspect, 2.f)) * 0.375f;
        m_particleProgram.setUniformValue("uTime", float(m_particleTime));
        m_particleProgram.setUniformValue("flowSpeed", 0.16f * float(m_particleSpeedMul));
        m_particleProgram.setUniformValue("ratio", ratio);
        m_particleProgram.setUniformValue("ptSizeBase", 2.8f);
        m_particleProgram.setUniformValue("ptSizeVar", 1.7f);
        m_particleProgram.setUniformValue("particleOpacity", 0.88f);
        m_particleProgram.setUniformValue("uPointer", QVector2D(float(m_pointer.x()), float(m_pointer.y())));
        m_particleProgram.setUniformValue("uFlow", m_flow);
        m_particleProgram.setUniformValue("uViewport", QVector2D(float(m_viewportLogical.width()), float(m_viewportLogical.height())));
        m_particleProgram.setUniformValue("uPointerStrength", float(m_pointerStrength));
        m_particleProgram.setUniformValue("uInteractionCenter", m_interactionCenter);
        m_particleProgram.setUniformValue("uInteractionRadius", float(m_interactionRadius));
        m_particleProgram.setUniformValue("uInteractionSign", interactionSign());
        m_particleProgram.setUniformValue("uRenderStyle", m_renderStyle);
        m_particleProgram.setUniformValue("uParticleStyle", m_particleStyle);
        m_particleProgram.setUniformValue("uParticleSizes",
            QVector3D(float(m_particleSize), float(m_particleSecondSize), float(m_particleThirdSize)));
        m_particleProgram.setUniformValue("uParticleSizeBuckets", m_particleMixedSizes ? m_particleSizeCount : 1);
        m_particleProgram.setUniformValue("uParticleSimulation", volumetricFrame ? 1 : 0);
        const int effectiveParticlePalette = m_linkFlowParticleColors
            ? flowParticlePalette(m_waveColorPalette) : m_particleColorStyle;
        m_particleProgram.setUniformValue("uParticleColorStyle", effectiveParticlePalette);
        QVector3D particleCoreColor = XmbPaletteColor::toVector3D(m_particleCoreColor);
        QVector3D particleTrailColor = XmbPaletteColor::toVector3D(m_particleTrailColor);
        if (m_linkFlowParticleColors && m_waveColorPalette == 5) {
            particleCoreColor = XmbPaletteColor::toVector3D(m_flowCenterColor);
            particleTrailColor = XmbPaletteColor::toVector3D(m_flowLowerColor);
        }
        m_particleProgram.setUniformValue("uParticleCoreColor", particleCoreColor);
        m_particleProgram.setUniformValue("uParticleTrailColor", particleTrailColor);
        m_particleProgram.setUniformValue("uWaveColorPalette", m_waveColorPalette);
        m_particleProgram.setUniformValue("uWaveGroupColors", m_waveGroupColors);
        m_particleProgram.setUniformValue("uLinkFlowParticleColors", m_linkFlowParticleColors);
        m_particleProgram.setUniformValue("uFlowColorSaturation", float(m_flowColorSaturation));
        m_particleProgram.setUniformValue("uFlowColorBrightness", float(m_flowColorBrightness));
        m_particleProgram.setUniformValue("uFlowColorAnimation", m_flowColorAnimation);
        m_particleProgram.setUniformValue("uFlowColorAnimationTime", float(m_waveTime));
        m_particleProgram.setUniformValue("uFlowUpperColor", XmbPaletteColor::toVector3D(m_flowUpperColor));
        m_particleProgram.setUniformValue("uFlowCenterColor", XmbPaletteColor::toVector3D(m_flowCenterColor));
        m_particleProgram.setUniformValue("uFlowLowerColor", XmbPaletteColor::toVector3D(m_flowLowerColor));
        m_particleProgram.setUniformValue("uTrailIntensity", float(m_trailIntensity));

        m_particleProgram.setUniformValue("uTrailPass", 0);
        // The particle field shares the expanded global source domain with the
        // waves. At zoom-out, [0, 1] would shrink particle coverage to a centered
        // band; the framebuffer clips the shared domain to each physical output.
        const auto domain = XmbMesh::sourceDomain();
        m_particleProgram.setUniformValue("uHorizontalDomain", QVector2D(float(domain.left), float(domain.right)));
        m_particleProgram.setUniformValue("uZoom", float(m_zoom));
        m_particleProgram.setUniformValue("uZoomOffsetPx", m_zoomOffsetPx);
        const auto counts = flowCounts();
        const int center = counts[0] + counts[1] + counts[2] == 0 ? 1 : counts[1];
        m_particleProgram.setUniformValue("uUpperCount", counts[0]);
        m_particleProgram.setUniformValue("uCenterCount", center);
        m_particleProgram.setUniformValue("uLowerCount", counts[2]);
        m_particleProgram.setUniformValue("uFlowGroupOffset", m_flowGroupOffset);
        m_particleProgram.setUniformValue("uFlowSpacing", m_flowSpacing);
        m_particleProgram.setUniformValue("uViewportOriginPx", QVector2D(m_viewportOriginPx));
        m_particleProgram.setUniformValue("uViewportSizePx", QVector2D(m_viewportSizePx.width(), m_viewportSizePx.height()));
        const auto framebufferSize = framebufferObject()->size();
        m_particleProgram.setUniformValue("uFramebufferSizePx", QVector2D(framebufferSize.width(), framebufferSize.height()));
        m_particleProgram.setUniformValue("uVirtualSizePx", QVector2D(m_virtualSizePx.width(), m_virtualSizePx.height()));
        m_particleProgram.setUniformValue("uReferenceSizePx", QVector2D(m_referenceSizePx.width(), m_referenceSizePx.height()));

        if (m_particleGpuTimersEnabled)
            pollParticleGpuQueries();
        const int queryIndex = m_particleGpuTimersEnabled ? acquireParticleGpuQuerySlot() : -1;
        auto *querySlot = queryIndex >= 0
            ? &m_particleGpuQueries[std::size_t(queryIndex)] : nullptr;
        const bool enablePointSize = !m_gl->glIsEnabled(GL_PROGRAM_POINT_SIZE);
        if (enablePointSize)
            m_gl->glEnable(GL_PROGRAM_POINT_SIZE);
        if (querySlot)
            m_gl->glBeginQuery(GL_TIME_ELAPSED, querySlot->sprite);
        m_gl->glBindVertexArray(m_particleVao);
        m_gl->glDrawArrays(GL_POINTS, 0, m_builtParticleCount);
        if (querySlot)
        {
            m_gl->glEndQuery(GL_TIME_ELAPSED);
            querySlot->spritePending = true;
        }

        if (volumetricFrame && m_particleFragmentCount > 0)
        {
            m_particleProgram.setUniformValue("uTrailPass", 1);

            if (querySlot)
                m_gl->glBeginQuery(GL_TIME_ELAPSED, querySlot->trail);
            m_gl->glBindVertexArray(m_particleTrailVao);
            m_gl->glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, m_particleFragmentCount);
            if (querySlot)
            {
                m_gl->glEndQuery(GL_TIME_ELAPSED);
                querySlot->trailPending = true;
            }
        }
        if (enablePointSize)
            m_gl->glDisable(GL_PROGRAM_POINT_SIZE);
        m_gl->glBindVertexArray(0);
        m_particleProgram.release();
        if (m_particleGpuTimersEnabled)
            pollParticleGpuQueries();
    }

private:
    NebulaStreams nebulaStreams() const
    {
        if (!m_nebulaFlowEnabled || m_multiscreenDebug)
            return {};

        const std::array counts{m_nebulaUpperFlowCount, m_nebulaCenterFlowCount, m_nebulaLowerFlowCount};
        const XmbNebula::Profile centerProfile{m_nebulaIntensity, m_nebulaSpread, m_nebulaDepth,
            m_nebulaOffset, m_nebulaSpeed, m_nebulaPrimaryColor, m_nebulaSecondaryColor};
        NebulaStreams streams;
        for (int group = 0; group < XmbNebula::groupCount; ++group) {
            for (int index = 0; index < counts[group]; ++index) {
                const int slot = group * XmbNebula::streamsPerGroup + index;
                auto profile = slot == XmbNebula::mainProfileSlot ? centerProfile
                    : m_nebulaExtras[XmbNebula::extraProfileIndex(slot)];
                if (profile.intensity <= 0.0)
                    continue;
                profile.offset += (group - 1) * m_nebulaGroupOffset
                    + (index - (counts[group] - 1) * 0.5) * m_nebulaFlowSpacing;
                // Stable phase when counts or profiles in other groups change.
                streams.append({std::move(profile), (group - 1) * 2.10f + index * 1.17f});
            }
        }
        return streams;
    }

    QVector4D streamStrike(const NebulaStreams &streams,
                           bool enabled, QVector2D &origin) const
    {
        const QVector4D inactive(0.0f, 0.0f, -1.0f, -1.0f);
        const double elapsed = m_waveTime - 0.85;
        if (!enabled || m_nebulaLightningRate <= 0.0 || elapsed < 0.0)
            return inactive;

        const double interval = 5.1 / m_nebulaLightningRate;
        const float age = float(std::fmod(elapsed, interval));
        if (age > 1.55f)
            return inactive;

        const int cycle = 1 + int(std::floor(elapsed / interval));
        const auto &profile = streams[cycle % streams.size()].profile;
        const float sequence = float(std::fmod(0.37 + cycle * 0.61803398875, 1.0));
        const float sourceU = 0.15f + 0.70f * sequence;
        const float x = float(m_virtualSizePx.width()) * sourceU;
        const float hitTime = float(m_waveTime) - age;
        const float scale = float(m_referenceSizePx.height());
        const float centerX = m_virtualSizePx.width() * 0.5f;
        const float centerY = m_virtualSizePx.height() * 0.5f;

        // Start on the chosen stream's actual centerline at the time of the flash.
        const float along = (x - centerX) / scale;
        const float gasY = 0.086f * std::sin(along * 2.67f + hitTime * 0.26f)
            + 0.032f * std::sin(along * 5.54f - hitTime * 0.13f) - float(profile.offset);
        const float gasZ = 0.160f * std::cos(along * 2.43f + hitTime * 0.17f)
            + 0.060f * std::sin(along * 4.85f - hitTime * 0.16f);
        const float zoomBlend = std::clamp(float((m_zoom - 1.0) / 2.5), 0.0f, 1.0f);
        const float camera = 0.60f + 0.15f * zoomBlend * zoomBlend * (3.0f - 2.0f * zoomBlend);
        const float perspective = 1.0f / (1.0f + camera * gasZ);
        origin = QVector2D(centerX + (x - centerX) * perspective, centerY - gasY * scale * perspective);

        // Hit the first eligible ribbon underneath the origin, or discharge
        // downwards into empty space when no ribbon crosses the column.
        QVector4D impact(origin.x() - scale * 0.065f, origin.y() + scale * 0.46f, age, -1.0f);
        if (!m_mainFlowEnabled)
            return impact;

        const auto counts = flowCounts();
        const bool mirrored = m_renderStyle == 1;
        const float strikeX = origin.x() - scale * 0.065f;
        const float strikeU = strikeX / float(m_virtualSizePx.width());
        const float waveX = strikeX * 2.0f / float(m_referenceSizePx.width()) - 1.0f;
        int row = 0;
        for (int group = 0; group < int(counts.size()); ++group) {
            for (int i = 0; i < counts[group]; ++i, ++row) {
                const auto lane = XmbRibbon::lane(group, i, counts[group], m_flowGroupOffset, m_flowSpacing);
                const float depth = XmbRibbon::centerDepth(strikeU, hitTime, float(m_waveSpeedMul), mirrored, lane);
                const float height = XmbRibbon::centerline(strikeU, waveX, hitTime, float(m_waveSpeedMul), mirrored, lane);
                const float projection = XmbRibbon::waveDepthScale(depth);
                const float y = centerY + (mirrored ? 1.0f : -1.0f) * height * scale * 0.5f / projection;
                if (y > origin.y() + 0.07f * scale && y < impact.y())
                    impact = QVector4D(centerX + (strikeX - centerX) / projection, y, age, float(row));
            }
        }
        return impact;
    }

    std::array<int, 3> flowCounts() const
    {
        return {std::clamp(m_upperFlowCount, 0, 4), std::clamp(m_centerFlowCount, 0, 4),
                std::clamp(m_lowerFlowCount, 0, 4)};
    }

    QVector2D interactionSign() const
    {
        const float sx = (m_interactionDirection == 1 || m_interactionDirection == 3) ? -1.f : 1.f;
        const float sy = (m_interactionDirection == 2 || m_interactionDirection == 3) ? -1.f : 1.f;
        return QVector2D(sx, sy);
    }

    QPointer<QOpenGLContext> m_context;
    QOpenGLFunctions_3_3_Core *m_gl = nullptr;
    bool m_initialized = false;
    QOpenGLShaderProgram m_bgProgram;
    QOpenGLShaderProgram m_nebulaProgram;
    std::unique_ptr<QOpenGLFramebufferObject> m_fogBuffer;
    bool m_fogActive = false;
    QVector4D m_streamStrike;
    QVector2D m_nebulaStrikeOrigin;
    QOpenGLShaderProgram m_waveProgram;
    QOpenGLShaderProgram m_particleProgram;

    GLuint m_bgVao = 0;
    GLuint m_bgVbo = 0;
    GLuint m_splineTex = 0;
    GLuint m_ribbonWakeTex = 0;
    GLuint m_entropyTex = 0;
    GLuint m_stripVao = 0;
    int m_entropyRows = 0;
    GLuint m_hashAtlas = 0;
    GLuint m_hashValues = 0;
    GpuGrid m_grid;
    std::unique_ptr<XmbSpline::Texture> m_localSplineData;
    std::shared_ptr<XmbSpline::TextureFrame> m_splineFrame;
    std::unique_ptr<XmbSpline::GpuGenerator> m_splineGpu;

    GLuint m_particleVao = 0;
    GLuint m_particleVbo = 0;
    GLuint m_fogNoise = 0;
    GLuint m_particleMotionVbo = 0;
    GLuint m_trailMotionVbo = 0;
    XmbParticles::Frame m_particleFrame;
    bool m_particleFrameReady = false;
    bool m_particleFrameDirty = false;
    GLuint m_particleTrailVao = 0;
    GLuint m_particleTrailVbo = 0;

    int m_builtParticleCount = 0;
    int m_builtParticleBaseCount = 0;
    int m_builtParticleSimulation = -1;
    double m_builtTrailDensity = -1.0;
    GLsizei m_particleFragmentCount = 0;
    std::array<ParticleGpuQuerySlot, 3> m_particleGpuQueries{};
    int m_particleGpuQueryCursor = 0;
    bool m_particleGpuTimersEnabled = false;
    QElapsedTimer m_particleGpuDiagnosticClock;
    quint64 m_particleSpriteGpuNs = 0;
    quint64 m_particleTrailGpuNs = 0;
    quint64 m_particleSpriteGpuSamples = 0;
    quint64 m_particleTrailGpuSamples = 0;

    int m_quality = 2;
    int m_meshResolution = 180;
    int m_particleCount = 12000;
    qreal m_waveTime = 0.0;
    bool m_linkAcrossScreens = false;
    qreal m_particleTime = 0.0;
    bool m_frozen = false;
    bool m_renderingPaused = false;
    qreal m_waveSpeedMul = 1.0;
    qreal m_particleSpeedMul = 1.0;
    QPointF m_pointer;
    QVector2D m_flow;
    qreal m_pointerStrength = 0.0;
    qreal m_interactionRadius = 1.0;
    QVector2D m_interactionCenter = QVector2D(0.f, 0.f);
    QSizeF m_viewportLogical = QSizeF(1.0, 1.0);
    qreal m_brightness = 1.0;
    qreal m_zoom = 1.0;
    QVector2D m_zoomOffsetPx;
    QPointF m_viewportOriginPx;
    QSizeF m_viewportSizePx = QSizeF(1.0, 1.0);
    QSizeF m_virtualSizePx = QSizeF(1.0, 1.0);
    QSizeF m_referenceSizePx = QSizeF(1.0, 1.0);
    bool m_multiscreenDebug = false;
    int m_upperFlowCount = 1;
    int m_centerFlowCount = 0;
    int m_lowerFlowCount = 1;
    int m_interactionDirection = 0;
    int m_renderStyle = 0;
    int m_asciiMode = 0;
    bool m_hashFlows = false;
    bool m_nebulaFlowEnabled = false;
    int m_nebulaUpperFlowCount = 1;
    int m_nebulaCenterFlowCount = 1;
    int m_nebulaLowerFlowCount = 1;
    qreal m_nebulaGroupOffset = 0.28;
    qreal m_nebulaFlowSpacing = 0.13;
    qreal m_nebulaSpeed = 1.0;
    QString m_nebulaExtraStreams;
    XmbNebula::ExtraProfiles m_nebulaExtras = XmbNebula::defaultExtraProfiles();
    bool m_mainFlowEnabled = true;
    bool m_particlesEnabled = true;
    qreal m_nebulaDepth = 1.0;
    qreal m_nebulaOffset = 0.0;
    int m_nebulaDetail = 1;
    QString m_nebulaPrimaryColor = QStringLiteral("#AD52FF");
    QString m_nebulaSecondaryColor = QStringLiteral("#FF694D");
    QString m_nebulaLightningColor = QStringLiteral("#D1E6FF");
    qreal m_nebulaLightningRate = 1.0;
    int m_splineBackend = 1;
    int m_particleStyle = 0;
    qreal m_particleSize = 0.0;
    bool m_particleMixedSizes = false;
    int m_particleSizeCount = 2;
    qreal m_particleSecondSize = 4.5;
    qreal m_particleThirdSize = 7.0;
    qreal m_nebulaIntensity = 0.38;
    qreal m_nebulaSpread = 0.85;
    int m_particleSimulation = 0;
    qreal m_trailIntensity = 1.0;
    qreal m_trailDensity = 1.0;
    qreal m_trailLength = 1.0;
    int m_particleColorStyle = 0;
    int m_waveColorPalette = 0;
    QString m_particleCoreColor = QStringLiteral("#FFFFFF");
    QString m_particleTrailColor = QStringLiteral("#FFFFFF");
    QString m_flowUpperColor = QStringLiteral("#FFFFFF");
    QString m_flowCenterColor = QStringLiteral("#FFFFFF");
    QString m_flowLowerColor = QStringLiteral("#FFFFFF");
    bool m_waveGroupColors = false;
    bool m_linkFlowParticleColors = false;
    qreal m_flowColorGradient = 0.0;
    qreal m_flowColorSaturation = 1.0;
    qreal m_flowColorBrightness = 1.0;
    bool m_flowColorAnimation = false;
    float m_flowGroupOffset = 1.28f;
    float m_flowSpacing = 0.68f;
};

XmbRendererItem::XmbRendererItem(QQuickItem *parent)
    : QQuickFramebufferObject(parent)
{
    setMirrorVertically(true);

    // Input-transparent by design. Plasma desktop icons/menus keep all events;
    // the renderer observes cursor state by polling Qt globally instead.
    setAcceptedMouseButtons(Qt::NoButton);
    setAcceptHoverEvents(false);
    setAcceptTouchEvents(false);
    if (QGuiApplication::instance())
    {
        QGuiApplication::instance()->installEventFilter(this);
    }
    m_frameTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_frameTimer, &QTimer::timeout, this, &XmbRendererItem::tick);
    EntropyControls::instance()->listen();
    connect(EntropyControls::instance(), &EntropyControls::requested, this,
            [this](const QString &command, quint64 serial, bool &accepted) {
                if (m_particleMotion && m_particleMotion->settings().entropy.enabled && !m_multiscreenDebug) {
                    m_particleMotion->entropyCommand(command, serial);
                    accepted = true;
                }
            });
    connect(this, &QQuickItem::visibleChanged, this, &XmbRendererItem::updateTimerInterval);
    connect(OutputVisibilityController::instance(), &OutputVisibilityController::outputFrozenChanged,
            this, [this](const QString &outputName, bool frozen) {
        QScreen *screen = window() ? window()->screen() : nullptr;
        if (screen && screen->name() == outputName)
            setFrozen(m_pauseWhenCovered && frozen);
    });
    connect(this, &QQuickItem::windowChanged, this, [this](QQuickWindow *newWindow) {
        QObject::disconnect(m_screenChangedConnection);
        if (newWindow)
            m_screenChangedConnection = connect(newWindow, &QQuickWindow::screenChanged,
                                                this, &XmbRendererItem::updateOutputVisibility);
        updateOutputVisibility();
    });
    m_clock.start();
    m_lastNs = m_clock.nsecsElapsed();
    updateTimerInterval();
}

XmbRendererItem::~XmbRendererItem()
{
    if (QGuiApplication::instance())
    {
        QGuiApplication::instance()->removeEventFilter(this);
    }
}

QQuickFramebufferObject::Renderer *XmbRendererItem::createRenderer() const
{
    return new XmbRenderer();
}

void XmbRendererItem::updateOutputVisibility()
{
    QScreen *screen = window() ? window()->screen() : nullptr;
    setFrozen(m_pauseWhenCovered && screen
        && OutputVisibilityController::instance()->isFrozen(screen->name()));
}

int XmbRendererItem::meshResolution() const
{
    return XmbQuality::resolution(m_quality);
}

void XmbRendererItem::updateTimerInterval()
{
    const int interval = std::max(1, int(std::round(1000.0 / double(std::clamp(m_targetFps, 15, 240)))));
    m_frameTimer.setInterval(interval);
    if (!m_frozen && !m_renderingPaused
        && (!m_pauseWhenHidden || isVisible()))
        m_frameTimer.start();
    else
        m_frameTimer.stop();
}

void XmbRendererItem::updateDesktopGeometry()
{
    m_particleReferenceScreen = nullptr;
    const qreal localWidth = std::max<qreal>(1.0, width());
    const qreal localHeight = std::max<qreal>(1.0, height());

    if (!m_linkAcrossScreens)
    {
        m_viewportOriginPx = QPointF();
        m_viewportSizePx = QSizeF(localWidth, localHeight);
        m_virtualSizePx = m_viewportSizePx;
        m_referenceSizePx = m_viewportSizePx;
        return;
    }

    QScreen *current = window() ? window()->screen() : nullptr;
    if (!current)
    {
        m_viewportOriginPx = QPointF();
        m_viewportSizePx = QSizeF(localWidth, localHeight);
        m_virtualSizePx = m_viewportSizePx;
        m_referenceSizePx = m_viewportSizePx;
        return;
    }

    // virtualSiblings() is the set of outputs that share one desktop
    // coordinate system. virtualGeometry() is their exact logical-pixel union.
    const QList<QScreen *> siblings = current->virtualSiblings();
    const QRect virtualRect = current->virtualGeometry();
    const QRect currentRect = current->geometry();

    if (siblings.isEmpty() || virtualRect.width() <= 0 || virtualRect.height() <= 0 || currentRect.width() <= 0 || currentRect.height() <= 0)
    {
        m_viewportOriginPx = QPointF();
        m_viewportSizePx = QSizeF(localWidth, localHeight);
        m_virtualSizePx = m_viewportSizePx;
        m_referenceSizePx = m_viewportSizePx;
        return;
    }

    // Normalize the compositor's possibly negative global origin to (0,0).
    // This is a complete 2D rectangle, so vertically offset outputs are also
    // crops of the same virtual surface rather than independent wallpapers.
    m_viewportOriginPx = QPointF(
        qreal(currentRect.x() - virtualRect.x()),
        qreal(currentRect.y() - virtualRect.y()));
    m_viewportSizePx = QSizeF(currentRect.size());
    m_virtualSizePx = QSizeF(virtualRect.size());

    // Preserve the spatial frequency in pixels instead of stretching one wave
    // to fill the combined desktop. The phase reference is selected entirely
    // from the active QScreen topology, with a tie-break for stacked outputs.
    QScreen *reference = current;
    const auto referenceOrder = [](QScreen *screen) {
        const QRect g = screen->geometry();
        return std::tuple(g.x(), g.width(), g.y(), g.height(), screen->name());
    };
    for (QScreen *screen : siblings)
    {
        if (screen && referenceOrder(screen) < referenceOrder(reference))
        {
            reference = screen;
        }
    }
    m_referenceSizePx = QSizeF(reference->geometry().size());
    m_particleReferenceScreen = reference;

    // Logical geometries are integer-valued in this topology. Rounding here
    // prevents sub-pixel noise from ever creating two slightly different seam
    // uniforms if the platform reports a floating conversion internally.
    m_viewportOriginPx = QPointF(
        std::round(m_viewportOriginPx.x()), std::round(m_viewportOriginPx.y()));
    m_viewportSizePx = QSizeF(
        std::round(m_viewportSizePx.width()), std::round(m_viewportSizePx.height()));
    m_virtualSizePx = QSizeF(
        std::round(m_virtualSizePx.width()), std::round(m_virtualSizePx.height()));
    m_referenceSizePx = QSizeF(
        std::max<qreal>(1.0, std::round(m_referenceSizePx.width())),
        std::max<qreal>(1.0, std::round(m_referenceSizePx.height())));

    static QHash<const XmbRendererItem *, QString> lastGeometry;
    const QString signature = QStringLiteral("%1|%2,%3|%4x%5|%6x%7|%8x%9")
                                  .arg(current->name())
                                  .arg(m_viewportOriginPx.x(), 0, 'f', 0)
                                  .arg(m_viewportOriginPx.y(), 0, 'f', 0)
                                  .arg(m_viewportSizePx.width(), 0, 'f', 0)
                                  .arg(m_viewportSizePx.height(), 0, 'f', 0)
                                  .arg(m_virtualSizePx.width(), 0, 'f', 0)
                                  .arg(m_virtualSizePx.height(), 0, 'f', 0)
                                  .arg(m_referenceSizePx.width(), 0, 'f', 0)
                                  .arg(m_referenceSizePx.height(), 0, 'f', 0);
    if (lastGeometry.value(this) != signature)
    {
        lastGeometry.insert(this, signature);
        qInfo().noquote()
            << "XMB multiscreen world:" << current->name()
            << "viewportOrigin=" << m_viewportOriginPx
            << "viewportSize=" << m_viewportSizePx
            << "virtualSize=" << m_virtualSizePx
            << "referenceSize=" << m_referenceSizePx;
    }
}

void XmbRendererItem::pollSystemPointer()
{
    if (!m_mouseHoverEnabled || width() <= 0.0 || height() <= 0.0)
    {
        m_pointerPresent = false;
        m_leftHeld = false;
        m_systemPointerInitialized = false;
        return;
    }

    const QPointF globalPos = QPointF(QCursor::pos());
    QPointF pointerPos;
    bool inside = false;

    if (m_linkAcrossScreens && window() && window()->screen())
    {
        QScreen *current = window()->screen();
        const QRect virtualRect = current->virtualGeometry();
        for (QScreen *screen : current->virtualSiblings())
        {
            if (screen && screen->geometry().contains(globalPos.toPoint()))
            {
                inside = true;
                break;
            }
        }
        pointerPos = globalPos - QPointF(virtualRect.topLeft());
    }
    else
    {
        pointerPos = mapFromGlobal(globalPos);
        inside = pointerPos.x() >= 0.0 && pointerPos.y() >= 0.0 && pointerPos.x() < width() && pointerPos.y() < height();
    }

    if (!inside)
    {
        m_pointerPresent = false;
        m_leftHeld = false;
        m_systemPointerInitialized = false;
        return;
    }

    if (!m_systemPointerInitialized || !m_pointerPresent)
    {
        m_pointer = pointerPos;
        m_prevPointer = pointerPos;
        m_flow = QVector2D();
        m_systemPointerInitialized = true;
    }
    else
    {
        m_pointer = pointerPos;
    }

    m_pointerPresent = true;
    const Qt::MouseButtons buttons = QGuiApplication::mouseButtons();
    m_leftHeld = m_mouseClickEnabled && buttons.testFlag(Qt::LeftButton);
}

bool XmbRendererItem::eventFilter(QObject *watched, QEvent *event)
{
    Q_UNUSED(watched);
    if (!m_mouseWheelEnabled || width() <= 0.0 || height() <= 0.0)
    {
        return false;
    }

    if (event->type() == QEvent::Wheel)
    {
        auto *wheel = static_cast<QWheelEvent *>(event);
        QPointF pivotPos;
        QRectF activeViewport;
        bool inside = false;

        if (m_linkAcrossScreens && window() && window()->screen())
        {
            QScreen *current = window()->screen();
            // Wayland does not give the wallpaper a reliable global pointer
            // position: globalPosition() can stay output-relative. The wheel
            // recipient is the desktop view of the output under the pointer,
            // so the recipient window identifies the active output and
            // position() is already local to it. Every linked instance still
            // resolves the same event to one shared camera.
            if (QQuickWindow *recipient = qobject_cast<QQuickWindow *>(watched);
                recipient && recipient->screen())
            {
                const QPoint virtualOrigin = current->virtualGeometry().topLeft();
                const QRect geometry = recipient->screen()->geometry();
                activeViewport = QRectF(
                    QPointF(geometry.topLeft() - virtualOrigin),
                    QSizeF(geometry.size()));
                pivotPos = activeViewport.topLeft() + wheel->position();
                inside = true;
            }
            else
            {
                const QPointF globalPos = wheel->globalPosition();
                for (QScreen *screen : current->virtualSiblings())
                {
                    if (screen && screen->geometry().contains(globalPos.toPoint()))
                    {
                        inside = true;
                        const QRect geometry = screen->geometry();
                        const QPoint virtualOrigin = current->virtualGeometry().topLeft();
                        activeViewport = QRectF(
                            QPointF(geometry.topLeft() - virtualOrigin),
                            QSizeF(geometry.size()));
                        break;
                    }
                }
                pivotPos = globalPos - QPointF(current->virtualGeometry().topLeft());
            }
        }
        else
        {
            pivotPos = mapFromGlobal(wheel->globalPosition());
            inside = pivotPos.x() >= 0.0 && pivotPos.y() >= 0.0 && pivotPos.x() < width() && pivotPos.y() < height();
            activeViewport = QRectF(QPointF(), QSizeF(width(), height()));
        }

        if (inside)
        {
            updateDesktopGeometry();
            qreal steps = wheel->angleDelta().y() / 120.0;
            if (qFuzzyIsNull(steps) && wheel->modifiers().testFlag(Qt::ShiftModifier))
                steps = wheel->angleDelta().x() / 120.0;
            if (qFuzzyIsNull(steps) && !wheel->pixelDelta().isNull())
            {
                steps = wheel->pixelDelta().y() / 120.0;
            }
            if (!qFuzzyIsNull(steps))
            {
                // Shift+wheel selects a camera destination without changing
                // magnification, including at the exact 0.40x minimum.
                const bool navigateOnly = wheel->modifiers().testFlag(Qt::ShiftModifier);
                const qreal limitProximity = steps > 0.0
                                                 ? std::clamp<qreal>((XmbZoom::maximum - m_targetZoom) / 0.70, 0.0, 1.0)
                                                 : std::clamp<qreal>((m_targetZoom - XmbZoom::minimum) / 0.70, 0.0, 1.0);
                const qreal softenedStep = steps * (0.20 + 0.80 * limitProximity);
                const qreal requestedZoom = navigateOnly ? m_targetZoom : std::clamp<qreal>(
                    m_targetZoom + softenedStep * (0.025 * m_zoomSensitivity),
                    XmbZoom::minimum, XmbZoom::maximum);
                // Every linked wallpaper instance observes the same global
                // wheel event. Inward zoom navigates toward the cursor even
                // before reaching the maximum; outward zoom keeps its
                // existing pivot behavior.
                const QSizeF surfaceSize(
                    m_linkAcrossScreens ? m_virtualSizePx.width() : width(),
                    m_linkAcrossScreens ? m_virtualSizePx.height() : height());
                const QPointF cursor = pivotPos;
                m_zoomViewport = activeViewport;
                // The extended source coverage and its established camera limits are fixed defaults.
                const QPointF destination = XmbZoom::wheelTarget(
                    m_targetZoom, requestedZoom,
                    XmbZoom::constrainNavigation(m_targetZoom, m_targetZoomOffset,
                                                 surfaceSize),
                    cursor, surfaceSize, activeViewport,
                    steps > 0.0, navigateOnly);
                if (qFuzzyCompare(requestedZoom, m_targetZoom)
                    && std::hypot(destination.x() - m_targetZoomOffset.x(),
                                  destination.y() - m_targetZoomOffset.y()) < 0.01)
                    return false;
                m_zoomReturningHome = !navigateOnly && steps < 0.0;
                m_targetZoomOffset = destination;
                m_baseZoomNeedsCentering = false;
                m_zoomChangeFromWheel = true;
                setZoom(requestedZoom);
                m_zoomChangeFromWheel = false;
            }
        }
    }
    return false;
}

void XmbRendererItem::setEntropyOptions(const QVariantMap &options)
{
    if (m_entropyOptions == options)
        return;
    m_entropyOptions = options;
    m_entropy = XmbEntropy::options(options);
    emit entropyOptionsChanged();
    update();
}

XmbParticles::Settings XmbRendererItem::particleMotionSettings() const
{
    const auto domain = XmbMesh::sourceDomain();
    const int center = m_upperFlowCount + m_centerFlowCount + m_lowerFlowCount == 0 ? 1 : m_centerFlowCount;
    return {
        .virtualSize = m_virtualSizePx, .referenceSize = m_referenceSizePx,
        .domainLeft = float(domain.left), .domainRight = float(domain.right),
        .speed = float(m_particleSpeed), .waveSpeed = float(m_waveSpeed),
        .groupOffset = float(m_flowGroupOffset), .spacing = float(m_flowSpacing),
        .count = m_particleCount, .stride = XmbParticles::trailStride(m_trailDensity),
        .upper = m_upperFlowCount, .center = center, .lower = m_lowerFlowCount,
        .style = m_particleStyle, .mirrored = m_renderStyle == 1,
        .wakeWrap = m_wakeWrap,
        .reaction = {m_chainReaction && m_mainFlowEnabled, m_criticalEvent,
                     float(std::clamp(m_reactionSensitivity, 0.25, 2.0)), float(std::clamp(m_criticalThreshold, 0.25, 2.0)),
                     float(std::clamp(m_megaIntensity, 0.5, 2.0)), float(std::clamp(m_recoveryDuration, 1.0, 8.0))},
        .entropy = m_mainFlowEnabled && !m_multiscreenDebug && m_entropy.enabled ? m_entropy : XmbEntropy::Settings{},
    };
}

void XmbRendererItem::advanceParticleMotion()
{
    if (!m_particlesEnabled || m_particleSimulation != 1) {
        m_particleMotion.reset();
        if (!m_entropyStats.isEmpty()) {
            m_entropyStats.clear();
            emit entropyStatsChanged();
        }
        return;
    }
    const auto settings = particleMotionSettings();
    const auto *reference = m_multiscreenDebug ? nullptr : m_particleReferenceScreen;
    if (!m_particleMotion || m_motionReferenceScreen != reference || m_particleMotion->settings() != settings) {
        m_particleMotion = particleWorld(reference, settings);
        m_motionReferenceScreen = reference;
    }
    m_particleMotion->advance(m_particleTime, {
        .pointer = QVector2D(m_pointer), .flow = m_flow, .zoomOffset = QVector2D(m_zoomOffset),
        .sign = {m_interactionDirection & 1 ? -1.f : 1.f, m_interactionDirection & 2 ? -1.f : 1.f},
        .zoom = float(m_zoom), .radius = float(m_interactionRadius),
        .strength = m_mouseHoverEnabled && !m_multiscreenDebug ? float(m_interactionStrength) : 0.0f,
    }, m_waveTime);
    const auto now = m_clock.elapsed();
    if (now - m_lastEntropyReport >= 100) {
        m_lastEntropyReport = now;
        const auto &state = m_particleMotion->entropyFrame();
        QVariantMap stats;
        if (settings.entropy.enabled || !state.points.empty()) {
            stats = {{"entropy", state.entropy}, {"energy", state.energy},
                     {"freeStrands", state.freeStrands}, {"nuclei", state.nuclei}};
        }
        if (stats != m_entropyStats) {
            m_entropyStats = stats;
            emit entropyStatsChanged();
        }
    }
}

void XmbRendererItem::tick()
{
    if (m_frozen || m_renderingPaused
        || (m_pauseWhenHidden && !isVisible()))
        return;

    const qint64 nowNs = m_clock.nsecsElapsed();
    const qreal elapsed = (nowNs - m_lastNs) / 1.0e9;
    const qreal dt = std::clamp<qreal>(elapsed, 0.001, 0.05);
    m_lastNs = nowNs;

    updateDesktopGeometry();

    if (m_linkAcrossScreens && !m_frozen)
    {
        // All wallpaper instances inside plasmashell share exactly the same
        // animation clock, so a flow does not jump in phase at a monitor seam.
        const qreal shared = sharedAnimationSeconds();
        m_waveTime = shared;
        m_particleTime = shared + 137.0;
    }
    else
    {
        m_waveTime += dt;
        // Preserve real-time 3D motion at the 15 FPS limit, but don't catch up
        // a long inactive interval with a single new cursor sample.
        m_particleTime += m_particleSimulation == 1 && elapsed < 0.125 ? elapsed : dt;
    }

    // Keep interaction live while Plasma routes events to icons, menus, panels
    // or desktop selection instead of the wallpaper item itself.
    pollSystemPointer();

    const qreal vx = (m_pointer.x() - m_prevPointer.x()) / dt;
    const qreal vy = (m_pointer.y() - m_prevPointer.y()) / dt;
    m_prevPointer = m_pointer;
    const qreal flowEase = 1.0 - std::exp(-dt * 18.0);
    const qreal targetFx = m_pointerPresent ? std::clamp(vx * 0.006, -8.0, 8.0) : 0.0;
    const qreal targetFy = m_pointerPresent ? std::clamp(vy * 0.006, -8.0, 8.0) : 0.0;
    m_flow.setX(float(m_flow.x() + (targetFx - m_flow.x()) * flowEase));
    m_flow.setY(float(m_flow.y() + (targetFy - m_flow.y()) * flowEase));

    const qreal target = (m_mouseHoverEnabled && m_pointerPresent)
                             ? (m_mouseClickEnabled && m_leftHeld ? 0.0 : 0.82 * m_mouseStrength)
                             : 0.0;
    const qreal rate = target < m_interactionStrength ? 11.0 : 3.0;
    const qreal oldStrength = m_interactionStrength;
    m_interactionStrength += (target - m_interactionStrength) * (1.0 - std::exp(-dt * rate));
    if (m_interactionStrength < 0.0005)
        m_interactionStrength = 0.0;
    if (!qFuzzyCompare(oldStrength, m_interactionStrength))
        emit interactionStrengthChanged();

    const qreal zoomEase = 1.0 - std::exp(-dt * (m_zoomReturningHome ? 2.5 : 5.0));
    const QSizeF surfaceSize(
        m_linkAcrossScreens ? m_virtualSizePx.width() : width(),
        m_linkAcrossScreens ? m_virtualSizePx.height() : height());
    if (m_baseZoomNeedsCentering)
    {
        const QRectF desktop(QPointF(), surfaceSize);
        m_targetZoomOffset = XmbZoom::focusAtCursor(m_targetZoom, desktop.center(),
            surfaceSize, m_zoomViewport);
        m_baseZoomNeedsCentering = false;
    }
    m_targetZoomOffset = XmbZoom::constrainNavigation(
        m_targetZoom, m_targetZoomOffset, surfaceSize);
    m_zoom += (m_targetZoom - m_zoom) * zoomEase;
    m_zoomOffset += (m_targetZoomOffset - m_zoomOffset) * zoomEase;
    if (std::abs(m_targetZoom - m_zoom) < 0.0005)
        m_zoom = m_targetZoom;
    if (std::hypot(m_zoomOffset.x() - m_targetZoomOffset.x(),
                   m_zoomOffset.y() - m_targetZoomOffset.y()) < 0.01)
    {
        m_zoomOffset = m_targetZoomOffset;
    }
    m_zoomOffset = XmbZoom::constrainNavigation(
        m_zoom, m_zoomOffset, surfaceSize);

    advanceParticleMotion();
    update();
}

void XmbRendererItem::setQuality(int value)
{
    value = std::clamp(value, 0, XmbQuality::maximum);    if (m_quality == value)
        return;
    m_quality = value;
    emit qualityChanged();
    update();
}
void XmbRendererItem::setTargetFps(int value)
{
    value = std::clamp(value, 15, 240);
    if (m_targetFps == value)
        return;
    m_targetFps = value;
    emit targetFpsChanged();
    updateTimerInterval();
}
void XmbRendererItem::setParticleCount(int value)
{
    value = std::clamp(value, XmbParticles::minimumCount, XmbParticles::maximumCount);
    if (m_particleCount == value)
        return;
    m_particleCount = value;
    emit particleCountChanged();
    update();
}
void XmbRendererItem::setWaveSpeed(qreal value)
{
    value = std::clamp<qreal>(value, 0.05, 4.0);
    if (qFuzzyCompare(m_waveSpeed, value))
        return;
    m_waveSpeed = value;
    emit waveSpeedChanged();
}
void XmbRendererItem::setParticleSpeed(qreal value)
{
    value = std::clamp<qreal>(value, 0.05, 4.0);
    if (qFuzzyCompare(m_particleSpeed, value))
        return;
    m_particleSpeed = value;
    emit particleSpeedChanged();
}
void XmbRendererItem::setMouseStrength(qreal value)
{
    value = std::clamp<qreal>(value, 0.0, 4.0);
    if (qFuzzyCompare(m_mouseStrength, value))
        return;
    m_mouseStrength = value;
    emit mouseStrengthChanged();
}
void XmbRendererItem::setInteractionRadius(qreal value)
{
    value = std::clamp<qreal>(value, 0.40, 2.50);
    if (qFuzzyCompare(m_interactionRadius, value))
        return;
    m_interactionRadius = value;
    emit interactionRadiusChanged();
    update();
}
void XmbRendererItem::setBrightness(qreal value)
{
    value = std::clamp<qreal>(value, 0.2, 1.8);
    if (qFuzzyCompare(m_brightness, value))
        return;
    m_brightness = value;
    emit brightnessChanged();
    update();
}
void XmbRendererItem::setZoom(qreal value)
{
    // Previous maximum was 1.85x; v1.0.6 raises it exactly threefold.
    value = std::clamp<qreal>(value, 0.40, 3.50);
    if (qFuzzyCompare(m_targetZoom, value))
        return;
    m_targetZoom = value;
    if (!m_zoomChangeFromWheel)
    {
        m_zoomReturningHome = false;
        // A saved/base zoom change is not a navigation gesture. In particular
        // 0.40x must start in the same centered frame as zooming out to it.
        // Defer until tick(), when virtual geometry has been initialized.
        m_baseZoomNeedsCentering = true;
    }
    emit zoomChanged();
}
void XmbRendererItem::setZoomSensitivity(qreal value)
{
    value = std::clamp<qreal>(value, 0.20, 2.00);
    if (qFuzzyCompare(m_zoomSensitivity, value))
        return;
    m_zoomSensitivity = value;
    emit zoomSensitivityChanged();
}
void XmbRendererItem::setFlowGroupOffset(qreal value)
{
    value = std::clamp<qreal>(value, 0.45, 1.60);
    if (qFuzzyCompare(m_flowGroupOffset, value))
        return;
    m_flowGroupOffset = value;
    emit flowGroupOffsetChanged();
    update();
}
void XmbRendererItem::setFlowSpacing(qreal value)
{
    value = std::clamp<qreal>(value, 0.10, 1.20);
    if (qFuzzyCompare(m_flowSpacing, value))
        return;
    m_flowSpacing = value;
    emit flowSpacingChanged();
    update();
}
void XmbRendererItem::setUpperFlowCount(int value)
{
    value = std::clamp(value, 0, 4);
    if (m_upperFlowCount == value)
        return;
    m_upperFlowCount = value;
    emit upperFlowCountChanged();
    update();
}
void XmbRendererItem::setCenterFlowCount(int value)
{
    value = std::clamp(value, 0, 4);
    if (m_centerFlowCount == value)
        return;
    m_centerFlowCount = value;
    emit centerFlowCountChanged();
    update();
}
void XmbRendererItem::setLowerFlowCount(int value)
{
    value = std::clamp(value, 0, 4);
    if (m_lowerFlowCount == value)
        return;
    m_lowerFlowCount = value;
    emit lowerFlowCountChanged();
    update();
}
void XmbRendererItem::setLinkAcrossScreens(bool value)
{
    if (m_linkAcrossScreens == value)
        return;
    m_linkAcrossScreens = value;
    updateDesktopGeometry();
    emit linkAcrossScreensChanged();
    update();
}

void XmbRendererItem::setMultiscreenDebug(bool value)
{
    if (m_multiscreenDebug == value)
        return;
    m_multiscreenDebug = value;
    emit multiscreenDebugChanged();
    update();
}

void XmbRendererItem::setMouseHoverEnabled(bool value)
{
    if (m_mouseHoverEnabled == value)
        return;
    m_mouseHoverEnabled = value;
    if (!m_mouseHoverEnabled)
    {
        m_pointerPresent = false;
        m_leftHeld = false;
        m_systemPointerInitialized = false;
        m_flow = QVector2D();
    }
    emit mouseHoverEnabledChanged();
    update();
}
void XmbRendererItem::setMouseClickEnabled(bool value)
{
    if (m_mouseClickEnabled == value)
        return;
    m_mouseClickEnabled = value;
    if (!m_mouseClickEnabled)
        m_leftHeld = false;
    emit mouseClickEnabledChanged();
    update();
}
void XmbRendererItem::setMouseWheelEnabled(bool value)
{
    if (m_mouseWheelEnabled == value)
        return;
    m_mouseWheelEnabled = value;
    emit mouseWheelEnabledChanged();
    update();
}
void XmbRendererItem::setInteractionDirection(int value)
{
    value = std::clamp(value, 0, 3);
    if (m_interactionDirection == value)
        return;
    m_interactionDirection = value;
    emit interactionDirectionChanged();
    update();
}

void XmbRendererItem::setRenderStyle(int value)
{
    value = std::clamp(value, 0, 1);
    if (m_renderStyle == value)
        return;
    m_renderStyle = value;
    emit renderStyleChanged();
    update();
}

void XmbRendererItem::setAsciiMode(int mode)
{
    mode = std::clamp(mode, 0, 3);
    if (m_asciiMode == mode) return;
    m_asciiMode = mode;
    emit asciiModeChanged();
    update();
}

void XmbRendererItem::setHashFlows(bool enabled)
{
    if (m_hashFlows == enabled)
        return;
    m_hashFlows = enabled;
    emit hashFlowsChanged();
    update();
}

void XmbRendererItem::setMainFlowEnabled(bool value)
{
    if (m_mainFlowEnabled == value)
        return;
    m_mainFlowEnabled = value;
    update();
    emit mainFlowEnabledChanged();
}

void XmbRendererItem::setParticlesEnabled(bool value)
{
    if (m_particlesEnabled == value)
        return;
    m_particlesEnabled = value;
    update();
    emit particlesEnabledChanged();
}

void XmbRendererItem::setNebulaDepth(qreal value)
{
    if (!std::isfinite(value))
        return;
    value = std::clamp<qreal>(value, 0.35, 1.40);
    if (qFuzzyCompare(1.0 + m_nebulaDepth, 1.0 + value))
        return;
    m_nebulaDepth = value;
    update();
    emit nebulaDepthChanged();
}

void XmbRendererItem::setNebulaOffset(qreal value)
{
    if (!std::isfinite(value))
        return;
    value = std::clamp<qreal>(value, -0.40, 0.40);
    if (qFuzzyCompare(1.0 + m_nebulaOffset, 1.0 + value))
        return;
    m_nebulaOffset = value;
    update();
    emit nebulaOffsetChanged();
}

void XmbRendererItem::setNebulaFlowEnabled(bool value)
{
    if (m_nebulaFlowEnabled == value)
        return;
    m_nebulaFlowEnabled = value;
    emit nebulaFlowEnabledChanged();
    update();
}

void XmbRendererItem::setNebulaUpperFlowCount(int value)
{
    value = std::clamp<int>(value, 0, XmbNebula::streamsPerGroup);
    if (m_nebulaUpperFlowCount == value)
        return;
    m_nebulaUpperFlowCount = value;
    emit nebulaStreamsChanged();
    update();
}

void XmbRendererItem::setNebulaCenterFlowCount(int value)
{
    value = std::clamp<int>(value, 0, XmbNebula::streamsPerGroup);
    if (m_nebulaCenterFlowCount == value)
        return;
    m_nebulaCenterFlowCount = value;
    emit nebulaStreamsChanged();
    update();
}

void XmbRendererItem::setNebulaLowerFlowCount(int value)
{
    value = std::clamp<int>(value, 0, XmbNebula::streamsPerGroup);
    if (m_nebulaLowerFlowCount == value)
        return;
    m_nebulaLowerFlowCount = value;
    emit nebulaStreamsChanged();
    update();
}

void XmbRendererItem::setNebulaGroupOffset(qreal value)
{
    if (!std::isfinite(value))
        return;
    value = std::clamp<qreal>(value, 0.12, 0.55);
    if (qFuzzyCompare(1.0 + m_nebulaGroupOffset, 1.0 + value))
        return;
    m_nebulaGroupOffset = value;
    emit nebulaStreamsChanged();
    update();
}

void XmbRendererItem::setNebulaFlowSpacing(qreal value)
{
    if (!std::isfinite(value))
        return;
    value = std::clamp<qreal>(value, 0.05, 0.28);
    if (qFuzzyCompare(1.0 + m_nebulaFlowSpacing, 1.0 + value))
        return;
    m_nebulaFlowSpacing = value;
    emit nebulaStreamsChanged();
    update();
}

void XmbRendererItem::setNebulaExtraStreams(const QString &value)
{
    if (m_nebulaExtraStreams == value)
        return;
    m_nebulaExtraStreams = value;
    emit nebulaStreamsChanged();
    update();
}

void XmbRendererItem::setNebulaSpeed(qreal value)
{
    if (!std::isfinite(value))
        return;
    value = std::clamp<qreal>(value, 0.20, 2.0);
    if (qFuzzyCompare(m_nebulaSpeed, value))
        return;
    m_nebulaSpeed = value;
    emit nebulaStreamsChanged();
    update();
}

void XmbRendererItem::setNebulaDetail(int value)
{
    value = std::clamp(value, 0, 2);
    if (m_nebulaDetail == value)
        return;
    m_nebulaDetail = value;
    emit nebulaDetailChanged();
    update();
}

void XmbRendererItem::setNebulaPrimaryColor(const QString &value)
{
    const auto color = normalizedHexColor(value);
    if (m_nebulaPrimaryColor == color)
        return;
    m_nebulaPrimaryColor = color;
    emit nebulaPrimaryColorChanged();
    update();
}

void XmbRendererItem::setNebulaSecondaryColor(const QString &value)
{
    const auto color = normalizedHexColor(value);
    if (m_nebulaSecondaryColor == color)
        return;
    m_nebulaSecondaryColor = color;
    emit nebulaSecondaryColorChanged();
    update();
}

void XmbRendererItem::setNebulaLightningColor(const QString &value)
{
    const auto color = normalizedHexColor(value);
    if (m_nebulaLightningColor == color)
        return;
    m_nebulaLightningColor = color;
    emit nebulaLightningColorChanged();
    update();
}

void XmbRendererItem::setNebulaLightningRate(qreal value)
{
    if (!std::isfinite(value))
        return;
    value = std::clamp<qreal>(value, 0.0, 3.0);
    if (m_nebulaLightningRate == value)
        return;
    m_nebulaLightningRate = value;
    emit nebulaLightningRateChanged();
    update();
}

void XmbRendererItem::setSplineBackend(int value)
{
    value = std::clamp(value, 0, 1);
    if (m_splineBackend == value)
        return;
    m_splineBackend = value;
    emit splineBackendChanged();
    update();
}

void XmbRendererItem::setParticleStyle(int value)
{
    value = std::clamp(value, 0, 2);
    if (m_particleStyle == value)
        return;
    m_particleStyle = value;
    emit particleStyleChanged();
    update();
}
void XmbRendererItem::setParticleSize(qreal value)
{
    if (!std::isfinite(value))
        return;
    value = value <= 0.0 ? 0.0 : std::clamp<qreal>(value, 1.0, 12.0);
    if (qFuzzyCompare(1.0 + m_particleSize, 1.0 + value))
        return;
    m_particleSize = value;
    emit particleSizeChanged();
    update();
}

void XmbRendererItem::setParticleMixedSizes(bool value)
{
    if (m_particleMixedSizes == value)
        return;
    m_particleMixedSizes = value;
    emit particleMixedSizesChanged();
    update();
}

void XmbRendererItem::setParticleSizeCount(int value)
{
    value = std::clamp(value, 2, 3);
    if (m_particleSizeCount == value)
        return;
    m_particleSizeCount = value;
    emit particleSizeCountChanged();
    update();
}

void XmbRendererItem::setParticleSecondSize(qreal value)
{
    if (!std::isfinite(value))
        return;
    value = std::clamp<qreal>(value, 1.0, 12.0);
    if (qFuzzyCompare(1.0 + m_particleSecondSize, 1.0 + value))
        return;
    m_particleSecondSize = value;
    emit particleSecondSizeChanged();
    update();
}

void XmbRendererItem::setParticleThirdSize(qreal value)
{
    if (!std::isfinite(value))
        return;
    value = std::clamp<qreal>(value, 1.0, 12.0);
    if (qFuzzyCompare(1.0 + m_particleThirdSize, 1.0 + value))
        return;
    m_particleThirdSize = value;
    emit particleThirdSizeChanged();
    update();
}

void XmbRendererItem::setNebulaIntensity(qreal value)
{
    if (!std::isfinite(value))
        return;
    value = std::clamp<qreal>(value, 0.0, 1.0);
    if (qFuzzyCompare(1.0 + m_nebulaIntensity, 1.0 + value))
        return;
    m_nebulaIntensity = value;
    emit nebulaIntensityChanged();
    update();
}

void XmbRendererItem::setNebulaSpread(qreal value)
{
    if (!std::isfinite(value))
        return;
    value = std::clamp<qreal>(value, 0.55, 1.45);
    if (qFuzzyCompare(1.0 + m_nebulaSpread, 1.0 + value))
        return;
    m_nebulaSpread = value;
    emit nebulaSpreadChanged();
    update();
}

void XmbRendererItem::setParticleSimulation(int value)
{
    value = std::clamp(value, 0, 1);
    if (m_particleSimulation == value)
        return;
    m_particleSimulation = value;
    emit particleSimulationChanged();
    update();
}

void XmbRendererItem::setWakeWrap(bool value)
{
    if (m_wakeWrap == value)
        return;
    m_wakeWrap = value;
    emit wakeWrapChanged();
    update();
}

void XmbRendererItem::setTrailIntensity(qreal value)
{
    value = std::clamp<qreal>(value, 0.0, 2.0);
    if (qFuzzyCompare(m_trailIntensity, value))
        return;
    m_trailIntensity = value;
    emit trailIntensityChanged();
    update();
}

void XmbRendererItem::setTrailDensity(qreal value)
{
    value = XmbParticles::clampTrailDensity(double(value));
    if (qFuzzyCompare(m_trailDensity, value))
        return;
    m_trailDensity = value;
    emit trailDensityChanged();
    update();
}

void XmbRendererItem::setTrailLength(qreal value)
{
    value = std::clamp<qreal>(value, 0.25, 2.0);
    if (qFuzzyCompare(m_trailLength, value))
        return;
    m_trailLength = value;
    emit trailLengthChanged();
    update();
}

void XmbRendererItem::setParticleColorStyle(int value)
{
    value = std::clamp(value, 0, 4);
    if (m_particleColorStyle == value)
        return;
    m_particleColorStyle = value;
    emit particleColorStyleChanged();
    update();
}

void XmbRendererItem::setWaveColorPalette(int value)
{
    value = std::clamp(value, 0, 5);
    if (m_waveColorPalette == value)
        return;
    m_waveColorPalette = value;
    emit waveColorPaletteChanged();
    update();
}

void XmbRendererItem::setWaveGroupColors(bool value)
{
    if (m_waveGroupColors == value)
        return;
    m_waveGroupColors = value;
    emit waveGroupColorsChanged();
    update();
}

void XmbRendererItem::setLinkFlowParticleColors(bool value)
{
    if (m_linkFlowParticleColors == value)
        return;
    m_linkFlowParticleColors = value;
    emit linkFlowParticleColorsChanged();
    update();
}

void XmbRendererItem::setFlowColorGradient(qreal value)
{
    value = std::clamp(value, 0.0, 1.0);
    if (qFuzzyCompare(m_flowColorGradient + 1.0, value + 1.0)) return;
    m_flowColorGradient = value;
    emit flowColorGradientChanged();
    update();
}

void XmbRendererItem::setFlowColorSaturation(qreal value)
{
    value = std::clamp(value, 0.5, 1.5);
    if (qFuzzyCompare(m_flowColorSaturation, value)) return;
    m_flowColorSaturation = value;
    emit flowColorSaturationChanged();
    update();
}

void XmbRendererItem::setFlowColorBrightness(qreal value)
{
    value = std::clamp(value, 0.5, 1.5);
    if (qFuzzyCompare(m_flowColorBrightness, value)) return;
    m_flowColorBrightness = value;
    emit flowColorBrightnessChanged();
    update();
}

void XmbRendererItem::setFlowColorAnimation(bool value)
{
    if (m_flowColorAnimation == value)
        return;
    m_flowColorAnimation = value;
    emit flowColorAnimationChanged();
    update();
}

void XmbRendererItem::setParticleCoreColor(const QString &value)
{
    const QString color = normalizedHexColor(value);
    if (m_particleCoreColor == color)
        return;
    m_particleCoreColor = color;
    emit particleCoreColorChanged();
    update();
}

void XmbRendererItem::setParticleTrailColor(const QString &value)
{
    const QString color = normalizedHexColor(value);
    if (m_particleTrailColor == color)
        return;
    m_particleTrailColor = color;
    emit particleTrailColorChanged();
    update();
}

void XmbRendererItem::setFlowUpperColor(const QString &value)
{
    const QString color = normalizedHexColor(value);
    if (m_flowUpperColor == color)
        return;
    m_flowUpperColor = color;
    emit flowUpperColorChanged();
    update();
}

void XmbRendererItem::setFlowCenterColor(const QString &value)
{
    const QString color = normalizedHexColor(value);
    if (m_flowCenterColor == color)
        return;
    m_flowCenterColor = color;
    emit flowCenterColorChanged();
    update();
}

void XmbRendererItem::setFlowLowerColor(const QString &value)
{
    const QString color = normalizedHexColor(value);
    if (m_flowLowerColor == color)
        return;
    m_flowLowerColor = color;
    emit flowLowerColorChanged();
    update();
}

void XmbRendererItem::setPauseWhenHidden(bool value)
{
    if (m_pauseWhenHidden == value)
        return;
    m_pauseWhenHidden = value;
    emit pauseWhenHiddenChanged();
    updateTimerInterval();
}

void XmbRendererItem::setPauseWhenCovered(bool value)
{
    if (m_pauseWhenCovered == value)
        return;
    m_pauseWhenCovered = value;
    emit pauseWhenCoveredChanged();
    updateOutputVisibility();
}

void XmbRendererItem::setRenderingPaused(bool value)
{
    if (m_renderingPaused == value)
        return;
    m_renderingPaused = value;
    if (!value)
    {
        m_lastNs = m_clock.nsecsElapsed();
        if (m_linkAcrossScreens)
        {
            const qreal shared = sharedAnimationSeconds();
            m_waveTime = shared;
            m_particleTime = shared + 137.0;
        }
    }
    updateTimerInterval();
    emit renderingPausedChanged();
    if (!value && !m_frozen)
        update();
}

void XmbRendererItem::setFrozen(bool value)
{
    if (m_frozen == value)
        return;

    m_frozen = value;
    if (!m_frozen)
    {
        m_lastNs = m_clock.nsecsElapsed();
        if (m_linkAcrossScreens)
        {
            const qreal shared = sharedAnimationSeconds();
            m_waveTime = shared;
            m_particleTime = shared + 137.0;
        }
    }
    updateTimerInterval();
    emit frozenChanged();
    if (!m_frozen && !m_renderingPaused)
        update();
}

void XmbRendererItem::pointerMoved(qreal x, qreal y, bool present)
{
    m_pointer = QPointF(x, y);
    m_pointerPresent = present;
}
void XmbRendererItem::pointerEntered(qreal x, qreal y)
{
    m_pointer = m_prevPointer = QPointF(x, y);
    m_pointerPresent = true;
}
void XmbRendererItem::pointerLeft()
{
    m_pointerPresent = false;
    m_leftHeld = false;
    m_systemPointerInitialized = false;
}
void XmbRendererItem::leftPressed(qreal x, qreal y)
{
    m_pointer = QPointF(x, y);
    m_pointerPresent = true;
    m_leftHeld = m_mouseClickEnabled;
}
void XmbRendererItem::leftReleased(qreal x, qreal y)
{
    m_pointer = QPointF(x, y);
    m_pointerPresent = true;
    m_leftHeld = false;
}
void XmbRendererItem::resetAnimation()
{
    m_particleMotion.reset();
    m_zoomReturningHome = false;
    m_waveTime = 0.0;
    m_particleTime = 137.0;
    m_interactionStrength = 0.0;
    m_flow = QVector2D();
    const QSizeF surfaceSize(
        m_linkAcrossScreens ? m_virtualSizePx.width() : width(),
        m_linkAcrossScreens ? m_virtualSizePx.height() : height());
    const QPointF center = QPointF(surfaceSize.width() * 0.5, surfaceSize.height() * 0.5);
    m_zoomOffset = XmbZoom::focusAtCursor(m_zoom, center, surfaceSize, m_zoomViewport);
    m_targetZoomOffset = XmbZoom::focusAtCursor(m_targetZoom, center, surfaceSize, m_zoomViewport);
    m_baseZoomNeedsCentering = false;
    update();
}
