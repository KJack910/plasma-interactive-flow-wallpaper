#pragma once

#include <algorithm>
#include <cmath>

namespace XmbMesh
{
struct HorizontalWindow
{
    double left;
    double right;
};

inline HorizontalWindow sourceDomain()
{
    return {-1.5, 2.5};
}

inline int horizontalResolution(int meshResolution, double horizontalSpan)
{
    return std::clamp(int(std::ceil(meshResolution * horizontalSpan * 2.0)),
                      meshResolution, 4096);
}

struct ColumnWindow
{
    int first;
    int last;
};

struct WaveRowView
{
    double zoom, zoomOffset, viewportTop, viewportHeight;
    double virtualHeight, referenceHeight, referenceWidth;
    double interactionRadius, pointerStrength, flowY;
    bool mirrored;
};

struct WaveStripRange
{
    int first = 0;
    int count = 0;
};

inline WaveStripRange visibleWaveStrips(int rows, const WaveRowView &view, double laneOffset,
                                       double laneVariant, double calm, double maxWake, bool strike)
{
    const double strength = std::abs(view.pointerStrength);
    const double radius = std::clamp(view.referenceWidth * 0.09 * view.interactionRadius, 40.0, 320.0);
    // Conservative bounds for kWaveVertex: spline height < 0.12, soft clip
    // <= 0.22, and max of |dy| * exp(-dy² / radius²) < 0.43 * radius.
    const double cursor = (0.36 * 0.43 * radius + 0.04 * std::abs(view.flowY))
        * strength * 1.2 * 2.0 / (view.referenceHeight * std::sqrt(view.zoom));
    const double height = 0.12 + (view.mirrored ? 0.13 : 0.075)
        + 0.22 * std::abs(1.0 - 0.85 * calm) + 0.012 * std::abs(laneVariant) + cursor + maxWake;
    const double depth = (view.mirrored ? 0.14 : 0.078) + 0.12 * 0.095 + 0.13 * strength;
    // Strike displacement is at most 21 pixels before zoom. Add a screen
    // margin for rounding and retain complete strips at each block boundary.
    const double margin = 2.0 + (strike ? 21.0 * view.zoom : 0.0);
    const auto unproject = [&](double y) {
        return (((y - view.zoomOffset) / view.zoom) - view.virtualHeight * 0.5)
            * (view.mirrored ? 2.0 : -2.0) / view.referenceHeight;
    };
    const double top = unproject(view.viewportTop - margin);
    const double bottom = unproject(view.viewportTop + view.viewportHeight + margin);
    const auto divisor = [&](int row, double delta) {
        const double sourceDepth = 2.0 * row / (rows - 1) - 1.0;
        return 1.0 + 0.095 * std::clamp(sourceDepth + delta, -1.2, 1.2);
    };
    WaveStripRange visible;
    constexpr int block = 16;
    for (int first = 0; first < rows - 1; first += block) {
        const int end = std::min(first + block, rows - 1);
        const double near = divisor(first, -depth);
        const double far = divisor(end, depth);
        const double low = std::min({top * near, top * far, bottom * near, bottom * far});
        const double high = std::max({top * near, top * far, bottom * near, bottom * far});
        if (laneOffset + height >= low && laneOffset - height <= high) {
            if (visible.count == 0)
                visible.first = first;
            visible.count = end - visible.first;
        }
    }
    return visible;
}

inline int gridStripStride(int columns)
{
    // Two indices per column and two degenerate join indices.
    return columns * 2 + 2;
}

inline ColumnWindow visibleColumns(const HorizontalWindow &visible, double width, int resolution)
{
    const auto domain = sourceDomain();
    const double left = domain.left * width;
    const double right = domain.right * width;
    const double x0 = std::max(left, visible.left);
    const double x1 = std::min(right, visible.right);
    if (x0 > x1)
        return {-1, -1};
    const double scale = double(resolution - 1) / (right - left);
    const int first = std::clamp((int(std::floor((x0 - left) * scale)) - 2) / 16 * 16,
                                 0, resolution - 2);
    const int last = std::clamp(((int(std::ceil((x1 - left) * scale)) + 17) / 16) * 16,
                                first + 1, resolution - 1);
    return {first, last};
}

inline HorizontalWindow horizontalClip(double zoom, double offsetX, double virtualWidth,
                                       double viewportLeft, double viewportWidth, int framebufferWidth)
{
    const double scale = framebufferWidth / std::max(1.0, viewportWidth);
    const double left = std::clamp((offsetX - viewportLeft) * scale, 0.0, double(framebufferWidth));
    const double right = std::clamp((offsetX + zoom * virtualWidth - viewportLeft) * scale,
                                  0.0, double(framebufferWidth));
    return {std::ceil(left), std::max(std::ceil(left), std::floor(right))};
}

// Inverse of the wave vertex shader's projectedBaseWorld.x. The shader clamps
// depth to [-1.2, 1.2] before applying its 0.095 perspective coefficient.
// This interval contains every unmodified ribbon vertex that can enter the
// output viewport, for every depth in that range.
inline HorizontalWindow visibleWorldWindow(double zoom, double offsetX,
                                           double viewportLeft, double viewportWidth,
                                           double virtualWidth, double referenceWidth,
                                           double interactionRadius, double pointerStrength)
{
    zoom = std::max(zoom, 0.40);
    virtualWidth = std::max(virtualWidth, 1.0);
    const double radius = std::clamp(referenceWidth * 0.09 * interactionRadius,
                                     40.0, 320.0);
    // For the shader's Gaussian field, max(|offsetX| * influence) is below
    // 0.536 * radius. With its 0.36 stretch factor, 1.2 filament factor and
    // 1.129 maximum perspective, the screen displacement stays below roughly
    // 0.27 * radius * strength * sqrt(zoom). Use 0.50 plus 64 px, and keep a
    // 128 px floor for rasterization and interpolation between mesh columns.
    const double screenReserve = std::max(128.0,
        64.0 + 0.50 * radius * std::max(pointerStrength, 0.0) * std::sqrt(zoom));
    const double projectedLeft = (viewportLeft - offsetX - screenReserve) / zoom;
    const double projectedRight =
        (viewportLeft + viewportWidth - offsetX + screenReserve) / zoom;
    const double center = virtualWidth * 0.5;
    constexpr double perspectiveNear = 1.0 / (1.0 + 1.2 * 0.095);
    constexpr double perspectiveFar = 1.0 / (1.0 - 1.2 * 0.095);
    const double a = center + (projectedLeft - center) / perspectiveNear;
    const double b = center + (projectedLeft - center) / perspectiveFar;
    const double c = center + (projectedRight - center) / perspectiveNear;
    const double d = center + (projectedRight - center) / perspectiveFar;
    return {std::min({a, b, c, d}), std::max({a, b, c, d})};
}
}
