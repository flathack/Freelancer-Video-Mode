#include "camera_path.h"

#include <algorithm>
#include <cmath>

namespace camera_path
{

namespace
{
    constexpr int    kFineSteps = 64;    // per segment, for the even speed
    constexpr double kTurnShare = 0.25;  // how much turning counts compared to the way
    constexpr double kEaseShare = 0.2;   // of the time, for speeding up and again for slowing down
    constexpr double kTiny      = 1e-9;

    template <size_t N>
    double Distance(const double (&a)[N], const double (&b)[N])
    {
        double sum = 0.0;
        for (size_t k = 0; k < N; ++k) sum += (a[k] - b[k]) * (a[k] - b[k]);
        return std::sqrt(sum);
    }

    double QuatAngle(const float a[4], const float b[4])
    {
        // Via the chord, because acos() is useless for the tiny angles of the fine steps
        double diff = 0.0, sum = 0.0;
        for (int k = 0; k < 4; ++k)
        {
            double d = static_cast<double>(a[k]) - b[k], s = static_cast<double>(a[k]) + b[k];
            diff += d * d;
            sum  += s * s;
        }
        return 4.0 * std::atan2(std::sqrt(std::min(diff, sum)), std::sqrt(std::max(diff, sum)));
    }

    // Slope of the curve in the middle one of three points (Catmull-Rom with uneven steps).
    // Limited by the shorter neighbour, so that the camera does not swing past a point.
    template <size_t N>
    void Tangent(const double (&a)[N], const double (&b)[N], const double (&c)[N], double before, double after,
                 double (&out)[N])
    {
        double len = 0.0;
        for (size_t k = 0; k < N; ++k)
        {
            out[k] = (b[k] - a[k]) / before - (c[k] - a[k]) / (before + after) + (c[k] - b[k]) / after;
            len += out[k] * out[k];
        }
        len = std::sqrt(len);
        double limit = 3.0 * std::min(Distance(a, b) / before, Distance(b, c) / after);
        if (len > limit)
            for (double& v : out) v *= limit / std::max(len, kTiny);
    }

    template <size_t N>
    void EndTangent(const double (&from)[N], const double (&to)[N], double step, double (&out)[N])
    {
        for (size_t k = 0; k < N; ++k) out[k] = (to[k] - from[k]) / step;
    }

    template <size_t N>
    void Hermite(const double (&a)[N], const double (&ta)[N], const double (&b)[N], const double (&tb)[N],
                 double step, double u, double (&out)[N])
    {
        double u2 = u * u, u3 = u2 * u;
        double h0 = 2 * u3 - 3 * u2 + 1, h1 = u3 - 2 * u2 + u, h2 = -2 * u3 + 3 * u2, h3 = u3 - u2;
        for (size_t k = 0; k < N; ++k)
            out[k] = h0 * a[k] + h1 * step * ta[k] + h2 * b[k] + h3 * step * tb[k];
    }
}

void Curve::Build(const std::vector<Pose>& points, bool ignoreRotation)
{
    m_points.clear();
    m_step.clear();
    m_table.clear();
    m_length = 0.f;

    for (const Pose& p : points)
    {
        Point q{};
        for (int k = 0; k < 3; ++k) q.Pos[k] = p.Pos[k];
        double dot = 0.0, len = 0.0;
        for (int k = 0; k < 4; ++k)
        {
            q.Rot[k] = p.Rot[k];
            len += q.Rot[k] * q.Rot[k];
            if (!m_points.empty()) dot += q.Rot[k] * m_points.back().Rot[k];
        }
        // q and -q are the same rotation: take the one that is the shorter way
        double scale = (dot < 0.0 ? -1.0 : 1.0) / std::max(std::sqrt(len), kTiny);
        for (double& v : q.Rot) v *= scale;
        m_points.push_back(q);
    }
    if (m_points.size() < 2) return;

    size_t segments = m_points.size() - 1;
    double way = 0.0, turn = 0.0;
    for (size_t i = 0; i < segments; ++i)
    {
        way  += Distance(m_points[i].Pos, m_points[i + 1].Pos);
        turn += 2.0 * Distance(m_points[i].Rot, m_points[i + 1].Rot);
    }
    // Turning on the spot has to take time as well, so angles count as a part of the way
    double metersPerRadian = 0.0;
    if (!ignoreRotation && turn > kTiny)
        metersPerRadian = way > 0.01 ? kTurnShare * way / turn : 1.0;

    for (size_t i = 0; i < segments; ++i)
    {
        double d = Distance(m_points[i].Pos, m_points[i + 1].Pos);
        double r = 2.0 * Distance(m_points[i].Rot, m_points[i + 1].Rot) * metersPerRadian;
        m_step.push_back(std::max(std::sqrt(std::hypot(d, r)), 1e-3));
    }

    for (size_t i = 0; i < m_points.size(); ++i)
    {
        Point& p = m_points[i];
        if (i == 0)
        {
            EndTangent(p.Pos, m_points[1].Pos, m_step[0], p.PosTangent);
            EndTangent(p.Rot, m_points[1].Rot, m_step[0], p.RotTangent);
        }
        else if (i == segments)
        {
            EndTangent(m_points[i - 1].Pos, p.Pos, m_step[i - 1], p.PosTangent);
            EndTangent(m_points[i - 1].Rot, p.Rot, m_step[i - 1], p.RotTangent);
        }
        else
        {
            Tangent(m_points[i - 1].Pos, p.Pos, m_points[i + 1].Pos, m_step[i - 1], m_step[i], p.PosTangent);
            Tangent(m_points[i - 1].Rot, p.Rot, m_points[i + 1].Rot, m_step[i - 1], m_step[i], p.RotTangent);
        }
    }

    // Walk along the curve in fine steps to know how much way lies behind each of them
    m_table.assign(segments * kFineSteps + 1, 0.0);
    double length = 0.0;
    Pose last = Evaluate(0, 0.0);
    for (size_t i = 1; i < m_table.size(); ++i)
    {
        Pose cur = Evaluate((i - 1) / kFineSteps, static_cast<double>((i - 1) % kFineSteps + 1) / kFineSteps);
        double d = std::sqrt(std::pow(cur.Pos[0] - last.Pos[0], 2) + std::pow(cur.Pos[1] - last.Pos[1], 2) +
                             std::pow(cur.Pos[2] - last.Pos[2], 2));
        m_table[i] = m_table[i - 1] + std::hypot(d, QuatAngle(last.Rot, cur.Rot) * metersPerRadian);
        length += d;
        last = cur;
    }
    m_length = static_cast<float>(length);
    double total = m_table.back();
    if (total > kTiny)
        for (double& v : m_table) v /= total;
    else
        m_table.clear(); // all points are the same
}

Pose Curve::Evaluate(size_t segment, double u) const
{
    const Point& a = m_points[segment];
    const Point& b = m_points[segment + 1];
    double pos[3], rot[4];
    Hermite(a.Pos, a.PosTangent, b.Pos, b.PosTangent, m_step[segment], u, pos);
    Hermite(a.Rot, a.RotTangent, b.Rot, b.RotTangent, m_step[segment], u, rot);
    double len = std::sqrt(rot[0] * rot[0] + rot[1] * rot[1] + rot[2] * rot[2] + rot[3] * rot[3]);
    Pose out;
    for (int k = 0; k < 3; ++k) out.Pos[k] = static_cast<float>(pos[k]);
    for (int k = 0; k < 4; ++k) out.Rot[k] = static_cast<float>(rot[k] / std::max(len, kTiny));
    return out;
}

Pose Curve::At(float share) const
{
    if (m_points.empty()) return Pose{};
    if (m_table.empty())
    {
        Pose only;
        for (int k = 0; k < 3; ++k) only.Pos[k] = static_cast<float>(m_points[0].Pos[k]);
        for (int k = 0; k < 4; ++k) only.Rot[k] = static_cast<float>(m_points[0].Rot[k]);
        return only;
    }
    double want = std::clamp(static_cast<double>(share), 0.0, 1.0);
    size_t next = std::upper_bound(m_table.begin(), m_table.end(), want) - m_table.begin();
    if (next >= m_table.size()) return Evaluate(m_points.size() - 2, 1.0);
    if (next == 0) return Evaluate(0, 0.0);
    double from = m_table[next - 1], to = m_table[next];
    double part = to > from ? (want - from) / (to - from) : 0.0;
    double fine = static_cast<double>((next - 1) % kFineSteps) + part;
    return Evaluate((next - 1) / kFineSteps, fine / kFineSteps);
}

float Ease(float t)
{
    double x = std::clamp(static_cast<double>(t), 0.0, 1.0);
    // The speed rises as a smoothstep, stays, and falls again; this is its integral
    auto ramp = [](double v) { double s = v / kEaseShare; return kEaseShare * (s * s * s - s * s * s * s / 2.0); };
    double way;
    if (x < kEaseShare)            way = ramp(x);
    else if (x > 1.0 - kEaseShare) way = 1.0 - kEaseShare - ramp(1.0 - x);
    else                           way = x - kEaseShare / 2.0;
    return static_cast<float>(way / (1.0 - kEaseShare));
}

} // namespace camera_path
