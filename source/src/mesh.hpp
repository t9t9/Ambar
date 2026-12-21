#pragma once
#include "locale.hpp"
#include <array>
#include <algorithm>
#include <cstdint>
#include <cmath>
#include <vector>
#include <memory>
#include <string>
#include <stdexcept>
#include <cstdio>
using std::max;
using std::min;
using std::vector;
using u32 = uint32_t;
constexpr float pi = 3.14159265359f, tau = pi * 2;
struct V {
    float x = 0, y = 0, z = 0;
    V operator+(V a) const { return {x + a.x, y + a.y, z + a.z}; }
    V operator-(V a) const { return {x - a.x, y - a.y, z - a.z}; }
    V operator-() const { return {-x, -y, -z}; }
    V operator*(float a) const { return {x * a, y * a, z * a}; }
    V& operator+=(V a) { return *this = *this + a; }
    V right() const { return {z, 0, -x}; }
};
constexpr V X{1, 0, 0}, Y{0, 1, 0}, Z{0, 0, 1};
float dot(V a, V b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
float length(V v) {
    return sqrtf(dot(v, v));
}
V unit(V v) {
    return v * (1 / max(length(v), 1e-8f));
}
V cross(V a, V b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
V flat(V a) {
    return unit({a.x, 0, a.z});
}
V heading(float t) {
    return {sinf(t), 0, cosf(t)};
}
float sat(float x) {
    return std::clamp(x, 0.f, 1.f);
}
template <class T> T mix(T a, T b, float t) {
    return a + (b - a) * t;
}
struct UV {
    float u = 0, v = 0;
};
struct Random {
    u32 state = 12349;
    u32 next() {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }
    float operator()(float a = 0, float b = 1) { return mix(a, b, (next() >> 8) * (1.f / 16777216)); }
    int id(int n) { return next() % n; }
    bool chance(float p) { return (*this)() < p; }
    template <size_t N> u32 color(const u32 (&a)[N]) { return a[id(N)]; }
};
struct Tower {
    float x, z, r, rise, base, seed, lo, hi;
};
struct Node {
    V p, right;
    float w, s;
};
struct Player {
    V p, vel;
    float facing;
    int grounded, gliding;
    float stride, open, turn, shadow;
};
static_assert(sizeof(V) == 12 && sizeof(Node) == 32 && sizeof(Player) == 52 && sizeof(Tower) == 32);
struct Landing {
    int bridge, road, first, cut;
    V points[9][9];
};
static_assert(sizeof(Landing) == 988);
struct World;
extern "C" {
World* world_create();
void world_destroy(World*);
const Tower* world_towers(const World*, int*);
V world_point(Tower, float);
const Landing* world_landings(const World*, int*);
const Node* world_route(const World*, size_t, int*, int*);
int world_block(World*, V, V, V);
void world_occluder(World*, V, V, V);
float world_below(const World*, V);
int world_validate(const World*);
void world_altitude(World*, int);
void world_platform(World*, V, V, V);
Player world_eject(World*, V, V, V);
Player world_alight(World*, V, float);
Player world_tick(World*, float, V, int, int, int);
float world_camera(const World*, V, V);
}
using WorldPtr = std::unique_ptr<World, decltype(&world_destroy)>;

enum Surface {
    Plain,
    Stucco,
    Tile,
    Carpet,
    Brass,
    Silk,
    Window,
    Paving,
    Skin,
    Petal,
    Sail,
    Stone,
    Distant,
    Mosaic,
    Basin
};
struct Paint {
    u32 rgba;
    int type;
    Paint(u32 rgb = 0xffffff, int mat = Plain, float lum = 0) : type(mat) {
        rgba = ((rgb & 255) << 16) | (rgb & 0xff00) | ((rgb >> 16) & 255) |
               (u32(std::clamp(lum * 8, 0.f, 255.f)) << 24);
    }
};
Paint lit(u32 rgb, float lum = 4) {
    return Paint(rgb, Plain, lum);
}
struct Vertex {
    V p;
    u32 normal, col;
    UV uv;
};
struct Light {
    V p;
    float radius;
    V rgb;
    float glow;
};
struct Batch {
    u32 start, count;
    V center;
    float radius, range;
};
struct Mesh {
    vector<Vertex> v;
    vector<u32> ix;
    vector<Light> lights;
    vector<Batch> batches;
    u32 base = 0, first = 0;
    void flush(float range = 1000) {
        if (ix.size() == first)
            return;
        V lo{1e5f, 1e5f, 1e5f}, hi = -lo;
        for (size_t i = base; i < v.size(); i++) {
            V p = v[i].p;
            lo = {min(lo.x, p.x), min(lo.y, p.y), min(lo.z, p.z)};
            hi = {max(hi.x, p.x), max(hi.y, p.y), max(hi.z, p.z)};
        }
        batches.push_back({first, (u32)ix.size() - first, (lo + hi) * .5f, length(hi - lo) * .5f, range});
        first = (u32)ix.size();
        base = (u32)v.size();
    }
    void clear() {
        ix.clear();
        v.clear();
        lights.clear();
        batches.clear();
        first = base = 0;
    }
    void light(V p, float radius, V rgb, float glow = 0) { lights.push_back({p, radius, rgb, glow}); }
    u32 push(V p, V n, Paint c, UV uv = {}) {
        auto b = [](float x) { return u32(sat(.5f * x + .5f) * 255 + .5f); };
        u32 packed = b(n.x) | (b(n.y) << 8) | (b(n.z) << 16) | (c.type << 24);
        v.push_back({p, packed, c.rgba, uv});
        return (u32)v.size() - 1;
    }
    void face(u32 a, u32 b, u32 c) {
        ix.push_back(a);
        ix.push_back(b);
        ix.push_back(c);
    }
    void patch(u32 a, u32 b, u32 c, u32 d) {
        face(a, b, c);
        face(a, c, d);
    }
    void quad(V a, V b, V c, V d, V n, Paint p, UV u = {}, UV t = {1, 1}) {
        u32 i = push(a, n, p, u);
        push(b, n, p, {t.u, u.v});
        push(c, n, p, t);
        push(d, n, p, {u.u, t.v});
        patch(i, i + 1, i + 2, i + 3);
    }
    void panel(V p, V x, V y, V n, Paint c, UV repeat = {1, 1}) {
        quad(p - x - y, p + x - y, p + x + y, p - x + y, n, c, {}, repeat);
    }
    void box(V p, V x, V y, V z, Paint c) {
        V a = unit(x), b = unit(y), d = unit(z);
        panel(p + z, x, y, d, c);
        panel(p - z, -x, y, -d, c);
        panel(p + x, -z, y, a, c);
        panel(p - x, z, y, -a, c);
        panel(p + y, x, -z, b, c);
        panel(p - y, x, z, -b, c);
    }
    // Horizontal footprint uses full widths. Origin is the centre of the box.
    void block(V p, V normal, float w, float h, float depth, Paint c) {
        box(p, normal.right() * (w * .5f), Y * (h * .5f), normal * (depth * .5f), c);
    }
    void beam(V a, V b, float r, Paint c) {
        V y = b - a, x = unit(cross(y, fabsf(unit(y).y) > .95f ? Z : Y)), z = unit(cross(x, y));
        box((a + b) * .5f, x * r, y * .5f, z * r, c);
    }
    void cone(V a, V b, float r, float top, Paint c, int n = 10, bool caps = true) {
        V h = unit(b - a), x = unit(cross(fabsf(h.y) > .97f ? Z : Y, h)), z = cross(h, x);
        float k = (r - top) / max(.0001f, length(b - a));
        u32 l = (u32)v.size();
        for (int j = 0; j < n; j++) {
            float t = tau * j / n;
            V d = x * cosf(t) + z * sinf(t), nn = unit(d + h * k);
            push(a + d * r, nn, c, {float(j) / n, 0});
            push(b + d * top, nn, c, {float(j) / n, 1});
        }
        for (int j = 0; j < n; j++) {
            u32 i = l + j * 2, s = l + ((j + 1) % n) * 2;
            patch(i, s, s + 1, i + 1);
            if (caps && j > 0 && j < n - 1) {
                face(l, s, i);
                face(l + 1, i + 1, s + 1);
            }
        }
    }
    void orb(V p, V x, V y, V z, Paint c, int nx = 10, int ny = 7) {
        u32 k = (u32)v.size();
        V a = x * (1 / max(dot(x, x), 1e-8f)), b = y * (1 / max(dot(y, y), 1e-8f)),
          d = z * (1 / max(dot(z, z), 1e-8f));
        for (int j = 0; j <= ny; j++) {
            float lat = pi * (float(j) / ny - .5f);
            float r = cosf(lat), h = sinf(lat);
            for (int i = 0; i < nx; i++) {
                float t = tau * i / nx, u = r * cosf(t), w = r * sinf(t);
                push(p + x * u + y * h + z * w, unit(a * u + b * h + d * w), c,
                     {float(i) / nx, float(j) / ny});
                if (j) {
                    u32 l = k + (j - 1) * nx + i, m = k + (j - 1) * nx + (i + 1) % nx;
                    patch(l, m, m + nx, l + nx);
                }
            }
        }
    }
    void ball(V p, float r, Paint c, int n = 8) { orb(p, X * r, Y * r, Z * r, c, n, n / 2 + 1); }
    void tube(V a, V b, float r, Paint p, int n = 7) { cone(a, b, r, r, p, n, false); }
};
struct Route {
    const Node* p;
    int n, kind;
    float size() const { return p[n - 1].s; }
    Node at(float s) const {
        s = std::clamp(s, 0.f, size());
        auto it = std::lower_bound(p + 1, p + n, s, [](const Node& a, float b) { return a.s < b; });
        Node b = *it, a = it[-1];
        float t = (s - a.s) / (b.s - a.s);
        return {mix(a.p, b.p, t), unit(mix(a.right, b.right, t)), mix(a.w, b.w, t), s};
    }
};
constexpr u32 gold = 0xe8ad59, bronze = 0xa36640, midnight = 0x252039, iron = 0x332d48;
