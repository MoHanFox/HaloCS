//
// Created by MOHAN on 2026/12/6.
//

#ifndef HALOFORCS2_MATH_H
#define HALOFORCS2_MATH_H

#include <cmath>

// 三维坐标，够用就行
struct Vec3 {
    float x, y, z;
};

inline constexpr float kDegPerRad = 57.2957795f;
inline constexpr float kRadPerDeg = 0.0174532924f;

// 玩家眼睛 / 头部的近似高度（相对脚底）
inline constexpr float kEyeHeight = 64.0f;
inline constexpr float kHeadHeight = 66.0f;

// 把角度折算到 [-180, 180]
inline float NormalizeYaw(float yaw) {
    while (yaw > 180.0f) { yaw -= 360.0f; }
    while (yaw < -180.0f) { yaw += 360.0f; }
    return yaw;
}

// 把两个 yaw 的差折算到 [-180, 180]，否则从 179 到 -179 会转一大圈
inline float YawDelta(float from, float to) {
    return NormalizeYaw(to - from);
}

// 眼睛 -> 目标 的角度（Source 约定：pitch 向下为正，yaw 逆时针为正）
inline void AngleTo(const Vec3& eye, const Vec3& target, float& pitch, float& yaw) {
    const float dx = target.x - eye.x;
    const float dy = target.y - eye.y;
    const float dz = target.z - eye.z;

    const float horizontal = std::sqrt(dx * dx + dy * dy);

    pitch = -std::atan2(dz, horizontal) * kDegPerRad;
    yaw = std::atan2(dy, dx) * kDegPerRad;
}

#endif //HALOFORCS2_MATH_H
