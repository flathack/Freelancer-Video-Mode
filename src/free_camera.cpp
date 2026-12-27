#include "free_camera.h"
#include "rotation.h"

#include <algorithm>
#include <cmath>

namespace free_camera
{

namespace
{
    constexpr float kRadPerPixel = 0.0022f;
    constexpr float kRollSpeed   = 0.7f;   // rad/s
    constexpr float kMaxPitch    = 1.553f; // 89 degrees
    constexpr float kFastFactor  = 4.f;
    constexpr float kMinSpeed    = 2.f;
    constexpr float kMaxSpeed    = 5000.f;
    constexpr float kSpeedStep   = 1.25f;

    void AnglesToQuat(float yaw, float pitch, float roll, float out[4])
    {
        const float y[4] = {std::cos(yaw / 2), 0.f, std::sin(yaw / 2), 0.f};
        const float p[4] = {std::cos(pitch / 2), std::sin(pitch / 2), 0.f, 0.f};
        const float r[4] = {std::cos(roll / 2), 0.f, 0.f, std::sin(roll / 2)};
        rotation::Multiply(y, p, out);
        rotation::Multiply(out, r, out);
    }

    float Follow(float response, float dt)
    {
        return response > 0.f ? 1.f - std::exp(-response * dt) : 1.f;
    }
}

void Camera::Reset(const camera_path::Pose& pose, bool levelHorizon)
{
    m_pose = pose;
    Aim(pose.Rot);
    if (levelHorizon)
    {
        m_roll = 0.f;
        AnglesToQuat(m_yaw, m_pitch, m_roll, m_pose.Rot);
    }
    for (float& v : m_velocity) v = 0.f;
}

void Camera::Aim(const float rot[4])
{
    float m[9];
    rotation::QuatToMat(rot, m);
    m_yaw   = std::atan2(m[2], m[8]);
    m_pitch = std::asin(std::clamp(-m[5], -1.f, 1.f));
    m_roll  = std::atan2(m[3], m[4]);
    for (int k = 0; k < 4; ++k) m_pose.Rot[k] = rot[k];
}

void Camera::Update(const Input& in, float dt, float response)
{
    dt = std::clamp(dt, 0.f, 0.1f);

    m_yaw  -= in.LookRight * kRadPerPixel;
    m_pitch = std::clamp(m_pitch - in.LookDown * kRadPerPixel, -kMaxPitch, kMaxPitch);
    m_roll -= in.Roll * kRollSpeed * dt;
    float want[4];
    AnglesToQuat(m_yaw, m_pitch, m_roll, want);
    rotation::Slerp(m_pose.Rot, want, Follow(response, dt), m_pose.Rot);

    float move[3] = {in.Right, in.Up, -in.Forward};
    float len = std::sqrt(move[0] * move[0] + move[1] * move[1] + move[2] * move[2]);
    float speed = m_speed * (in.Fast ? kFastFactor : 1.f) / std::max(len, 1.f);
    rotation::Rotate(m_pose.Rot, move, move);
    float follow = Follow(response, dt);
    for (int k = 0; k < 3; ++k)
    {
        m_velocity[k] += (move[k] * speed - m_velocity[k]) * follow;
        m_pose.Pos[k] += m_velocity[k] * dt;
    }
}

void Camera::ChangeSpeed(int notches)
{
    m_speed = std::clamp(m_speed * std::pow(kSpeedStep, static_cast<float>(std::clamp(notches, -100, 100))),
                         kMinSpeed, kMaxSpeed);
}

void Camera::MoveTo(const float pos[3])
{
    for (int k = 0; k < 3; ++k) m_pose.Pos[k] = pos[k];
}

} // namespace free_camera
