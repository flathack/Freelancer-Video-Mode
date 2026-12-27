#pragma once

// A camera path: a smooth curve through the points the user has set. Knows nothing about the game.

#include <cstddef>
#include <vector>

namespace camera_path
{

struct Pose
{
    float Pos[3] = {0.f, 0.f, 0.f};
    float Rot[4] = {1.f, 0.f, 0.f, 0.f}; // w, x, y, z
};

class Curve
{
public:
    // ignoreRotation: the camera is aimed at something else, only the way counts for the speed.
    void Build(const std::vector<Pose>& points, bool ignoreRotation);

    bool  Empty() const { return m_points.empty(); }
    float Length() const { return m_length; } // meters

    // share 0..1 of the way. Equal steps in share give an even movement, whatever the
    // distance between the points is.
    Pose At(float share) const;

private:
    struct Point
    {
        double Pos[3];
        double Rot[4];
        double PosTangent[3];
        double RotTangent[4];
    };

    Pose Evaluate(size_t segment, double u) const;

    std::vector<Point>  m_points;
    std::vector<double> m_step;  // curve parameter from one point to the next
    std::vector<double> m_table; // way covered after each fine step, 0..1
    float m_length = 0.f;
};

// Soft start and stop: elapsed share of the time -> share of the way.
float Ease(float t);

} // namespace camera_path
