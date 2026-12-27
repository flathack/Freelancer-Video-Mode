// Host test: g++ -std=c++17 -Isrc tests/camera_path_test.cpp src/camera_path.cpp src/free_camera.cpp
#include "camera_path.h"
#include "free_camera.h"
#include "rotation.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>

using namespace camera_path;

static int g_failed = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); ++g_failed; } } while (0)

static Pose Make(float x, float y, float z, float yaw = 0.f, float pitch = 0.f)
{
    Pose p;
    p.Pos[0] = x; p.Pos[1] = y; p.Pos[2] = z;
    float a[4] = {std::cos(yaw / 2), 0, std::sin(yaw / 2), 0}, b[4] = {std::cos(pitch / 2), std::sin(pitch / 2), 0, 0};
    rotation::Multiply(a, b, p.Rot);
    return p;
}

static float Dist(const Pose& a, const Pose& b)
{
    return std::sqrt(std::pow(a.Pos[0] - b.Pos[0], 2.f) + std::pow(a.Pos[1] - b.Pos[1], 2.f) + std::pow(a.Pos[2] - b.Pos[2], 2.f));
}

static float Turn(const Pose& a, const Pose& b)
{
    float d = 0, s = 0;
    for (int k = 0; k < 4; ++k) { d += std::pow(a.Rot[k] - b.Rot[k], 2.f); s += std::pow(a.Rot[k] + b.Rot[k], 2.f); }
    return 4 * std::asin(std::min(1.f, std::sqrt(std::min(d, s)) / 2));
}

static bool Finite(const Pose& p)
{
    for (float v : p.Pos) if (!std::isfinite(v)) return false;
    float l = 0;
    for (float v : p.Rot) l += v * v;
    return std::fabs(l - 1.f) < 1e-4f;
}

// The curve runs through every point
static void CheckPasses(const Curve& c, const std::vector<Pose>& pts, float tol)
{
    for (const Pose& p : pts)
    {
        float best = 1e9f;
        for (int i = 0; i <= 20000; ++i)
        {
            Pose q = c.At(i / 20000.f);
            best = std::min(best, Dist(p, q) + Turn(p, q));
        }
        CHECK(best < tol);
    }
}

int main()
{
    Curve c;
    c.Build({}, false);
    CHECK(c.Empty());
    CHECK(Finite(c.At(0.5f)));

    c.Build({Make(5, 6, 7, 1.f)}, false);
    CHECK(!c.Empty() && Dist(c.At(0.7f), Make(5, 6, 7)) == 0.f && Turn(c.At(0.f), Make(0, 0, 0, 1.f)) < 1e-3f);

    c.Build({Make(5, 6, 7), Make(5, 6, 7), Make(5, 6, 7)}, false); // the same point several times
    CHECK(Finite(c.At(0.f)) && Finite(c.At(0.5f)) && Finite(c.At(1.f)));

    // Straight line: even speed, exact ends
    c.Build({Make(0, 0, 0), Make(100, 0, 0), Make(1000, 0, 0)}, false);
    CHECK(std::fabs(c.Length() - 1000.f) < 0.5f);
    for (int i = 0; i <= 10; ++i) CHECK(std::fabs(c.At(i / 10.f).Pos[0] - i * 100.f) < 1.f);

    // Pan on the spot
    c.Build({Make(9, 9, 9, 0.f), Make(9, 9, 9, 1.f), Make(9, 9, 9, 1.5f)}, false);
    CHECK(Dist(c.At(0.5f), Make(9, 9, 9)) < 1e-3f);
    CHECK(std::fabs(Turn(c.At(0.f), c.At(0.5f)) - 0.75f) < 0.02f);

    // Drive, turn on the spot, drive on: must stay on the spot meanwhile
    {
        std::vector<Pose> p{Make(0, 0, 0), Make(100, 0, 0), Make(100, 0, 0, 1.5f), Make(100, 0, 100, 1.5f)};
        c.Build(p, false);
        CheckPasses(c, p, 0.2f);
        float overshoot = 0.f;
        for (int i = 0; i <= 1000; ++i) overshoot = std::max(overshoot, c.At(i / 1000.f).Pos[0] - 100.f);
        CHECK(overshoot < 0.01f);
    }

    // Random paths: through all points, no jumps, even speed, far away from the origin as well
    std::mt19937 rng(7);
    std::uniform_real_distribution<float> R(-1.f, 1.f);
    for (int run = 0; run < 60; ++run)
    {
        std::vector<Pose> p;
        int n = 2 + run % 9;
        float size = run % 3 == 0 ? 20.f : 800.f, far = run % 2 ? 60000.f : 0.f;
        for (int i = 0; i < n; ++i)
            p.push_back(Make(far + R(rng) * size, R(rng) * size, -far + R(rng) * size, R(rng) * 3.f, R(rng) * 1.2f));
        if (run % 5 == 0) for (float& v : p.back().Rot) v = -v; // the same rotation with the other sign
        bool ignore = run % 4 == 0;
        c.Build(p, ignore);
        CheckPasses(c, p, size * 0.01f + 0.02f);
        const int kFrames = 3000;
        float worst = 0.f, sum = 0.f, worstTurn = 0.f;
        Pose last = c.At(0.f);
        for (int i = 1; i <= kFrames; ++i)
        {
            Pose q = c.At(static_cast<float>(i) / kFrames);
            CHECK(Finite(q));
            worst = std::max(worst, Dist(q, last));
            worstTurn = std::max(worstTurn, Turn(q, last));
            sum += Dist(q, last);
            last = q;
        }
        CHECK(std::fabs(sum - c.Length()) < c.Length() * 0.01f + 0.5f);
        if (ignore) CHECK(worst < c.Length() / kFrames * 1.1f + 0.02f);
        CHECK(worst < c.Length() / kFrames * 1.7f + 0.02f);
        CHECK(worstTurn < 0.1f);
        CHECK(Dist(c.At(0.f), p.front()) < 0.02f && Dist(c.At(1.f), p.back()) < 0.02f);
    }

    // Ease: from 0 to 1, always forward, standing still at both ends
    CHECK(Ease(0.f) == 0.f && std::fabs(Ease(1.f) - 1.f) < 1e-6f && std::fabs(Ease(0.5f) - 0.5f) < 1e-6f);
    for (int i = 1; i <= 1000; ++i) CHECK(Ease(i / 1000.f) >= Ease((i - 1) / 1000.f));
    for (int i = 1; i <= 1000; ++i) CHECK(Ease(i / 1000.f) - Ease((i - 1) / 1000.f) < 0.0014f);
    CHECK(Ease(0.01f) < 0.0005f && Ease(0.99f) > 0.9995f);
    CHECK(Ease(-1.f) == 0.f && std::fabs(Ease(2.f) - 1.f) < 1e-6f);

    // Look along a direction
    {
        float dir[3] = {3, 1, -2}, up[3] = {0, 1, 0}, q[4], m[9], fwd[3] = {0, 0, -1}, out[3];
        CHECK(rotation::LookAlong(dir, up, q));
        rotation::Rotate(q, fwd, out);
        float l = std::sqrt(14.f);
        for (int k = 0; k < 3; ++k) CHECK(std::fabs(out[k] - dir[k] / l) < 1e-5f);
        rotation::QuatToMat(q, m);
        CHECK(std::fabs(m[3]) < 1e-5f && m[4] > 0.f); // level horizon, not upside down
        CHECK(!rotation::LookAlong(up, up, q));
    }

    // Following a target while flying right over it: always aimed, no jump, level again afterwards
    for (float side : {0.f, 0.3f, 20.f})
    {
        const float up[3] = {0, 1, 0}, fwd[3] = {0, 0, -1}, step = 2.5f / 60.f;
        float q[4], last[4], out[3], worst = 0.f;
        for (int i = 0; i <= 600; ++i)
        {
            float z = 60.f - i * 0.2f;
            float dir[3] = {-side, -40.f, -z}, len = std::sqrt(side * side + 1600.f + z * z);
            if (i == 0) CHECK(rotation::LookAlong(dir, up, q));
            Pose a, b;
            std::copy(q, q + 4, a.Rot);
            rotation::LookAlongSmooth(dir, up, q, step, q);
            std::copy(q, q + 4, b.Rot);
            worst = std::max(worst, Turn(a, b));
            rotation::Rotate(q, fwd, out);
            for (int k = 0; k < 3; ++k) CHECK(std::fabs(out[k] - dir[k] / len) < 1e-3f);
        }
        CHECK(worst < step + 0.02f);
        const float dir[3] = {-side, -40.f, 60.f};
        CHECK(rotation::LookAlong(dir, up, last));
        Pose a, b;
        std::copy(q, q + 4, a.Rot);
        std::copy(last, last + 4, b.Rot);
        CHECK(Turn(a, b) < 0.01f);
    }

    // Free camera
    {
        free_camera::Camera cam;
        Pose start = Make(10, 20, 30, 0.7f, -0.3f);
        cam.Reset(start, false);
        CHECK(Dist(cam.Get(), start) == 0.f && Turn(cam.Get(), start) < 1e-3f);

        free_camera::Input in;
        in.Forward = 1.f;
        for (int i = 0; i < 300; ++i) cam.Update(in, 1.f / 60.f, 7.f);
        Pose p = cam.Get();
        float fwd[3] = {0, 0, -1}, dir[3];
        rotation::Rotate(start.Rot, fwd, dir);
        float along = 0.f;
        for (int k = 0; k < 3; ++k) along += (p.Pos[k] - start.Pos[k]) * dir[k];
        CHECK(std::fabs(along - Dist(p, start)) < 0.5f);          // straight ahead
        CHECK(along > cam.Speed() * 4.5f && along < cam.Speed() * 5.f);
        CHECK(Turn(p, start) < 1e-3f);

        in = {};
        for (int i = 0; i < 300; ++i) cam.Update(in, 1.f / 60.f, 7.f);
        Pose stop = cam.Get();
        cam.Update(in, 1.f / 60.f, 7.f);
        CHECK(Dist(cam.Get(), stop) < 1e-3f);                     // comes to rest

        cam.Reset(Make(0, 0, 0), true);
        in = {};
        in.LookRight = 100.f;
        cam.Update(in, 1.f / 60.f, 0.f);
        rotation::Rotate(cam.Get().Rot, fwd, dir);
        CHECK(dir[0] > 0.1f && std::fabs(dir[1]) < 1e-4f);        // mouse right looks right
        in = {};
        in.LookDown = 50.f;
        cam.Update(in, 1.f / 60.f, 0.f);
        rotation::Rotate(cam.Get().Rot, fwd, dir);
        CHECK(dir[1] < -0.05f);                                   // mouse down looks down
        in.LookDown = 100000.f;
        cam.Update(in, 1.f / 60.f, 0.f);
        rotation::Rotate(cam.Get().Rot, fwd, dir);
        CHECK(dir[1] < -0.99f && dir[1] > -1.f);                  // never over the pole

        float before = cam.Speed();
        cam.ChangeSpeed(3);
        CHECK(cam.Speed() > before);
        cam.ChangeSpeed(-1000);
        CHECK(cam.Speed() >= 1.f);
        cam.ChangeSpeed(1000);
        CHECK(cam.Speed() <= 5000.f);
    }

    std::printf(g_failed ? "%d checks failed\n" : "all checks passed\n", g_failed);
    return g_failed != 0;
}
