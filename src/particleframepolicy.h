#pragma once

#include "particlemotion.h"

#include <cstddef>

namespace XmbParticles
{
enum class FrameRenderMode
{
    Volumetric,
    Pseudo2D,
};

inline FrameRenderMode frameRenderMode(bool volumetricRequested, bool frameCurrent, const Frame &frame,
                                       std::size_t spriteCount, std::size_t fragmentCount)
{
    const bool frameReady = frame.sprites.size() == spriteCount
        && frame.fragments.size() == fragmentCount && frameCurrent;
    return volumetricRequested && frameReady
        ? FrameRenderMode::Volumetric : FrameRenderMode::Pseudo2D;
}
}
