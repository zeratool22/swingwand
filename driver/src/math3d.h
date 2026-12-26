#pragma once
#include <cmath>

struct Vec3 {
    double x = 0, y = 0, z = 0;
};

struct Quat {
    double w = 1, x = 0, y = 0, z = 0;
};

inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(Vec3 a, double s) { return {a.x * s, a.y * s, a.z * s}; }

inline Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

inline Quat operator*(Quat a, Quat b) {
    return {a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z,
            a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
            a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w};
}

inline Quat conj(Quat q) { return {q.w, -q.x, -q.y, -q.z}; }

inline Vec3 rotate(Quat q, Vec3 v) {
    Quat p = q * Quat{0, v.x, v.y, v.z} * conj(q);
    return {p.x, p.y, p.z};
}

inline Quat aboutX(double a) { return {std::cos(a / 2), std::sin(a / 2), 0, 0}; }
inline Quat aboutY(double a) { return {std::cos(a / 2), 0, std::sin(a / 2), 0}; }
