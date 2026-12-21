#pragma once
#include "traveler.hpp"
#include "renderer.hpp"

struct LanternFleet {
    static constexpr float water = -95.85f, cycle = 25, rest = 9, radius = 12;
    struct Lane {
        V center;
        float phase, offset;
        u32 seed;
    };
    vector<Lane> lanes;
    Traveler ferryman;
    static float ease(float t) {
        t = sat(t);
        return t * t * (3 - 2 * t);
    }
    static int count(const Lane& lane, int round) {
        Random r{lane.seed ^ (u32(round) * 0x9e3779b9u)};
        r.next();
        r.next();
        return 3 + r.id(4);
    }
    // Distance is the integral of an eased start and stop. No elapsed time
    // is accumulated between frames, including during a paused tour.
    struct Boat {
        V p, dir;
        float speed, stroke, phase;
        int round;
    };
    static Boat at(const Lane& l, float t) {
        float clock = t + l.offset;
        int round = int(floorf(clock / cycle));
        float phase = clock - cycle * round;
        float u = sat((phase - rest) / (cycle - rest));
        float progress = u - sinf(tau * u) / tau;
        float angle = l.phase + (round + progress) * tau / 5;
        float stroke = tau * clock / 3.2f + l.phase;
        V p = l.center + heading(angle) * radius + Y * (.049f * sinf(t * 1.73f + l.phase));
        return {p, -heading(angle).right(), .5f - .5f * cosf(tau * u), stroke, phase, round};
    }
    void init(World* w, Mesh& map) {
        map.panel(Y * water, X * 780, Z * 780, Y, {0x293969, Basin});
        map.flush();
        Random rng{732045};
        // Reserve a clear annulus for hulls, extended oars and the camera.
        for (int tries = 0; tries < 3400 && lanes.size() < 14; ++tries) {
            float zone = tries < 150 ? 52.f : tries < 580 ? 108.f : 220.f;
            V c{rng(-zone, zone), water, rng(-zone, zone) + 24};
            bool free = true;
            for (auto& b : lanes)
                if (length(b.center - c) < 39)
                    free = false;
            if (!free)
                continue;
            float margin = lanes.empty() ? 8.f : 4.f;
            for (int i = 0; i < 144 && free; ++i) {
                V dir = heading(i * tau / 144);
                V start = c + dir * (radius - margin);
                for (float h : {.38f, 1.55f, 2.9f}) {
                    if (world_camera(w, start + Y * h, dir * (margin * 2)) < margin * 2 - .01f) {
                        free = false;
                        break;
                    }
                }
            }
            if (free)
                lanes.push_back({c, rng(0, tau), lanes.empty() ? 19.f : rng(0, cycle), rng.next()});
        }
        if (lanes.empty())
            throw std::runtime_error("No clear boat lane");
    }
    Camera watch(float t) const {
        Boat b = at(lanes.front(), t);
        float a = 1.05f + .36f * sinf(.25f * t);
        float look = ease((b.phase - 1) / 5) * ease((11 - b.phase) / 4);
        V eye = b.p + (b.dir * cosf(a) + b.dir.right() * sinf(a)) * (5.4f + 1.32f * look) +
                Y * (2.1f + .38f * cosf(.35f * t));
        V aim = b.p + Y * (1.08f + 1.44f * look) + b.dir * .29f;
        float track = ease((b.phase - 3.3f) / 3.65f) * ease((16.6f - b.phase) / 5.6f);
        if (track > 0) {
            const auto& lane = lanes.front();
            int middle = (count(lane, b.round) - 1) / 2;
            Random rng{lane.seed + u32(b.round) * 31607u};
            float seed = 0;
            for (int i = 0; i <= middle; i++)
                seed = rng(0, tau);
            float age = b.phase - release(middle);
            Boat source = at(lane, t - age);
            V group = rise(source.p + source.dir * .54f + Y * 1.42f, t, max(0.f, age), seed);
            // Keep a stable horizon even when the wind carries the lights overhead.
            V side = unit(eye - b.p - Y * (eye.y - b.p.y));
            eye += ((group - source.p) - Y * (group.y - source.p.y) + side * 1.35f) * track;
            V offset = eye - b.p;
            offset.y = 0;
            eye = eye - offset + unit(offset) * min(7.5f, length(offset));
            V towards = group - eye;
            V horizontal = towards - Y * towards.y;
            if (length(horizontal) < 2)
                towards = Y * towards.y + mix(-side * 2, horizontal, ease(length(horizontal) / 2));
            aim = eye + unit(mix(unit(aim - eye), unit(towards), track));
        }
        return {eye, unit(aim - eye), .96f + .18f * track};
    }
    static float release(int i) { return 1.38f + 1.14f * i; }
    static void lamp(Mesh& m, V p, float power, float size, float wave, float distance) {
        if (size < .01f || distance > 250)
            return;
        V axis = unit(Y + X * (.116f * sinf(wave)) + Z * (.09f * cosf(wave * 1.43f)));
        V center = p + axis * (.44f * size);
        float flicker =
            power * (1 + .116f * sinf(12 * wave) + .078f * sinf(19.3f * wave) + .049f * sinf(34 * wave));
        if (distance < 64) {
            float r[] = {.171f, .226f, .31f, .325f, .258f, .09f};
            float h[] = {0, .092f, .38f, .695f, .815f, .847f};
            u32 colors[] = {0xff7212, 0xffa32b, 0xff5411, 0xe6370b, 0xb9280a};
            for (int j = 0; j < 5; ++j) {
                m.cone(p + axis * (size * h[j]), p + axis * (size * h[j + 1]), size * r[j], size * r[j + 1],
                       lit(colors[j], flicker * (j == 1  ? 3.9f
                                                 : j < 3 ? 2.28f
                                                         : 1.16f)),
                       12, false);
            }
            if (distance < 32) {
                V right = unit(cross(axis, Z)), forward = unit(cross(right, axis));
                for (int k = 0; k < 6; ++k) {
                    V side = right * cosf(k * tau / 6) + forward * sinf(k * tau / 6);
                    for (int j = 0; j < 5; j++) {
                        auto edge = [&](int i) { return p + (axis * h[i] + side * (r[i] + .002f)) * size; };
                        m.tube(edge(j), edge(j + 1), .0075f * size, lit(0xaa3413, .45f), 4);
                    }
                }
                m.cone(p - axis * (.017f * size), p + axis * (.019f * size), .186f * size, .19f * size,
                       city::metal, 12);
                m.cone(p - axis * (.046f * size), p + axis * (.14f * flicker * size), .06f * size,
                       .009f * size, lit(0xffdf77, 10 * flicker), 7);
            }
        } else
            m.cone(p, p + axis * (.82f * size), .214f * size, .31f * size, lit(0xff8121, 4.8f * flicker), 6);
        m.light(center, 4.8f * size, V{3.85f, 1.09f, .18f} * flicker, .105f);
    }
    // A shared, continuously varying wind field. Evaluate its antiderivative
    // at both times so a gust moves all airborne lights in the same direction.
    static V windTravel(float t) {
        return {t * .64f + 6.4f * sinf(.15f * t), 0, t * .19f - 8.21f * cosf(.11f * t)};
    }
    static V rise(V origin, float t, float age, float seed) {
        float u = age - 1.35f * (1 - expf(-age / 1.35f));
        V wind = windTravel(t) - windTravel(t - age);
        V sway = heading(seed + age * .81f) * (.34f * sinf(age * .68f)) + heading(seed) * (.069f * u);
        return origin + wind + Y * (.56f * age + (2.25f + .31f * sinf(seed)) * u) + sway;
    }
    void draw(Mesh& m, V eye, float t, World* world) {
        for (auto& lane : lanes) {
            Boat b = at(lane, t);
            float range = length(eye - b.p);
            int batch = count(lane, b.round);
            float hand = 0;
            for (int k = 0; k < batch; ++k) {
                float step = b.phase - release(k);
                hand += ease((step + .6f) / .6f) * ease((.54f - step) / .54f);
            }
            if (range < 185)
                hull(m, b, range, hand, t, world);
            for (int j = 0; j <= 5; ++j) {
                int n = b.round - j;
                float start = n * cycle - lane.offset;
                Random rng{lane.seed + u32(n) * 31607u};
                int total = count(lane, n);
                for (int k = 0; k < total; ++k) {
                    float seed = rng(0, tau);
                    float launch = start + release(k), age = t - launch;
                    if (age < -.56f || age > 120)
                        continue;
                    Boat source = at(lane, launch);
                    V p = source.p + source.dir * .54f + Y * 1.42f;
                    if (age < 0)
                        p = p - Y * (-age * .89f);
                    else
                        p = rise(p, t, age, seed);
                    float r = length(eye - p);
                    float fade = ease((age + .56f) / .52f) * ease((120 - age) / 10) * ease((250 - r) / 32);
                    lamp(m, p, fade, (.89f + .11f * cosf(seed)) * fade, seed + t * 1.23f, r);
                }
            }
        }
    }
    void hull(Mesh& m, Boat b, float range, float lift, float t, World* world) {
        V p = b.p, d = b.dir, x = d.right();
        Paint wood(0x52212a), board(0x874431), trim(0xd6944b, Brass, .24f);
        auto local = [&](float a, float h, float z) { return p + x * a + Y * h + d * z; };
        auto plank = [&](float u, float side, float h) {
            float end = u * u;
            return local(side * (.05f + .86f * (1 - end * end)) * (.65f + .35f * h),
                         -.22f + .85f * h + (.18f + .31f * h) * end * end, 2.93f * u);
        };
        int steps = range < 48 ? 24 : 10;
        for (int i = 0; i < steps; ++i) {
            float a = i * 2.f / steps - 1, c = (i + 1) * 2.f / steps - 1;
            m.quad(plank(a, -1, .48f), plank(c, -1, .48f), plank(c, 1, .48f), plank(a, 1, .48f), Y, board);
            for (int side : {-1, 1}) {
                V normal = unit(x * float(side) + d * (a * a * a) - Y * .21f);
                m.quad(plank(a, side, 0), plank(c, side, 0), plank(c, side, 1), plank(a, side, 1), normal,
                       wood);
                m.tube(plank(a, side, 1), plank(c, side, 1), .047f, trim, 5);
                if (range < 50) {
                    m.tube(plank(a, side, .79f), plank(c, side, .79f), .031f, city::metal, 5);
                    m.tube(plank(a, side, .46f), plank(c, side, .46f), .016f, trim, 5);
                }
            }
        }
        for (int k : {-1, 1}) {
            V tip = local(0, 1.09f, k * 2.93f);
            m.tube(tip - Y * .91f, tip + Y * .13f, .078f, trim, 6);
            m.ball(tip + Y * .17f, .083f, lit(0xffb845, 2.65f), 7);
        }
        V bow = local(0, 1.03f, -2.03f);
        m.tube(bow - Y * .73f, bow + Y * .47f, .036f, trim, 6);
        m.tube(bow + Y * .46f, bow + Y * .46f + d * .36f, .026f, trim, 6);
        bow += d * .32f + Y * .16f;
        m.cone(bow - Y * .19f, bow + Y * .19f, .133f, .156f, lit(0xff871a, 4), 9);
        m.cone(bow + Y * .19f, bow + Y * .27f, .235f, .043f, city::metal, 9);
        m.light(bow, 4.7f, {4.8f, 1.51f, .4f}, .105f);
        m.light(p + Y * 1.99f + d * 1.58f, 4.3f, {.75f, 1.12f, 2.6f}, 0);
        if (range > 54) {
            m.cone(p + Y * .53f, p + Y * 1.2f, .4f, .22f, {0x070712}, 7);
            m.ball(p + Y * 1.41f, .32f, {0x121021}, 6);
            return;
        }
        for (int i = -2; i <= 2; ++i)
            m.block(local(0, .53f, i * .81f), d, 1.61f, .104f, .34f, board);
        RowPose pose{};
        float stroke = cosf(b.stroke) * b.speed;
        pose.lean = .046f + .124f * stroke + .102f * lift;
        for (int k : {-1, 1}) {
            V pin = local(k * .89f, .72f, .29f);
            float elevation = .25f + .16f * b.speed * sinf(b.stroke) - .20f * (1 - b.speed);
            V axis = unit(x * float(-k) + d * (.4f * stroke) + Y * elevation);
            V grip = pin + axis * .684f;
            V blade = pin - axis * 2.14f;
            if (b.speed > .05f) {
                for (int j = 0; j < 3; ++j) {
                    float age = fmodf(t * 1.31f + j / 3.f, 1.f);
                    float s = b.stroke - tau * age / (1.31f * 3.2f);
                    if (sinf(s) < .28f)
                        continue;
                    V center = local(k * 2.84f, water - p.y,
                                     .29f - .82f * b.speed * cosf(s) + 1.35f * age * b.speed);
                    for (int i = 0; i < 21; ++i) {
                        auto arc = [&](int n) {
                            return center + heading(tau * n / 24.f) * (.07f + .52f * age);
                        };
                        m.tube(arc(i), arc(i + 1), .015f * (1 - age) * b.speed, lit(0x85cbfa, .82f), 4);
                    }
                }
            }
            m.tube(pin - Y * .139f, pin, .048f, trim, 6);
            m.tube(grip + axis * .094f, blade, .036f, board, 7);
            m.orb(blade, unit(cross(axis, Y)) * .105f, Y * .049f, axis * .42f, wood, 10, 6);
            m.ball(pin, .064f, trim, 7);
            pose.grips[k > 0] = mix(grip, local(k * .194f, 1.425f, .55f), lift);
            if (b.speed > .14f && blade.y < water + .11f) {
                V center = {blade.x, water + .018f, blade.z};
                for (int j = 0; j < 12; ++j) {
                    float r = .16f + .17f * b.speed;
                    m.tube(center + heading(j * tau / 12) * r, center + heading((j + 1) * tau / 12) * r,
                           .011f, lit(0x80bcff, .73f), 4);
                }
            }
        }
        Player a{};
        a.p = p + Y * .165f;
        a.facing = atan2f(d.x, d.z);
        a.grounded = 1;
        ferryman.draw(m, a, 0, t, world, &pose);
    }
};
