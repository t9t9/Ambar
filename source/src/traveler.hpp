#pragma once
#include "mesh.hpp"

// A spring lattice in the pilot's frame. The leading spar is fixed, the free
// edge responds to gusts, gravity and aerodynamic lift at a fixed 120 Hz.
struct Canopy {
    static constexpr int W = 49, H = 16;
    V rest[H][W]{}, pos[H][W]{}, vel[H][W]{};
    float accum = 0;
    Canopy() {
        for (int j = 0; j < H; j++)
            for (int i = 0; i < W; i++) {
                float u = i * 2.f / (W - 1) - 1, t = float(j) / (H - 1), a = fabsf(u);
                float scallop = powf(sinf(4 * pi * u), 2);
                rest[j][i] =
                    pos[j][i] = {u * (3.36f - .48f * t * t),
                                 3.13f - .84f * u * u + .21f * sinf(pi * t) - .15f * t - .24f * u * u * t +
                                     .077f * scallop,
                                 1.19f - 1.35f * powf(a, 1.65f) - t * (2.21f - .37f * a - .29f * scallop)};
            }
    }
    void step(float dt, float time, float turn) {
        accum += min(dt, .083f);
        while (accum >= 1.f / 120) {
            float s = time - accum;
            accum -= 1.f / 120;
            for (int j = 1; j < H; j++)
                for (int i = 0; i < W; i++) {
                    V p = pos[j][i];
                    float t = float(j) / (H - 1);
                    V force = (rest[j][i] - p) * (205.f - 143 * t) - vel[j][i] * 5.35f;
                    auto spring = [&](int a, int b) {
                        V e = pos[a][b] - p;
                        float len = length(e);
                        force += e * ((len - length(rest[a][b] - rest[j][i])) * 1230.f / max(.001f, len));
                    };
                    if (i > 0)
                        spring(j, i - 1);
                    if (i + 1 < W)
                        spring(j, i + 1);
                    spring(j - 1, i);
                    if (j + 1 < H)
                        spring(j + 1, i);
                    float wave =
                        sinf(s * 11 - t * 5.6f + i * .37f) + .42f * sinf(s * 17 + i * .68f - t * 6.2f);
                    force.y += -9.8f + 10.3f + t * (wave * 23 + turn * rest[j][i].x * 7);
                    force.z += -4.1f * t;
                    vel[j][i] += force * (1.f / 120);
                }
            for (int j = 1; j < H; j++)
                for (int i = 0; i < W; i++)
                    pos[j][i] += vel[j][i] * (1.f / 120);
        }
    }
    void draw(Mesh& m, V p, V x, V d, float open, float bank, V hands[2], World* world) {
        V hub = p + Y * 2.53f;
        float left = world_camera(world, hub, -x * 3.4f) / 3.4f;
        float right = world_camera(world, hub, x * 3.4f) / 3.4f;
        float g = open * open * (3 - 2 * open);
        auto at = [&](int i, int j) {
            V q = pos[j][i];
            float reach = q.x < 0 ? left : right;
            q.z -= (1 - reach) * fabsf(q.x) * .37f;
            q.x *= reach;
            return p + x * (q.x * g) + Y * (1.54f + g * (q.y - 1.54f - bank * q.x * .45f)) + d * (q.z * g);
        };
        u32 start = (u32)m.v.size();
        for (int j = 0; j < H; j++)
            for (int i = 0; i < W; i++) {
                V across = at(min(W - 1, i + 1), j) - at(max(i - 1, 0), j);
                V along = at(i, min(H - 1, j + 1)) - at(i, max(0, j - 1));
                m.push(at(i, j), unit(cross(across, along)), {0xf54b20, Sail},
                       {i / float(W - 1), j / float(H - 1)});
                u32 k = start + j * W + i;
                if (i && j)
                    m.patch(k - W - 1, k - W, k, k - 1);
            }
        // Keep the indexed grid contiguous before appending the sewn edges.
        for (int j : {0, H - 1})
            for (int i = 1; i < W; i++)
                m.tube(at(i - 1, j), at(i, j), j == 0 ? .025f : .016f, lit(0xffc057, 1.5f), 6);
        for (int k = 0; k <= 8; k++) {
            int i = k * 6;
            for (int j = 1; j < H; j++)
                m.tube(at(i, j - 1), at(i, j), .008f, city::metal, 4);
            if (k == 1 || k == 2 || k == 6 || k == 7) {
                V hand = hands[k > 4];
                m.tube(hand, at(i, 1), .017f, city::metal, 5);
                m.tube(hand, at(i, H - 3), .012f, city::metal, 5);
            }
            V end = at(i, H - 1);
            m.cone(end, end - Y * .14f, .01f, .045f, lit(0xffae35, 2));
        }
    }
};

struct RowPose {
    V grips[2];
    float lean;
};
struct Traveler {
    Canopy canopy;
    float pace = 0, pitch = 0;
    void simulate(const Player& a, float dt, float time) {
        float speed = length(V{a.vel.x, 0, a.vel.z});
        float target = std::clamp(atan2f(a.vel.y, max(speed, .1f)), -.72f, .57f);
        pitch = a.open > 0 && !a.grounded ? mix(pitch, target, 1 - expf(-10 * dt)) : 0;
        if (a.open > .001f)
            canopy.step(dt, time, a.turn);
    }
    void draw(Mesh& m, Player a, float dt, float time, World* world, const RowPose* row = nullptr) {
        V d = heading(a.facing), x = d.right(), p = a.p;
        size_t firstVertex = m.v.size(), firstLight = m.lights.size();
        float fly = a.open;
        float speed = length(V{a.vel.x, 0, a.vel.z});
        pace = mix(pace, a.grounded ? sat(speed * .28f) : 0.f, sat(dt * 14));
        float swing = sinf(a.stride) * pace, run = sat(speed * .14f);
        float bob = .054f * pace * fabsf(cosf(a.stride)) + .009f * sinf(time * 3.2f);
        V hips = p + Y * (.83f + bob);
        V neck = hips + Y * .55f + d * (.1f * run + .055f * fly) + x * (.023f * swing + .08f * a.turn);
        Paint boot(0x582c29, Skin), pants(0x29233b, Silk), teal(0x087785, Silk), blue(0x104464, Silk),
            scarf(0xea2a1d, Silk), gilt(0xffbd4a, Brass, .35f);
        if (row) {
            hips = hips - Y * .34f;
            neck = hips + Y * .53f + d * row->lean;
            boot = Paint(0x170f19, Skin);
            pants = Paint(0x0b0b13, Silk);
            teal = Paint(0x10101a, Silk);
            blue = Paint(0x060711, Silk);
            gilt = Paint(0xb48146, Brass, .18f);
        }
        auto oval = [&](V c, float w, float h, float z, Paint paint) {
            m.orb(c, x * w, Y * h, d * z, paint, 20, 14);
        };
        auto limb = [&](V u, V v, float r, float r2, Paint paint) {
            m.cone(u, v, r, r2, paint, 14);
            m.ball(v, r2, paint, 12);
        };
        V hands[2];
        for (int k : {-1, 1}) {
            float step = swing * k;
            V hip = hips + x * (.119f * k);
            float lift = max(0.f, cosf(a.stride) * k) * pace;
            V foot = p + x * (.128f * k) + Y * (.12f + lift * .25f) + d * (step * (.25f + .12f * run));
            if (!a.grounded)
                foot += Y * (k > 0 ? .21f : .1f) + d * ((k > 0 ? .23f : -.24f) - fly * .46f);
            V knee = mix(hip, foot, .53f) + d * (.077f + .15f * lift + (a.grounded ? 0 : .145f));
            if (row) {
                foot += d * .50f;
                knee = hip + d * .37f + Y * .04f;
            }
            limb(hip, knee, .115f, .09f, pants);
            limb(knee, foot, .089f, .073f, pants);
            limb(mix(foot, knee, .6f), foot, .102f, .083f, boot);
            m.cone(mix(foot, knee, .67f), mix(foot, knee, .73f), .107f, .11f, gilt);
            oval(foot + d * .046f - Y * .02f, .094f, .085f, .16f, boot);
            oval(foot + d * .048f - Y * .072f, .098f, .048f, .162f, midnight);
            V shoulder = neck + x * (k * .213f) - Y * .088f;
            V elbow = shoulder + x * (k * (.09f + fly * .18f)) - Y * (.268f - .36f * fly) -
                      d * (step * .21f + .06f);
            V hand = shoulder + x * (k * (.112f + fly * .337f)) - Y * (.514f - .917f * fly) +
                     d * (.09f - step * .33f + .115f * fly);
            if (!a.grounded && fly < 1)
                hand += x * (k * .23f * (1 - fly)) + Y * (.22f * (1 - fly));
            if (row) {
                hand = row->grips[k > 0];
                V axis = unit(hand - shoulder), bend = x * (k * .53f) - Y;
                float radius =
                    sqrtf(max(.002f, .325f * .325f - .25f * dot(hand - shoulder, hand - shoulder)));
                elbow = mix(shoulder, hand, .5f) + unit(bend - axis * dot(bend, axis)) * radius;
            }
            hands[k > 0] = hand;
            limb(shoulder, elbow, .114f, .087f, teal);
            limb(elbow, hand, .092f, .066f, blue);
            m.cone(mix(elbow, hand, .67f), mix(elbow, hand, .77f), .089f, .087f, gilt);
            oval(hand, .071f, .093f, .079f, boot);
        }
        oval((hips + neck) * .5f, .247f, .355f, .17f, blue);
        oval(hips, .269f, .175f, .181f, blue);
        // Bell-shaped travelling coat with a scalloped gold hem.
        auto cloak = [&](float t, float a0) {
            float back = sat(-cosf(a0)), r = .211f + .176f * powf(t, 1.4f);
            r += .023f * cosf(9 * a0 + time * 3 * t) * t;
            return mix(neck, hips, t) + x * (sinf(a0) * r) +
                   d * (cosf(a0) * (.178f + .122f * t) - back * t * t * (.07f + .32f * run)) -
                   Y * (.02f + t * (.205f + back * .15f) + .05f * cosf(4 * a0) * t * t - .17f * t * t * run);
        };
        for (int j = 0; j < 12; j++)
            for (int i = 0; i < 44; i++) {
                float u = tau * i / 44, v = tau * (i + 1) / 44, t = j / 12.f, b = (j + 1) / 12.f;
                V n = unit(d * cosf(u) + x * sinf(u) + Y * .31f);
                m.quad(cloak(t, u), cloak(t, v), cloak(b, v), cloak(b, u), n,
                       j == 10 || j == 8 ? gilt
                       : j > 8           ? blue
                                         : teal);
            }
        // Cloisonné sun brooch and rays on the back of the mantle.
        V med = cloak(.52f, pi) - d * .049f;
        m.cone(med, med - d * .021f, .093f, .089f, gilt, 22);
        m.ball(med - d * .028f, .053f, lit(0xffb028, 2.8f), 12);
        for (int i = 0; i < 12; i++) {
            float u = tau * i / 12;
            V f = x * sinf(u) + Y * cosf(u);
            m.cone(med + f * .10f, med + f * (i % 2 ? .14f : .183f), .022f, .002f, gilt, 6);
        }
        V head = neck + Y * .255f;
        oval(head - d * .035f, .304f, .332f, .299f, blue);
        oval(head + Y * .026f - d * .067f, .292f, .322f, .299f, teal);
        oval(head + d * .152f, .242f, .259f, .146f, {0x2c1925, Skin});
        for (int i = 0; i < 48; i++) {
            auto hoop = [&](int k) {
                float t = tau * k / 48;
                return head + x * (sinf(t) * .253f) + Y * (cosf(t) * .257f) + d * (.171f + .04f * cosf(t));
            };
            m.tube(hoop(i), hoop(i + 1), .022f, gilt, 6);
        }
        for (int k : {-1, 1})
            oval(head + x * (k * .094f) + d * .291f, .024f, .052f, .015f, lit(0xffcf68, 3.3f));
        // Gold finial and tassel on the pointed hood.
        V point = head + Y * .225f - d * .375f;
        m.cone(head + Y * .121f - d * .117f, point, .225f, .034f, teal, 24);
        m.ball(point, .045f, gilt, 10);
        V tail = point - Y * .134f + x * (.034f * sinf(5 * time)) - d * (.035f + .1f * run);
        m.tube(point, tail, .009f, gilt, 5);
        m.cone(tail, tail - Y * .103f, .024f, .045f, row ? gilt : scarf);
        if (row)
            return;
        oval(neck + Y * .006f, .326f, .107f, .31f, scarf);
        oval(neck - Y * .06f, .308f, .074f, .298f, {0xb71929, Silk});
        for (int k = 0; k < 2; k++) {
            auto ribbon = [&](float t, float side) {
                float f = sinf(6 * t - time * 5 + k) * t;
                return neck + x * (-.19f - .27f * t + .075f * f - k * .091f + side * (.066f - .016f * t)) -
                       d * (.22f + t * (.35f + .65f * run + .23f * k)) -
                       Y * (t * (.48f - .32f * run - .14f * k) + .078f * f + .043f * side * cosf(t * 6));
            };
            for (int j = 0; j < 20; j++) {
                float u = j * .05f, v = u + .05f;
                m.quad(ribbon(u, -1), ribbon(u, 1), ribbon(v, 1), ribbon(v, -1), unit(-d + Y * .61f),
                       j == 18 ? gilt : scarf);
            }
        }
        m.light(p + Y * 1.5f - d * 1.35f + x * 1.1f, 3.3f, {.44f, .68f, 1.25f});
        m.light(p + Y * 2.35f + d * .34f - x * 1.3f, 3.f, {2.6f, 1.02f, .29f});
        if (fly > .001f) {

            canopy.draw(m, p, x, d, fly, a.turn, hands, world);
        }
        // Pitch the rig and sail as a unit about the harness. Follow the
        // velocity, including the eased transition when reversing Q and E.

        if (fabsf(pitch * fly) < .0001f)
            return;
        float s = sinf(pitch * fly), c = cosf(pitch * fly);
        V forward = d * (c - 1) + Y * s, vertical = Y * (c - 1) - d * s;
        V pivot = p + Y * 1.28f;
        auto rotate = [&](V q) { return q + forward * dot(q, d) + vertical * q.y; };
        for (size_t i = firstVertex; i < m.v.size(); ++i) {
            auto& v = m.v[i];
            v.p = pivot + rotate(v.p - pivot);
            auto unpack = [](u32 n) { return float(n & 255) / 127.5f - 1; };
            auto pack = [](float n) { return u32(sat(.5f * n + .5f) * 255 + .5f); };
            u32 n = v.normal;
            V r = rotate({unpack(n), unpack(n >> 8), unpack(n >> 16)});
            v.normal = (n & 0xff000000u) | pack(r.x) | (pack(r.y) << 8) | (pack(r.z) << 16);
        }
        for (size_t i = firstLight; i < m.lights.size(); ++i)
            m.lights[i].p = pivot + rotate(m.lights[i].p - pivot);
    }
};
void motes(Mesh& m, V eye, float t) {
    Random rnd{783};
    for (int i = 0; i < 1350; i++) {
        auto wrap = [](float x) { return x - 48 * floorf((x + 24) / 48); };
        float u = rnd(0, tau), s = t * rnd(.7f, 1.7f);
        V c = eye + V{wrap(rnd(0, 48) - eye.x + s * 1.45f + 1.31f * sinf(u + s)),
                      wrap(rnd(0, 48) - eye.y - s * .82f + .61f * cosf(u + s)),
                      wrap(rnd(0, 48) - eye.z + s * .33f + 1.12f * cosf(s * .74f))};
        float r = rnd(.016f, .078f) * sat((length(eye - c) - 1.36f) * .62f);
        V e = heading(u + s * 2.54f), f = e.right() * sinf(s * 2 + u) + Y * cosf(s * 2 + u);
        Paint hue(rnd.chance(.5f) ? 0xff982cu : 0xff5717u, Petal, rnd(.6f, 3.2f));
        m.panel(c, e * r, f * (r * .65f), unit(cross(e, f)), hue);
    }
}
