// Vektör, kuaterniyon ve matris yardımcıları. Koordinatlar: x saha boyu, z saha eni, y yukarı.
#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>

constexpr float PI = 3.14159265358979f;
constexpr float TAU = 6.28318530717959f;
constexpr float DEG = PI / 180.0f;

inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
inline float saturate(float v) { return clampf(v, 0.0f, 1.0f); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline float smooth01(float t) { t = saturate(t); return t * t * (3.0f - 2.0f * t); }
inline float smoothstepf(float a, float b, float x) { return smooth01((x - a) / (b - a)); }
inline float signf(float v) { return v < 0 ? -1.0f : 1.0f; }
inline float wrapAngle(float a) { while (a > PI) a -= TAU; while (a < -PI) a += TAU; return a; }
// Üstel yumuşatma: kare hızından bağımsız
inline float damp(float cur, float target, float rate, float dt) { return lerpf(cur, target, 1.0f - std::exp(-rate * dt)); }

struct vec2 {
    float x = 0, y = 0;
    vec2() {}
    vec2(float x_, float y_) : x(x_), y(y_) {}
    vec2 operator+(vec2 o) const { return {x + o.x, y + o.y}; }
    vec2 operator-(vec2 o) const { return {x - o.x, y - o.y}; }
    vec2 operator*(float s) const { return {x * s, y * s}; }
    vec2 operator/(float s) const { return {x / s, y / s}; }
    vec2 operator-() const { return {-x, -y}; }
    vec2& operator+=(vec2 o) { x += o.x; y += o.y; return *this; }
    vec2& operator-=(vec2 o) { x -= o.x; y -= o.y; return *this; }
    vec2& operator*=(float s) { x *= s; y *= s; return *this; }
};
inline float dot(vec2 a, vec2 b) { return a.x * b.x + a.y * b.y; }
inline float cross(vec2 a, vec2 b) { return a.x * b.y - a.y * b.x; }
inline float length(vec2 a) { return std::sqrt(dot(a, a)); }
inline float length2(vec2 a) { return dot(a, a); }
inline vec2 normalize(vec2 a) { float l = length(a); return l > 1e-6f ? a / l : vec2(1, 0); }
inline vec2 perp(vec2 a) { return {-a.y, a.x}; }
inline vec2 lerp(vec2 a, vec2 b, float t) { return a + (b - a) * t; }
inline vec2 dirFromAngle(float a) { return {std::cos(a), std::sin(a)}; }
inline float angleOf(vec2 d) { return std::atan2(d.y, d.x); }
inline vec2 clampLen(vec2 v, float m) { float l = length(v); return l > m && l > 0 ? v * (m / l) : v; }

struct vec3 {
    float x = 0, y = 0, z = 0;
    vec3() {}
    vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
    explicit vec3(float s) : x(s), y(s), z(s) {}
    vec3 operator+(vec3 o) const { return {x + o.x, y + o.y, z + o.z}; }
    vec3 operator-(vec3 o) const { return {x - o.x, y - o.y, z - o.z}; }
    vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    vec3 operator*(vec3 o) const { return {x * o.x, y * o.y, z * o.z}; }
    vec3 operator/(float s) const { return {x / s, y / s, z / s}; }
    vec3 operator-() const { return {-x, -y, -z}; }
    vec3& operator+=(vec3 o) { x += o.x; y += o.y; z += o.z; return *this; }
    vec3& operator-=(vec3 o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    vec3& operator*=(float s) { x *= s; y *= s; z *= s; return *this; }
    float& operator[](int i) { return (&x)[i]; }
    float operator[](int i) const { return (&x)[i]; }
};
inline float dot(vec3 a, vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline vec3 cross(vec3 a, vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float length(vec3 a) { return std::sqrt(dot(a, a)); }
inline float length2(vec3 a) { return dot(a, a); }
inline vec3 normalize(vec3 a) { float l = length(a); return l > 1e-7f ? a / l : vec3(0, 1, 0); }
inline vec3 lerp(vec3 a, vec3 b, float t) { return a + (b - a) * t; }
inline vec2 xz(vec3 v) { return {v.x, v.z}; }
inline vec3 fromXZ(vec2 v, float y = 0) { return {v.x, y, v.y}; }

struct vec4 {
    float x = 0, y = 0, z = 0, w = 0;
    vec4() {}
    vec4(float x_, float y_, float z_, float w_) : x(x_), y(y_), z(z_), w(w_) {}
    vec4(vec3 v, float w_) : x(v.x), y(v.y), z(v.z), w(w_) {}
    vec3 xyz() const { return {x, y, z}; }
};

struct quat {
    float x = 0, y = 0, z = 0, w = 1;
    quat() {}
    quat(float x_, float y_, float z_, float w_) : x(x_), y(y_), z(z_), w(w_) {}
    static quat axisAngle(vec3 axis, float a) {
        axis = normalize(axis);
        float s = std::sin(a * 0.5f);
        return {axis.x * s, axis.y * s, axis.z * s, std::cos(a * 0.5f)};
    }
    quat operator*(const quat& b) const {
        return {w * b.x + x * b.w + y * b.z - z * b.y,
                w * b.y - x * b.z + y * b.w + z * b.x,
                w * b.z + x * b.y - y * b.x + z * b.w,
                w * b.w - x * b.x - y * b.y - z * b.z};
    }
    quat conj() const { return {-x, -y, -z, w}; }
    vec3 rotate(vec3 v) const {
        vec3 u(x, y, z);
        vec3 t = cross(u, v) * 2.0f;
        return v + t * w + cross(u, t);
    }
};
inline float dot(quat a, quat b) { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }
inline quat normalize(quat q) {
    float l = std::sqrt(dot(q, q));
    if (l < 1e-8f) return quat();
    return {q.x / l, q.y / l, q.z / l, q.w / l};
}
// Normalize edilmiş doğrusal karışım (kısa yol)
inline quat nlerp(quat a, quat b, float t) {
    if (dot(a, b) < 0) b = {-b.x, -b.y, -b.z, -b.w};
    return normalize(quat(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t));
}
inline quat slerp(quat a, quat b, float t) {
    float d = dot(a, b);
    if (d < 0) { b = {-b.x, -b.y, -b.z, -b.w}; d = -d; }
    if (d > 0.9995f) return nlerp(a, b, t);
    float th = std::acos(d), s = std::sin(th);
    float wa = std::sin((1 - t) * th) / s, wb = std::sin(t * th) / s;
    return {a.x * wa + b.x * wb, a.y * wa + b.y * wb, a.z * wa + b.z * wb, a.w * wa + b.w * wb};
}
// a yönünü b yönüne çeviren en kısa dönüş
inline quat fromTo(vec3 a, vec3 b) {
    a = normalize(a); b = normalize(b);
    float d = dot(a, b);
    if (d > 0.99999f) return quat();
    if (d < -0.99999f) {
        vec3 ax = cross(vec3(1, 0, 0), a);
        if (length2(ax) < 1e-6f) ax = cross(vec3(0, 0, 1), a);
        return quat::axisAngle(ax, PI);
    }
    vec3 c = cross(a, b);
    return normalize(quat(c.x, c.y, c.z, 1.0f + d));
}
inline quat yawQuat(float a) { return quat::axisAngle(vec3(0, 1, 0), a); }

// Sütun-ana 4x4 matris (OpenGL düzeni): m[c*4+r]
struct mat4 {
    float m[16];
    mat4() { for (int i = 0; i < 16; i++) m[i] = (i % 5 == 0) ? 1.0f : 0.0f; }
    float& at(int r, int c) { return m[c * 4 + r]; }
    float at(int r, int c) const { return m[c * 4 + r]; }
    mat4 operator*(const mat4& b) const {
        mat4 o;
        for (int c = 0; c < 4; c++)
            for (int r = 0; r < 4; r++) {
                float s = 0;
                for (int k = 0; k < 4; k++) s += at(r, k) * b.at(k, c);
                o.at(r, c) = s;
            }
        return o;
    }
    vec3 point(vec3 p) const {
        return {at(0, 0) * p.x + at(0, 1) * p.y + at(0, 2) * p.z + at(0, 3),
                at(1, 0) * p.x + at(1, 1) * p.y + at(1, 2) * p.z + at(1, 3),
                at(2, 0) * p.x + at(2, 1) * p.y + at(2, 2) * p.z + at(2, 3)};
    }
    vec4 transform(vec4 p) const {
        return {at(0, 0) * p.x + at(0, 1) * p.y + at(0, 2) * p.z + at(0, 3) * p.w,
                at(1, 0) * p.x + at(1, 1) * p.y + at(1, 2) * p.z + at(1, 3) * p.w,
                at(2, 0) * p.x + at(2, 1) * p.y + at(2, 2) * p.z + at(2, 3) * p.w,
                at(3, 0) * p.x + at(3, 1) * p.y + at(3, 2) * p.z + at(3, 3) * p.w};
    }
    static mat4 translate(vec3 t) { mat4 o; o.at(0, 3) = t.x; o.at(1, 3) = t.y; o.at(2, 3) = t.z; return o; }
    static mat4 scale(vec3 s) { mat4 o; o.at(0, 0) = s.x; o.at(1, 1) = s.y; o.at(2, 2) = s.z; return o; }
    static mat4 rotation(quat q) {
        mat4 o;
        float xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z, xy = q.x * q.y, xz = q.x * q.z, yz = q.y * q.z,
              wx = q.w * q.x, wy = q.w * q.y, wz = q.w * q.z;
        o.at(0, 0) = 1 - 2 * (yy + zz); o.at(0, 1) = 2 * (xy - wz); o.at(0, 2) = 2 * (xz + wy);
        o.at(1, 0) = 2 * (xy + wz); o.at(1, 1) = 1 - 2 * (xx + zz); o.at(1, 2) = 2 * (yz - wx);
        o.at(2, 0) = 2 * (xz - wy); o.at(2, 1) = 2 * (yz + wx); o.at(2, 2) = 1 - 2 * (xx + yy);
        return o;
    }
    static mat4 trs(vec3 t, quat r, vec3 s) { return translate(t) * rotation(r) * scale(s); }
    static mat4 perspective(float fovy, float aspect, float zn, float zf) {
        mat4 o;
        float f = 1.0f / std::tan(fovy * 0.5f);
        for (int i = 0; i < 16; i++) o.m[i] = 0;
        o.at(0, 0) = f / aspect; o.at(1, 1) = f;
        o.at(2, 2) = (zf + zn) / (zn - zf); o.at(2, 3) = 2 * zf * zn / (zn - zf);
        o.at(3, 2) = -1;
        return o;
    }
    static mat4 ortho(float l, float r, float b, float t, float zn, float zf) {
        mat4 o;
        o.at(0, 0) = 2 / (r - l); o.at(1, 1) = 2 / (t - b); o.at(2, 2) = -2 / (zf - zn);
        o.at(0, 3) = -(r + l) / (r - l); o.at(1, 3) = -(t + b) / (t - b); o.at(2, 3) = -(zf + zn) / (zf - zn);
        return o;
    }
    static mat4 lookAt(vec3 eye, vec3 target, vec3 up) {
        vec3 f = normalize(target - eye), s = normalize(cross(f, up)), u = cross(s, f);
        mat4 o;
        o.at(0, 0) = s.x; o.at(0, 1) = s.y; o.at(0, 2) = s.z;
        o.at(1, 0) = u.x; o.at(1, 1) = u.y; o.at(1, 2) = u.z;
        o.at(2, 0) = -f.x; o.at(2, 1) = -f.y; o.at(2, 2) = -f.z;
        o.at(0, 3) = -dot(s, eye); o.at(1, 3) = -dot(u, eye); o.at(2, 3) = dot(f, eye);
        return o;
    }
};

// Hızlı ve tekrarlanabilir rastgele sayı üreteci
struct Rng {
    uint64_t s;
    explicit Rng(uint64_t seed = 0x9E3779B97F4A7C15ull) : s(seed ? seed : 1) {}
    uint32_t next() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return (uint32_t)(s >> 16); }
    float uniform() { return (next() & 0xFFFFFF) / 16777216.0f; }
    float range(float a, float b) { return a + (b - a) * uniform(); }
    int irange(int a, int b) { return a + (int)(next() % (uint32_t)(b - a + 1)); }
    float normal() { // Box-Muller
        float u1 = std::max(1e-7f, uniform()), u2 = uniform();
        return std::sqrt(-2.0f * std::log(u1)) * std::cos(TAU * u2);
    }
    bool chance(float p) { return uniform() < p; }
};

inline uint32_t hash32(uint32_t x) { x ^= x >> 16; x *= 0x7feb352d; x ^= x >> 15; x *= 0x846ca68b; x ^= x >> 16; return x; }
inline float hashf(uint32_t x) { return (hash32(x) & 0xFFFFFF) / 16777216.0f; }
