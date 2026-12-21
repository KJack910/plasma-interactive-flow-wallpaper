#pragma once

#include "particlemotion.h"

#include <QPointF>

namespace XmbParticles
{
struct ParticleBounds
{
    float left, right, bottom, top;

    bool contains(const QVector3D &position) const
    {
        // The divisor is positive. Scale the bounds instead of dividing each point.
        const float divisor = particlePerspectiveDenominator(position.z());
        return position.x() >= left * divisor && position.x() <= right * divisor
            && position.y() >= bottom * divisor && position.y() <= top * divisor;
    }
};

struct ParticleView
{
    QSizeF sceneSize, referenceSize, viewportSize;
    QPointF viewportOrigin;
    QVector2D offset;
    float zoom;
    bool mirrored;

    ParticleBounds spriteBounds(const QSize &framebuffer, const QVector3D &sizes, int sizeBuckets, int style) const
    {
        const float sizeScale = style == 1 ? 2.2f : (style == 2 ? 0.65f + 1.1f * 1.8f : 0.8f);
        const float automaticDiameter = (2.8f + 1.1f * 1.7f) * sizeScale;
        // Emitters can grow by 65%. Keep the full footprint at the viewport edge.
        return footprintBounds(framebuffer, sizes, sizeBuckets, automaticDiameter, 1.65f);
    }

    ParticleBounds trailBounds(const QSize &framebuffer, const QVector3D &sizes, int sizeBuckets) const
    {
        return footprintBounds(framebuffer, sizes, sizeBuckets, 2.5f + 1.1f * 1.4f, 1.0f);
    }

private:
    ParticleBounds bounds(const QSize &framebuffer, double marginPx) const
    {
        const double marginX = marginPx * viewportSize.width() / framebuffer.width();
        const double marginY = marginPx * viewportSize.height() / framebuffer.height();
        const auto inverseX = [&](double x) {
            return float(((x - offset.x()) / zoom - sceneSize.width() * 0.5) * 2.0 / referenceSize.width());
        };
        const auto inverseY = [&](double y) {
            return (mirrored ? 1.f : -1.f) *
                float(((y - offset.y()) / zoom - sceneSize.height() * 0.5) * 2.0 / referenceSize.height());
        };
        const float y1 = inverseY(viewportOrigin.y() - marginY);
        const float y2 = inverseY(viewportOrigin.y() + viewportSize.height() + marginY);
        return {inverseX(viewportOrigin.x() - marginX),
                inverseX(viewportOrigin.x() + viewportSize.width() + marginX),
                std::min(y1, y2), std::max(y1, y2)};
    }

    ParticleBounds footprintBounds(const QSize &framebuffer, const QVector3D &sizes, int sizeBuckets,
                                   float automaticDiameter, float growth) const
    {
        // Use the largest enabled size and the shader's maximum perspective multiplier.
        float diameter = sizes.x();
        if (diameter > 0.0f) {
            if (sizeBuckets > 1)
                diameter = std::max(diameter, sizes.y());
            if (sizeBuckets > 2)
                diameter = std::max(diameter, sizes.z());
            diameter *= float(framebuffer.width() / viewportSize.width());
        } else {
            diameter = automaticDiameter;
        }
        const float zoomScale = std::clamp(std::pow(std::max(zoom, 0.40f), 0.65f), 0.85f, 2.40f);
        const float maxPointSize = std::max(1.0f, diameter * growth * zoomScale * 1.75f);
        return bounds(framebuffer, 2.0 + 0.5 * maxPointSize);
    }
};

struct SpriteVertex
{
    MotionVertex motion;
    QVector3D seed;
    float emitter;
};

inline void packVisibleSprites(const std::vector<MotionVertex> &sprites, const std::vector<float> &seeds,
                               const ParticleBounds &bounds, std::vector<SpriteVertex> &out)
{
    out.clear();
    for (std::size_t i = 0; i < sprites.size(); ++i) {
        const auto &sprite = sprites[i];
        if (!bounds.contains(sprite.pose.position))
            continue;
        const std::size_t seed = i * 4;
        out.push_back({sprite, {seeds[seed], seeds[seed + 1], seeds[seed + 2]}, seeds[seed + 3]});
    }
}
}
