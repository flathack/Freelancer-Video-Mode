#pragma once

// A camera flown by hand. Knows nothing about the game: gets input, returns a pose.

#include "camera_path.h"

namespace free_camera
{

struct Input
{
    float Forward   = 0.f; // -1..1, relative to the view
    float Right     = 0.f;
    float Up        = 0.f;
    float Roll      = 0.f; // -1..1, positive tilts the camera to the right
    float LookRight = 0.f; // mouse movement in pixels
    float LookDown  = 0.f;
    bool  Fast      = false;
};

class Camera
{
public:
    void Reset(const camera_path::Pose& pose, bool levelHorizon);
    // response: how fast the camera follows the input, 0 = at once
    void Update(const Input& in, float dt, float response);
    void ChangeSpeed(int notches);
    void MoveTo(const float pos[3]);
    void Aim(const float rot[4]); // look somewhere else, from now on input is relative to that

    camera_path::Pose Get() const { return m_pose; }
    float Speed() const { return m_speed; } // m/s

private:
    camera_path::Pose m_pose;
    float m_yaw      = 0.f, m_pitch     = 0.f, m_roll     = 0.f; // where the input wants to look
    float m_velocity[3] = {0.f, 0.f, 0.f};
    float m_speed    = 100.f;
};

} // namespace free_camera
