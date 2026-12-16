#pragma once
#include <cmath>

struct Vec3 { float x, y, z; };

struct Matrix4x4 {
    float m[16];
};

inline bool WorldToScreen(const Vec3& world, const Matrix4x4& vm, int w, int h, Vec3& out) {
    float cx = vm.m[0]*world.x + vm.m[4]*world.y + vm.m[8]*world.z + vm.m[12];
    float cy = vm.m[1]*world.x + vm.m[5]*world.y + vm.m[9]*world.z + vm.m[13];
    float cw = vm.m[3]*world.x + vm.m[7]*world.y + vm.m[11]*world.z + vm.m[15];
    if (cw < 0.001f) return false;
    float inv = 1.0f / cw;
    out.x = (w * 0.5f) * (1.0f + cx * inv);
    out.y = (h * 0.5f) * (1.0f - cy * inv);
    out.z = cw;
    return true;
}

inline float Dist(const Vec3& a, const Vec3& b) {
    float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return std::sqrt(dx*dx + dy*dy + dz*dz);
}
