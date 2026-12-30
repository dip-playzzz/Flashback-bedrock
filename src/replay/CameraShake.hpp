// Copyright 2026 Lavish Thakur
// SPDX-License-Identifier: Apache-2.0
// Adapted from Replayplus 2.1.6 (SplineMath.cpp) for flashback-bedrock by dip-playzzz (changed).
#pragma once
#include "CameraPath.hpp"
#include <algorithm>
#include <atomic>
#include <cmath>

namespace bedrocktools::replay {

inline std::atomic<float> gShakeStrength{0.0f}; // degrees, 0 = off
inline std::atomic<float> gShakeSpeed{1.0f};    // Hz

inline float shakeNoise(double t, double seed) {
    const double a = std::sin(t + seed * 12.9898);
    const double b = std::sin(t * 2.13 + seed * 78.233) * 0.5;
    const double c = std::sin(t * 4.37 + seed * 37.719) * 0.25;
    return static_cast<float>((a + b + c) / 1.75);
}

// Driven by the replay tick, so preview and export shake the same way.
inline std::optional<CameraPose> shaken(std::optional<CameraPose> pose, double tick) {
    const float strength = gShakeStrength.load();
    if (!pose || strength <= 0.0f) return pose;
    const double phase = tick / 20.0 * gShakeSpeed.load() * 6.283185307179586;
    pose->yaw += shakeNoise(phase, 1.37) * strength;
    pose->pitch = std::clamp(pose->pitch + shakeNoise(phase, 4.91) * strength, -89.9f, 89.9f);
    pose->roll += shakeNoise(phase * 0.75, 9.23) * strength * 0.5f;
    return pose;
}

}
