#pragma once
#include "city.hpp"

// Synchronous circulating service. Each leg owns one cabin, changing legs
// during the dwell. The rendered hanger and the passenger use the same curve.
struct Tram {
    static constexpr int count = 6;
    static constexpr float dwell = 3.5f, travel = 7.f, period = dwell + travel;
    static constexpr const wchar_t* names[count] = {
        tr(L"금빛 다리", L"Golden Bridge"), tr(L"청록 시장", L"Jade Market"), tr(L"새벽 종탑", L"Dawn Tower"),
        tr(L"달빛 언덕", L"Moon Hill"),     tr(L"바람 정원", L"Wind Garden"), tr(L"별빛 부두", L"Star Pier")};
    struct Stop {
        V road, out, platform, berth;
        float sag;
    };
    Stop stops[count]{};
    float clock = 0;
    int on = -1, booked = -1, waiting = -1, nearby = -1;
    bool justArrived = false;
    float distance = 0;
    static int next(int i) { return (i + 1) % count; }
    static float smooth(float t) {
        t = sat(t);
        return t * t * (3 - 2 * t);
    }
    bool stopped() const { return clock < dwell; }
    float progress() const { return smooth((clock - dwell) / travel); }
    V position(int i, float s) const {
        auto& a = stops[i];
        return mix(a.berth, stops[next(i)].berth, s) - Y * (4 * a.sag * s * (1 - s));
    }
    V direction(int i) const {
        V from = stops[i].berth - stops[(i + count - 1) % count].berth;
        V to = stops[next(i)].berth - stops[i].berth;
        float a = atan2f(from.x, from.z), b = atan2f(to.x, to.z);
        return heading(a + atan2f(sinf(b - a), cosf(b - a)) * smooth(clock / dwell));
    }
    void init(World* world, Mesh& map) {
        int n;
        const Tower* ts = world_towers(world, &n);
        const int roads[] = {0, 3, 1, 2, 6, 7};
        const float turns[] = {0, .68f, 1.f, 1.205f, .42f, .59f};
        for (int i = 0; i < count; i++) {
            int num, k;
            auto nodes = world_route(world, roads[i], &num, &k);
            Route path{nodes, num, k};
            float s = 34.f;
            if (i) {
                auto t = ts[roads[i] - 1];
                float u = (turns[i] - t.lo) / (t.hi - t.lo);
                s = nodes[int(u * (num - 1) + .5f)].s;
            }
            Node a = path.at(s);
            V out = a.right, p = a.p + Y * .104f;
            stops[i] = {a.p, out, p + out * 4.04f, p + out * 10.f, 2.8f};
            auto& stop = stops[i];
            V x = out.right(), c = stop.platform;
            world_platform(world, c, out * 3.43f, x * 2.64f);
            map.block(c - Y * .22f, out, 5.28f, .44f, 6.86f, {0x36435a, Stone});
            map.block(c - Y * .35f, out, 5.39f, .082f, 6.99f, city::metal);
            for (int j = -6; j <= 6; j++)
                map.block(c + x * (j * .4f) + Y * .015f, out, .379f, .03f, 6.78f,
                          {j % 2 ? 0x904535u : 0x793529u, Stucco});
            for (int sign : {-1, 1}) {
                V edge = c + x * (2.51f * sign);
                map.beam(edge - out * 3.4f - Y * 2.94f, edge + out * 3.22f - Y * .29f, .16f, city::dark);
                for (int j = -2; j <= 3; j++) {
                    V foot = edge + out * float(j);
                    map.tube(foot, foot + Y * .82f, .054f, city::metal);
                }
                map.tube(edge - out * 2 + Y * .85f, edge + out * 3 + Y * .85f, .065f, city::metal);
                V post = edge + out * 1.19f;
                map.cone(post, post + Y * 4.59f, .142f, .091f, city::dark);
                for (float y : {.17f, 1.f, 3.6f, 4.21f})
                    map.cone(post + Y * y, post + Y * (y + .126f), .18f, .18f, city::metal);
                map.beam(post + Y * 3.56f, post + Y * 4.48f - x * float(sign), .071f, city::metal);
                map.ball(post + Y * 4.72f, .177f, lit(0x64f9ff, 8));
                map.light(post + Y * 3.54f, 5, {.19f, 1.5f, 2.f}, .063f);
                map.tube(edge - out * 3.39f + Y * .045f, edge + out * 3.4f + Y * .045f, .044f,
                         lit(0x54f5ff, 3));
            }
            V rail = c + out * 1.19f + Y * 4.52f;
            map.beam(rail - x * 2.86f, rail + x * 2.86f, .153f, city::dark);
            map.beam(rail, stop.berth + Y * 4.52f, .106f, city::metal);
            map.beam(rail + Y * .6f, stop.berth + Y * 4.52f, .056f, city::metal);
            for (int j = 0; j <= i; j++)
                map.ball(rail + x * ((j - i * .5f) * .34f) - Y * .27f, .104f, lit(0x61eeff, 6));
            for (int j = 0; j < 3; j++) {
                V center = c + out * (j * .67f - 1.45f) + Y * .055f;
                for (int sign : {-1, 1})
                    map.beam(center - out * .33f + x * (sign * .65f), center, .044f, lit(0x5afaff, 3.4f));
            }
            logFile << "Stop " << i + 1 << " at " << a.p.x << ", " << a.p.y << ", " << a.p.z << std::endl;
        }

        for (int i = 0; i < count; i++) {
            V last = position(i, 0) + Y * 4.52f;
            int blocked = 0;
            for (int j = 1; j <= 100; j++) {
                V p = position(i, j * .01f) + Y * 4.52f;
                map.tube(last, p, .064f, city::dark, 6);
                map.tube(last + Y * .43f, p + Y * .43f, .036f, city::metal, 5);
                if (j % 10 == 0)
                    map.ball(p + Y * .43f, .091f, lit(0x6af7fe, 4), 6);
                for (int side : {-1, 0, 1}) {
                    V checkPos =
                        p - Y * 4.55f + flat(stops[next(i)].berth - stops[i].berth).right() * (side * 1.38f);
                    float clearance = side == 0 ? 4.86f : 3.12f;
                    if (world_camera(world, checkPos, Y * clearance) < clearance - .02f) {
                        if (blocked % 6 == 0)
                            logFile << " Collision " << j << "% at " << checkPos.x << "," << checkPos.y << ","
                                    << checkPos.z << std::endl;
                        blocked++;
                    }
                }
                last = p;
            }
            logFile << "Leg " << i + 1 << " obstacles: " << blocked << std::endl;
        }
        map.flush();
    }
    // The trolley follows the local cable slope while the passenger deck stays level.
    void carriage(Mesh& m, int i, V p, V d, bool detail) const {
        V span = stops[next(i)].berth - stops[i].berth;
        V tangent = unit(span - Y * (4 * stops[i].sag * (1 - 2 * progress())));
        V axis = unit(tangent.right());
        V up = cross(tangent, axis), wire = p + Y * 4.52f;
        V hinge = p + Y * 4.04f;
        m.beam(hinge, wire - Y * .135f, .087f, city::dark);
        m.cone(hinge - d.right() * .15f, hinge + d.right() * .15f, .13f, .13f, city::metal, 12);
        for (int s : {-1, 1}) {
            V foot = p + d * (s * 1.13f) + Y * 2.93f;
            m.beam(foot, hinge, .072f, city::metal);
            m.block(foot, d, .43f, .12f, .29f, city::dark);
            V wheel = wire + tangent * (s * .269f) + up * .214f;
            m.cone(wheel - axis * .123f, wheel + axis * .123f, .158f, .158f, city::dark, 14);
            V bracket = wire - up * .14f + axis * (s * .168f);
            m.beam(bracket - tangent * .35f, bracket + tangent * .35f, .047f, city::metal);
            m.beam(bracket, wire - up * .14f, .045f, city::dark);
            for (int k : {-1, 1}) {
                V face = wheel + axis * (k * .149f);
                m.beam(face, face - up * .35f, .037f, city::dark);
                if (!detail)
                    continue;
                m.cone(face - axis * (k * .029f), face, .177f, .162f, city::metal, 16);
                m.cone(face, face + axis * (k * .012f), .119f, .114f, city::dark, 14);
                m.cone(face, face + axis * (k * .067f), .071f, .051f, city::metal, 8);
                V brace = foot + d.right() * (k * .161f);
                m.tube(brace, hinge + d.right() * (k * .094f), .023f, city::dark, 6);
                m.ball(brace + Y * .061f, .04f, city::metal, 6);
            }
        }
    }
    void cabin(Mesh& m, int i, V eye) const {
        V p = position(i, progress()), d = direction(i), x = d.right();
        Paint paint(0x087486, Brass);
        m.block(p - Y * .15f, d, 2.73f, .29f, 3.44f, paint);
        m.block(p - Y * .065f, d, 2.81f, .087f, 3.53f, city::metal);
        bool detail = length(p - eye) < 48;
        city::carRoof(m, p + Y * 2.57f, d, 1.48f, 1.83f, .34f, paint, detail);
        carriage(m, i, p, d, detail);
        if (detail) {
            for (int k = -5; k <= 5; k++)
                m.block(p + x * (k * .225f) - Y * .011f, d, .218f, .021f, 3.12f,
                        {k % 2 ? 0x884531u : 0x713829u});
            m.block(p - Y * .318f, d, 2.54f, .084f, 3.21f, city::dark);
            for (int k : {-1, 1})
                m.block(p + x * (k * 1.08f) - Y * .364f, d, .069f, .073f, 3.25f, city::metal);
        }
        for (int s : {-1, 1}) {

            V end = p + d * (s * 1.64f);
            m.block(end + Y * .48f, d, 2.72f, .92f, .12f, paint);
            m.beam(end - x * 1.36f + Y * .91f, end + x * 1.36f + Y * .91f, .055f, city::metal);
            V seal = end + d * (s * .094f) + Y * .487f;
            m.cone(seal, seal + d * (s * .034f), .225f, .204f, city::metal, 18);
            m.ball(seal + d * (s * .06f), .121f, lit(0xffbd58, 3));
            for (int j = 0; j < 12; j++) {
                V ray = x * sinf(j * tau / 12) + Y * cosf(j * tau / 12);
                m.cone(seal + ray * .246f, seal + ray * .351f, .032f, .006f, city::metal, 6);
            }
            for (int k : {-1, 1})
                for (float y : {.36f, .6f})
                    m.tube(end + d * (s * .079f) + Y * y + x * (.44f * k),
                           end + d * (s * .079f) + Y * y + x * (1.25f * k), .017f, city::metal, 5);
            if (detail) {
                // Match the next platform's row of turquoise lights.
                V board = p + d * (s * 1.842f) + Y * 2.697f;
                m.block(board, d, 1.08f, .128f, .034f, city::dark);
                for (int j = 0; j <= next(i); ++j) {
                    V bulb = board + x * ((j - next(i) * .5f) * .148f) + d * (s * .023f);
                    m.ball(bulb, .034f, lit(0x6af7fe, 2.25f), 7);
                }
                for (int k : {-1, 1})
                    m.tube(board + x * (k * .55f), board + x * (k * .933f) - Y * .037f, .014f, city::metal,
                           5);
                V face = end + d * (s * .075f);
                for (float y : {.101f, .829f})
                    m.block(face + Y * y, d, 2.62f, .028f, .023f, city::metal);
                for (int k : {-1, 1}) {
                    V band = face + x * (k * 1.211f);
                    m.block(band + Y * .464f, d, .098f, .78f, .038f, city::dark);
                    for (float y : {.181f, .738f})
                        m.ball(band + Y * y + d * (s * .03f), .034f, city::metal, 7);
                    V lamp = band + Y * .481f;
                    m.cone(lamp, lamp + d * (s * .078f), .137f, .107f, city::metal, 12);
                    m.ball(lamp + d * (s * .081f), .078f, lit(s > 0 ? 0xffda8c : 0xff451a, 3.6f), 10);
                }
            }
            V side = p + x * (s * 1.31f);
            m.block(side + Y * .335f, d, .11f, .67f, 3.32f, paint);
            for (int j = -3; j <= 3; j++) {
                V motif = side + d * (j * .45f) + x * (s * .069f) + Y * .33f;
                m.quad(motif - d * .186f, motif + Y * .22f, motif + d * .186f, motif - Y * .22f, x * float(s),
                       city::metal);
                motif += x * (s * .007f);
                m.quad(motif - d * .143f, motif + Y * .167f, motif + d * .143f, motif - Y * .167f,
                       x * float(s), {0x154557, Brass});
                m.ball(motif, .036f, lit(0x51edff, 1.44f), 6);
            }
            m.beam(side - d * 1.67f + Y * .71f, side + d * 1.67f + Y * .71f, .054f, city::metal);
            for (int j : {-1, 1}) {
                V col = side + d * (j * 1.62f);
                m.tube(col, col + Y * 2.48f, .071f, city::metal);
                if (!detail) {
                    m.ball(col + Y * 2.25f, .108f, lit(0xffba54, 3));
                    continue;
                }
                // Turned corner posts, caged lamps and curved corner braces.
                for (float h : {.91f, 1.03f, 2.03f})
                    m.cone(col + Y * h, col + Y * (h + .047f), .094f, .101f, city::metal, 10);
                V lamp = col + Y * 2.25f;
                m.cone(lamp - Y * .128f, lamp + Y * .113f, .092f, .12f, lit(0xffb452, 2.7f), 8);
                m.cone(lamp - Y * .172f, lamp - Y * .125f, .072f, .132f, city::dark, 8);
                m.cone(lamp + Y * .107f, lamp + Y * .184f, .147f, .077f, city::metal, 8);
                for (int a : {-1, 1})
                    for (int b : {-1, 1}) {
                        V corner = x * float(a) + d * float(b);
                        m.tube(lamp + corner * .067f - Y * .13f, lamp + corner * .084f + Y * .116f, .011f,
                               city::dark, 5);
                    }
                for (V inward : {x * float(-s), d * float(-j)}) {
                    auto arc = [&](float u) {
                        return col + inward * (.548f * (1 - cosf(u))) + Y * (1.887f + .57f * sinf(u));
                    };
                    for (int k = 0; k < 7; ++k)
                        m.tube(arc(k * pi / 14), arc((k + 1) * pi / 14), .031f, city::metal, 6);
                    m.beam(arc(pi * .25f), col + inward * .086f + Y * 2.46f, .017f, city::metal);
                }
            }
            m.tube(side - d * 1.65f + Y * 2.46f, side + d * 1.65f + Y * 2.46f, .034f, lit(0x76f9ff, 5));
        }

        m.light(p + Y * 1.83f, 4.12f, {1.2f, .56f, .212f}, .015f);
    }
    void locate(Player a) {
        distance = 1e6;
        nearby = -1;
        for (int i = 0; i < count; i++) {
            float r = length(a.p - stops[i].platform);
            r = min(r, length(a.p - stops[i].road) + 1.f);
            if (r < distance) {
                nearby = i;
                distance = r;
            }
        }
    }
    void reset() { on = waiting = booked = -1; }
    Player jumpOff(World* w, V camera, V move) {
        V d = direction(on), side = d.right();
        // Exit through the open side facing the camera unless steering sideways.
        float steer = dot(move, side);
        if ((fabsf(steer) > .45f ? steer : -dot(camera, side)) < 0)
            side = -side;
        float t = sat((clock - dwell) / travel);
        float speed = length(stops[next(on)].berth - stops[on].berth) * 6 * t * (1 - t) / travel;
        V start = position(on, progress()) + side * 1.86f + Y * .81f;
        V velocity = d * min(speed, 13.f) + side * 8.f + Y * 7.4f;
        Player result = world_eject(w, start, velocity, stops[on].road);
        reset();
        return result;
    }
    void tick(float dt, World* w, Player& a, bool action, int select, float& yaw) {
        clock += dt;
        justArrived = clock >= period;
        if (justArrived) {
            clock -= period;
            if (on >= 0)
                on = next(on);
        }
        locate(a);
        bool boarding = on < 0;
        if (on < 0) {
            bool close = a.grounded && distance < 5.25f;
            if (!close)
                waiting = -1;
            if (action && close)
                waiting = waiting < 0 ? nearby : -1;
            if (waiting >= 0 && stopped() && clock < dwell - .22f) {
                on = waiting;
                waiting = -1;
                V d = direction(on);
                yaw = atan2f(d.x, d.z) - .36f;
            }
        } else {
            if (select >= 0)
                booked = (booked == select ? -1 : select);
            if (action)
                booked = stopped() ? on : (booked == next(on) ? -1 : next(on));
            if (stopped() && booked == on) {
                auto& stop = stops[on];
                V d = -stop.out.right();
                yaw = atan2f(d.x, d.z);
                a = world_alight(w, stop.road, yaw);
                reset();
                locate(a);
                return;
            }
        }
        if (on >= 0) {
            V d = direction(on);
            if (!boarding && stopped() && clock > dt) {
                // Follow the turning cabin while retaining the user's orbit offset.
                V prior = flat(stops[on].berth - stops[(on + count - 1) % count].berth);
                V after = flat(stops[next(on)].berth - stops[on].berth);
                float turn = atan2f(dot(after, prior.right()), dot(after, prior));
                yaw += turn * (smooth(clock / dwell) - smooth((clock - dt) / dwell));
            }
            a = {};
            a.p = position(on, progress()) + Y * .012f;
            a.facing = atan2f(d.x, d.z);
            a.grounded = 1;
            a.shadow = a.p.y;
        }
    }
    std::pair<std::wstring, std::wstring> hud() const {
        using namespace std;
        auto name = [](int i) { return to_wstring(i + 1) + L"  " + names[i]; };
        int seconds = int(ceilf((stopped() ? dwell : period) - clock));
        if (on >= 0) {
#ifdef AMBAR_EN
            wstring title =
                (stopped() ? name(on) + L"   ·   Departs in " : L"Next   " + name(next(on)) + L"   ·   ") +
                to_wstring(seconds) + L"s";
            if (booked >= 0)
                title += L"     Exit at   " + name(booked);
            else
                title += stopped() ? L"     [F] Get off here" : L"     [F] Get off at next stop";
            wstring line = L"[Space] Jump off    ·    ";
            for (int i = 0; i < count; ++i) {
                if (i)
                    line += L"   ";
                line += name(i);
            }
            return {title, line};
#else
            wstring title = stopped()
                                ? name(on) + L"   ·   " + to_wstring(seconds) + L"초 후 출발"
                                : L"다음 역   " + name(next(on)) + L"   ·   " + to_wstring(seconds) + L"초";
            if (booked >= 0)
                title += L"       하차 예약   " + name(booked);
            else
                title += stopped() ? L"       [F]  여기서 내리기" : L"       [F]  다음 역 하차";
            return {title, L"[Space] 뛰어내리기    ·    1 금빛다리  2 청록시장  3 새벽종탑  4 달빛언덕  5 "
                           L"바람정원  6 별빛부두"};
#endif
        }
        if (distance > 17 || !std::isfinite(distance) || nearby < 0)
            return {};
        wstring title = tr(L"순환 케이블카     ", L"Cable Car Loop     ") + name(nearby);
        if (distance >= 5.25f)
            return {title, tr(L"청록색 승강장으로 이동   ·   ", L"Walk to the turquoise platform   ·   ") +
                               to_wstring(int(ceilf(distance))) + L" m"};
        if (waiting >= 0)
            return {title,
                    tr(L"탑승 예약 완료   ·   [F] 취소", L"Waiting for the next car   ·   [F] Cancel")};
        if (stopped() && clock < dwell - .22f)
            return {title, tr(L"[F] 탑승    ·    다음 역   ", L"[F] Board    ·    Next stop   ") +
                               name(next(nearby))};
        return {title, tr(L"[F] 탑승 예약    ·    ", L"[F] Wait for the next car    ·    Arrives in ") +
                           to_wstring(int(ceilf(period - clock))) + tr(L"초 후 도착", L"s")};
    }
};
