#pragma once

#include "splinetexture.h"

#include <QOpenGLContext>
#include <QPointer>
#include <memory>
#include <mutex>

namespace XmbSpline
{
struct TextureFrame
{
    QPointer<QOpenGLContext> context;
    GLuint texture = 0;
    float flow = 0;
    bool gpu = false;
    bool valid = false;

    bool matches(const QOpenGLContext *current, float phase, bool gpuPath) const
    {
        return valid && current && context == current && flow == phase && gpu == gpuPath;
    }
};

inline auto &recentTextures()
{
    // The texture owner and the consumer use the same GL command stream.
    // Keep weak references so the renderer remains responsible for cleanup.
    static thread_local std::array<std::weak_ptr<TextureFrame>, 2> frames;
    return frames;
}

inline GLuint reusableTexture(const QOpenGLContext *context, float flow, bool gpu)
{
    const auto frame = recentTextures()[gpu].lock();
    return frame && frame->matches(context, flow, gpu) ? frame->texture : 0;
}

inline std::shared_ptr<const Texture> sharedCpuTexture(float flow)
{
    struct Frame {
        explicit Frame(float phase) : flow(phase) {}
        const float flow;
        Texture texture;
        std::once_flag ready;
    };
    static std::mutex mutex;
    static std::shared_ptr<Frame> recent;
    std::shared_ptr<Frame> frame;
    {
        std::lock_guard lock(mutex);
        if (!recent || recent->flow != flow)
            recent = std::make_shared<Frame>(flow);
        frame = recent;
    }

    // Only consumers of this phase wait for its generation. A different phase
    // can replace the cache entry without invalidating existing consumers.
    std::call_once(frame->ready, [&] { generate(flow, frame->texture.data()); });
    return {frame, &frame->texture};
}
}
