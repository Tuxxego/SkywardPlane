#pragma once
#include <algorithm>
#include <cmath>

namespace skyward {
inline constexpr float default_threshold = 800.0f;
inline constexpr float max_climb = 45.0f;
inline constexpr float acceleration = 18.0f;

// Returns the corrected vertical speed. Preserve descent and level flight
// whenever the aircraft is not pitched upward.
inline float climb_velocity(float vx, float vy, float vz, float forward_z, double dt) noexcept
{
    if (!std::isfinite(vx) || !std::isfinite(vy) || !std::isfinite(vz) ||
        !std::isfinite(forward_z) || !std::isfinite(dt) || dt <= 0.0 || forward_z <= 0.04f)
        return vz;
    const float desired = std::clamp(std::hypot(vx, vy) * forward_z, 0.0f, max_climb);
    if (vz >= desired) return vz;
    return std::min(desired, vz + acceleration * static_cast<float>(std::min(dt, 0.05)));
}
}
