#pragma once

// Rotation helpers. Matrices are row-major 3x3 with the axes in the columns (right, up, back),
// quaternions are w, x, y, z.

#include <cmath>

namespace rotation
{

inline void MatToQuat(const float M[9], float Q[4])
{
    float Tr = M[0] + M[4] + M[8];
    if (Tr > 0.0f)
    {
        float S = std::sqrt(Tr + 1.0f) * 2.0f;
        Q[0] = 0.25f * S;
        Q[1] = (M[7] - M[5]) / S;
        Q[2] = (M[2] - M[6]) / S;
        Q[3] = (M[3] - M[1]) / S;
    }
    else if (M[0] > M[4] && M[0] > M[8])
    {
        float S = std::sqrt(1.0f + M[0] - M[4] - M[8]) * 2.0f;
        Q[0] = (M[7] - M[5]) / S;
        Q[1] = 0.25f * S;
        Q[2] = (M[1] + M[3]) / S;
        Q[3] = (M[2] + M[6]) / S;
    }
    else if (M[4] > M[8])
    {
        float S = std::sqrt(1.0f + M[4] - M[0] - M[8]) * 2.0f;
        Q[0] = (M[2] - M[6]) / S;
        Q[1] = (M[1] + M[3]) / S;
        Q[2] = 0.25f * S;
        Q[3] = (M[5] + M[7]) / S;
    }
    else
    {
        float S = std::sqrt(1.0f + M[8] - M[0] - M[4]) * 2.0f;
        Q[0] = (M[3] - M[1]) / S;
        Q[1] = (M[2] + M[6]) / S;
        Q[2] = (M[5] + M[7]) / S;
        Q[3] = 0.25f * S;
    }
}

inline void QuatToMat(const float Q[4], float M[9])
{
    float W = Q[0], X = Q[1], Y = Q[2], Z = Q[3];
    M[0] = 1.f - 2.f * (Y * Y + Z * Z);
    M[1] = 2.f * (X * Y - Z * W);
    M[2] = 2.f * (X * Z + Y * W);
    M[3] = 2.f * (X * Y + Z * W);
    M[4] = 1.f - 2.f * (X * X + Z * Z);
    M[5] = 2.f * (Y * Z - X * W);
    M[6] = 2.f * (X * Z - Y * W);
    M[7] = 2.f * (Y * Z + X * W);
    M[8] = 1.f - 2.f * (X * X + Y * Y);
}

inline void Slerp(const float A[4], const float B0[4], float T, float Out[4])
{
    float B[4] = {B0[0], B0[1], B0[2], B0[3]};
    float D = A[0] * B[0] + A[1] * B[1] + A[2] * B[2] + A[3] * B[3];
    if (D < 0.0f)
    {
        D = -D;
        for (float& v : B) v = -v;
    }
    if (D > 1.0f) D = 1.0f;
    float Wa = 1.0f - T, Wb = T;
    if (D < 0.9995f)
    {
        float Th = std::acos(D);
        float S  = std::sin(Th);
        if (S > 1e-6f)
        {
            Wa = std::sin((1.0f - T) * Th) / S;
            Wb = std::sin(T * Th) / S;
        }
    }
    float R[4];
    float L = 0.0f;
    for (int k = 0; k < 4; ++k)
    {
        R[k] = A[k] * Wa + B[k] * Wb;
        L += R[k] * R[k];
    }
    L = std::sqrt(L);
    float inv = (L > 1e-6f) ? (1.0f / L) : 1.0f;
    for (int k = 0; k < 4; ++k) Out[k] = R[k] * inv;
}

// Out = A * B: first B, then A. Out may be A or B.
inline void Multiply(const float A[4], const float B[4], float Out[4])
{
    float R[4] = {
        A[0] * B[0] - A[1] * B[1] - A[2] * B[2] - A[3] * B[3],
        A[0] * B[1] + A[1] * B[0] + A[2] * B[3] - A[3] * B[2],
        A[0] * B[2] - A[1] * B[3] + A[2] * B[0] + A[3] * B[1],
        A[0] * B[3] + A[1] * B[2] - A[2] * B[1] + A[3] * B[0]};
    for (int k = 0; k < 4; ++k) Out[k] = R[k];
}

inline void Conjugate(const float Q[4], float Out[4])
{
    Out[0] = Q[0];
    for (int k = 1; k < 4; ++k) Out[k] = -Q[k];
}

inline void Rotate(const float Q[4], const float V[3], float Out[3])
{
    float M[9];
    QuatToMat(Q, M);
    float R[3];
    for (int i = 0; i < 3; ++i)
        R[i] = M[i * 3] * V[0] + M[i * 3 + 1] * V[1] + M[i * 3 + 2] * V[2];
    for (int i = 0; i < 3; ++i) Out[i] = R[i];
}

// Rotation of a camera that looks along Dir. Up is only a wish: false if both point the same way.
inline bool LookAlong(const float Dir[3], const float Up[3], float Q[4])
{
    float Len = std::sqrt(Dir[0] * Dir[0] + Dir[1] * Dir[1] + Dir[2] * Dir[2]);
    if (Len < 1e-4f) return false;
    float B[3] = {-Dir[0] / Len, -Dir[1] / Len, -Dir[2] / Len};
    float R[3] = {Up[1] * B[2] - Up[2] * B[1], Up[2] * B[0] - Up[0] * B[2], Up[0] * B[1] - Up[1] * B[0]};
    float Lr = std::sqrt(R[0] * R[0] + R[1] * R[1] + R[2] * R[2]);
    if (Lr < 1e-2f) return false;
    for (float& v : R) v /= Lr;
    float U[3] = {B[1] * R[2] - B[2] * R[1], B[2] * R[0] - B[0] * R[2], B[0] * R[1] - B[1] * R[0]};
    float M[9];
    for (int i = 0; i < 3; ++i)
    {
        M[i * 3]     = R[i];
        M[i * 3 + 1] = U[i];
        M[i * 3 + 2] = B[i];
    }
    MatToQuat(M, Q);
    return true;
}

// Like LookAlong, but a continuous movement: exactly above or below its target a camera has no
// "up", and it would flip over within one frame. Here it tilts back by at most MaxRoll (radians)
// per call. Prev is the rotation of the last call and may be the same as Out.
inline void LookAlongSmooth(const float Dir[3], const float Up[3], const float Prev[4], float MaxRoll, float Out[4])
{
    const float Forward[3] = {0.f, 0.f, -1.f};
    float From[3];
    Rotate(Prev, Forward, From);
    float Len = std::sqrt(Dir[0] * Dir[0] + Dir[1] * Dir[1] + Dir[2] * Dir[2]);
    float Turned[4] = {Prev[0], Prev[1], Prev[2], Prev[3]};
    if (Len >= 1e-4f)
    {
        // Shortest turn from the old to the new direction, without any tilting
        float To[3] = {Dir[0] / Len, Dir[1] / Len, Dir[2] / Len};
        float Turn[4] = {1.f + From[0] * To[0] + From[1] * To[1] + From[2] * To[2],
                         From[1] * To[2] - From[2] * To[1], From[2] * To[0] - From[0] * To[2],
                         From[0] * To[1] - From[1] * To[0]};
        float L = std::sqrt(Turn[0] * Turn[0] + Turn[1] * Turn[1] + Turn[2] * Turn[2] + Turn[3] * Turn[3]);
        if (L > 1e-3f)
        {
            for (float& v : Turn) v /= L;
            Multiply(Turn, Prev, Turned);
        }
        else if (LookAlong(Dir, Up, Turned)) // straight backwards: a cut anyway
        {
            for (int k = 0; k < 4; ++k) Out[k] = Turned[k];
            return;
        }
    }
    float Level[4];
    if (LookAlong(Dir, Up, Level))
    {
        float Back[4], Roll[4];
        Conjugate(Turned, Back);
        Multiply(Back, Level, Roll); // differs only by a turn around the view axis
        float Angle = 2.f * std::atan2(Roll[3], Roll[0]);
        if (Angle > 3.14159265f) Angle -= 6.28318531f;
        if (Angle < -3.14159265f) Angle += 6.28318531f;
        if (Angle > MaxRoll) Angle = MaxRoll;
        if (Angle < -MaxRoll) Angle = -MaxRoll;
        const float Tilt[4] = {std::cos(Angle / 2.f), 0.f, 0.f, std::sin(Angle / 2.f)};
        Multiply(Turned, Tilt, Turned);
    }
    float L = std::sqrt(Turned[0] * Turned[0] + Turned[1] * Turned[1] + Turned[2] * Turned[2] + Turned[3] * Turned[3]);
    for (int k = 0; k < 4; ++k) Out[k] = Turned[k] / L;
}

} // namespace rotation
