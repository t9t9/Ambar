#pragma once
#include "mesh.hpp"
struct Cable {
    V a, b;
    float slack, phase, speed;
    int color;
    V point(float t) const { return mix(a, b, t) - Y * (4 * t * (1 - t) * slack); }
};

namespace city {
constexpr u32 plaster[] = {0xef8260, 0xd34c46, 0xf3ae61, 0xc23b69, 0xfbc982, 0x558c91, 0x22989d, 0x5673a6,
                           0x754e8d, 0x575b99, 0xb85980, 0xe78961, 0x408caa, 0xf9cc9a, 0xcf5740, 0x81ad9c};
constexpr u32 tiles[] = {0x673844, 0xab463e, 0x433666, 0x853347, 0x393455, 0x384b68, 0x873351};
constexpr u32 panes[] = {0xffb45c, 0xffac59, 0xffdf8b, 0xff8375, 0xffc170, 0x93eeff, 0xff9b50, 0xffd795};
constexpr u32 flags[] = {0xf64845, 0xf3a629, 0x079d9d, 0x904599, 0xe44a87};
constexpr V amber{2.9f, .84f, .19f};
const Paint trim{0xe8b685, Stone}, metal{gold, Brass}, dark{iron, Brass}, slate{0x5d516d, Stone};
void spire(Mesh& m, V base, float r, float h, Random& rnd, bool fine) {
    V top = base + Y * h;
    u32 wall = rnd.color(plaster), roof = rnd.color(tiles);
    int n = fine ? 14 : 8;
    m.cone(base, top, r, r * .87f, {wall, Stucco}, n);
    m.cone(top - Y * (r * .22f), top, r * .9f, r * 1.06f, trim, n);
    m.cone(top - Y * (r * .32f), top - Y * (r * .25f), r * .95f, r * .95f, lit(0xffbe67, 2), n);
    for (int i = 0; i < n; i += 2) {
        V d = heading(i * tau / n);
        m.panel(top + d * (r * .94f) - Y * (r * .84f), d.right() * (r * .285f), Y * (.56f * r), d,
                {rnd.color(panes), Window, 3.8f});
    }
    float cap = r * rnd(.86f, 1.45f);
    if (rnd.chance(.68f)) {
        m.orb(top, X * r, Y * cap, Z * r, {roof, Brass}, n, 8);
        if (fine)
            for (int j = 0; j < n; j += 2) {
                V d = heading(tau * j / n);
                V prev = top + d * r;
                for (int i = 1; i <= 6; i++) {
                    float a = i * pi / 12;
                    V p = top + d * (r * 1.012f * cosf(a)) + Y * (cap * sinf(a));
                    m.tube(prev, p, .026f * r, metal, 4);
                    prev = p;
                }
            }
    } else {
        cap *= 1.65f;
        m.cone(top, top + Y * cap, r * 1.18f, r * .07f, {roof, Tile}, n);
    }
    m.cone(top + Y * (cap * .89f), top + Y * (cap + r * .9f), r * .15f, .02f, metal, 8);
    m.ball(top + Y * (cap + r * .67f), r * .105f, lit(0xffca68, 8));
    if (fine)
        m.light(top - Y * (r * .84f), r * 3.3f, amber * 1.7f, .02f);
}
void house(Mesh& m, World* world, Random& rnd, V p, V d, float w, float h, float depth, int detail,
           bool below = false) {
    V x = d.right(), front = p + d * (depth * .5f), t = p + Y * h;
    u32 wall = rnd.color(plaster), roof = rnd.color(tiles);
    Paint stucco(wall, detail ? Stucco : Distant);
    bool peak = rnd.chance(.67f) && !below;
    float crown = peak ? min(h * .28f, w * rnd(.17f, .48f)) : .13f;
    if (world && !world_block(world, p + Y * (h * .5f + crown * .14f), x,
                              {w * .5f, h * .5f + crown * .14f, depth * .5f}))
        return;
    m.block(p + Y * (h * .5f), d, w, h, depth, stucco);
    m.block(t, d, w + .54f, .27f, depth + .58f, {roof, Tile});
    if (peak) {
        V a = x * (w * .55f), b = d * (depth * .55f), u = Y * crown;
        V ac = t + u;
        float r = rnd(.1f, .86f);
        V j = ac - a * r, k = ac + a * r;
        for (int s : {-1, 1}) {
            m.quad(t - a + b * s, t + a + b * s, k, j, unit(b * (s * crown) + Y * dot(b, b)), {roof, Tile});
            m.quad(t + a * s - b, t + a * s + b, ac + a * (r * s), ac + a * (r * s),
                   unit(x * (s * crown) + Y * (w * .55f * (1 - r))), {roof, Tile});
        }
        if (detail == 2)
            m.beam(j, k, .085f, trim);
    }
    int rows = max(1, int(h / 3.15f)), cols = max(1, int(w / 2.12f));
    float storey = h / rows;
    bool cool = rnd.chance(.17f);
    u32 light = cool ? 0x7bf3ff : rnd.color(panes);
    for (int side = 0; side < (detail ? 4 : 1); side++) {
        V out = side == 0 ? d : side == 1 ? x : side == 2 ? -x : -d;
        float span = side % 2 ? depth : w, off = side % 2 ? w : depth;
        int count = side % 2 ? max(1, int(span / 2.5f)) : cols;
        // The shader cuts individual arches, muntins and reveals into this facade.
        m.panel(p + out * (off * .5f + .027f) + Y * (h * .5f), out.right() * (span * .47f), Y * (h * .48f),
                out, {light, Window, rnd(2.6f, 6.4f)}, {float(count), float(rows)});
    }
    if (!detail)
        return;
    m.block(p + Y * .04f, d, w + .45f, .36f, depth + .4f, slate);
    m.block(t - Y * .21f, d, w + .34f, .16f, depth + .39f, trim);
    if (!below && rnd.chance(.38f)) {
        V chimney = t + d * (depth * .24f) + x * (w * .29f) + Y * (crown * .52f);
        m.block(chimney, d, .57f, 2.35f, .63f, {wall, Stucco});
        m.block(chimney + Y * 1.12f, d, .79f, .19f, .85f, trim);
    }
    if (!below && rnd.chance(.24f) && h > 6) {
        float radius = w * rnd(.16f, .31f), height = rnd(3.f, 7.7f);
        if (!world ||
            world_block(world, t + Y * (height * .5f + .58f), x, {radius, height * .5f + .58f, radius}))
            spire(m, t + Y * (crown * .42f), radius, height, rnd, detail == 2);
    }
    if (detail < 2)
        return;
    float level = storey * min(1, rows - 1);
    V ledge = front + Y * (level + .18f);
    if (rows > 1) {
        if (world)
            world_occluder(world, ledge + d * .56f + Y * .42f, x, {w * .46f, .58f, .63f});
        m.block(ledge + d * .47f, d, w * .92f, .22f, 1.25f, trim);
        m.block(ledge + Y * .95f + d * 1.02f, d, w * .914f, .09f, .115f, dark);
        for (int k = 0; k <= cols * 4; k++) {
            V post = ledge + d * 1.02f + x * ((float(k) / (cols * 4) - .5f) * w * .9f);
            m.tube(post, post + Y * .96f, .037f, dark, 5);
        }
        for (int k : {-1, 1}) {
            V q = ledge + x * (k * w * .44f);
            m.beam(q - Y * .86f, q + d * .85f, .078f, metal);
            m.beam(q + Y * .96f, q + Y * .96f + d, .046f, dark);
        }
    }
    if (rows > 1 && rnd.chance(.55f)) {
        V q = ledge + Y * 1.07f + d;
        int count = int(w * 2.7f);
        for (int i = 0; i < count; i++) {
            V f = q + x * (rnd(-.435f, .435f) * w) - Y * rnd(0, .19f);
            m.ball(f, rnd(.12f, .26f),
                   rnd.chance(.34f) ? Paint(0x357154)
                                    : Paint(rnd.chance(.6f) ? 0xff8727 : 0xd62c57, Stucco, .4f),
                   5);
        }
    }
    V door = front + x * ((.5f / cols - .5f) * w * .94f) + d * .08f;
    m.block(door + Y * 1.15f, d, 1.32f, 2.32f, .14f, {0x462833, Stucco});
    m.block(door + Y * 2.38f, d, 1.59f, .145f, .55f, metal);
    for (int side : {-1, 1})
        m.block(door + x * (side * .632f) + Y * 1.16f, d, .12f, 2.36f, .24f, trim);
    m.ball(door + d * .1f + x * .39f + Y, .07f, metal);
    V lamp = door + Y * 2.64f + d * .53f;
    m.beam(lamp, lamp - d * .6f, .065f, dark);
    m.ball(lamp - Y * .24f, .16f, lit(0xffb447, 9));
    V rgb = cool ? V{.23f, 1.34f, 2.55f} : rnd.chance(.22f) ? V{3.6f, .21f, .55f} : amber;
    m.light(lamp - Y * .28f, 5.8f, rgb * 1.4f, .035f);
    m.light(front + d * 1.68f + Y * (h * .59f), w * 1.17f, rgb * .54f, .045f);
    Random dec{u32((p.x + 600) * 739 + (p.z + 600) * 517 + p.y * 103) | 1u};
    if (dec.chance(.34f)) {
        V e = front + Y * (rows > 1 ? level + 2.84f : 2.8f);
        float width = w * .82f, deep = 1.19f;
        if (world)
            world_occluder(world, e + d * .64f - Y * .24f, x, {width * .5f, .29f, .67f});
        u32 awning = dec.color(flags);
        int stripes = cols * 3 + 1;
        for (int i = 0; i < stripes; i++) {
            V b = e + x * ((float(i) / stripes - .5f) * width) + d * .08f;
            V c = b + d * deep - Y * .4f, dx = x * (width / stripes);
            Paint silk((i % 2) ? awning : 0xffdf9e, Silk);
            m.quad(b, b + dx, c + dx, c, unit(Y + d * .3f), silk);
            m.quad(c, c + dx, c + dx - Y * .18f, c - Y * .18f, d, silk);
            m.beam(c - Y * .19f, c + dx - Y * .19f, .018f, metal);
        }
    }
    if (dec.chance(.45f)) {
        V e = front + d * .44f + x * (w * .36f);
        m.cone(e, e + Y * .63f, .19f, .366f, {0xb14d38, Stucco}, 10);
        m.cone(e + Y * .58f, e + Y * .68f, .392f, .392f, trim, 10);
        for (int i = 0; i < 15; i++) {
            V leaf = heading(i * 2.4f);
            V a = e + Y * .64f, b = a + leaf * dec(.17f, .47f) + Y * dec(.25f, .84f);
            m.cone(a, b, .088f, .011f, {0x218253, Silk}, 5);
            if (i % 3 == 0)
                m.ball(b, .12f, lit(i % 2 ? 0xff7422 : 0xfc3866, .68f), 6);
        }
    }
    if (rnd.chance(.35f)) {
        V a = front + d * .1f + Y * (h - .41f);
        u32 c = rnd.color(flags);
        for (int i = 0; i <= 18; i++) {
            float u = float(i) / 18;
            m.ball(a + x * (w * (u - .5f)) - Y * (1.86f * u * (1 - u)), .058f, lit(c, 8), 5);
        }
    }
}

void lamp(Mesh& m, V p, float h) {
    m.cone(p, p + Y * (h * .32f), .18f, .105f, dark, 8);
    m.tube(p + Y * .2f, p + Y * h, .065f, dark);
    V f = p + Y * h;
    m.cone(f - Y * .18f, f, .078f, .23f, metal, 8);
    m.cone(f, f + Y * .47f, .16f, .212f, lit(0xffcf76, 10), 8);
    for (int i = 0; i < 4; i++) {
        V u = heading(i * pi * .5f + .4f);
        m.tube(f + u * .17f, f + Y * .48f + u * .23f, .022f, dark, 4);
    }
    m.cone(f + Y * .47f, f + Y * .72f, .3f, .048f, dark, 8);
    m.ball(f + Y * .74f, .056f, metal);
    m.light(f + Y * .23f, 5.6f, amber * 1.9f, .083f);
}
void span(Mesh& m, World* world, const Route& r, float l, float end, Random& rnd) {
    const bool bridge = r.kind != 0;
    Node a = r.at(l);
    // The high cross-city span passes above the first passenger cable.
    // Keep the arch shallow enough for the cabin and its suspension.
    float h = r.kind == 3 ? 12.f : bridge ? min(14.f, (end - l) * .58f) : 6.2f;
    float w = bridge ? .83f : .47f;
    for (int side : {-1, 1}) {
        V start = a.p + a.right * ((a.w - .54f) * side);
        V foot = start - Y * (h + 2.3f);
        float drop = bridge ? 111.f + foot.y : rnd(6.f, 10.f);
        // Leave the lower carriageway free where viaducts cross in plan.
        float lower = -1000;
        for (int j = 0; j < 9; j++) {
            V offset = j == 0 ? V{} : heading(j * pi * .25f) * 1.38f;
            lower = max(lower, world_below(world, start + offset - Y * 2.6f));
        }
        bool shortPier = foot.y - drop < lower + 4.5f;
        drop = std::clamp(drop, 1.1f, max(1.1f, foot.y - lower - 4.5f));
        V sole = foot - Y * drop;
        m.cone(sole, foot, w * .76f, w, {0x514564, Stone}, 10);
        world_block(world, (sole + foot) * .5f, X, {w, drop * .5f, w});
        if (!bridge || shortPier) {
            m.cone(sole - Y * .86f, sole + Y * .08f, .047f, w * .89f, metal, 7);
            m.tube(sole, start - a.right * (a.w * side) - Y * 3.4f, .238f, dark);
        } else {
            for (int k = 0; k < 6; k++) {
                V off = heading(k * tau / 6);
                m.tube(sole + off * (w * .725f), foot + off * (w * .965f), .058f, metal, 5);
            }
            for (float y = 4; y < drop; y += 13) {
                V band = foot - Y * y;
                m.cone(band, band + Y * .25f, w * 1.14f, w * 1.24f, slate, 10);
                m.cone(band + Y * .29f, band + Y * .35f, w * 1.13f, w * 1.13f, metal, 10);
            }
        }
        m.cone(foot, foot + Y * 1.6f, w, w * 1.36f, slate, 8);
        m.block(foot + Y * 1.67f, a.right, 2.46f * w, .5f, 2.52f * w, trim);
        m.block(foot + Y * 1.39f, a.right, 2.3f * w, .11f, 2.3f * w, metal);
        const int n = r.kind == 3 ? 58 : bridge ? 22 : 11;
        V pl{}, pu{}, pt{}, pb{};
        for (int j = 0; j <= n; j++) {
            float theta = pi * j / n, t = .5f - .5f * cosf(theta);
            Node q = r.at(mix(l, end, t));
            V top = q.p + q.right * ((q.w - .54f) * side) - Y * .5f;
            V low = top - Y * (.86f + h * (1 - sinf(theta)));
            V u = low + q.right * (side * .32f);
            V btm = low - q.right * (side * .32f);
            if (j) {
                // The arched spandrel is solid below the narrow deck too.
                // Approximate each span segment with an oriented collision box.
                V lastLow = (pl + pb) * .5f, lastTop = (pt + pu) * .5f;
                V centre = (lastLow + low + lastTop + top) * .25f;
                float floorY = min(lastLow.y, low.y);
                float halfHeight = (min(lastTop.y, top.y) - floorY) * .5f;
                centre.y = floorY + halfHeight;
                V extent = {.34f, halfHeight,
                            length(V{low.x - lastLow.x, 0, low.z - lastLow.z}) * .5f + .02f};
                if (!world_block(world, centre, q.right, extent))
                    world_occluder(world, centre, q.right, extent);
                m.quad(pl, u, top + q.right * (side * .32f), pt, q.right * float(side), {0x766081, Stone});
                m.quad(pb, btm, top - q.right * (side * .32f), pu, -q.right * float(side), slate);
                m.quad(pl, u, btm, pb, unit(cross(u - pl, btm - pl)) * float(side), slate);
                m.beam(pl, u, bridge ? .235f : .15f, j % 2 ? trim : Paint(0xb58678, Stone));
                if (bridge) {
                    m.tube(pl + Y * .39f, u + Y * .39f, .066f, metal, 5);
                    m.tube(pl + Y * .63f, u + Y * .63f, .037f, lit(0xff9e4a, 1.94f), 5);
                    if (j == n / 2) {
                        V med = u + q.right * (side * .38f);
                        m.block(med + Y * .32f, q.right, .67f, 1.59f, .27f, trim);
                        m.ball(med + q.right * (.17f * side) + Y * .37f, .165f, lit(0xffb748, 5));
                        m.light(med + q.right * float(side), 3.14f, amber * .9f, .039f);
                    }
                }
            }
            pl = u;
            pb = btm;
            pt = top + q.right * (side * .32f);
            pu = top - q.right * (side * .32f);
        }
        if (bridge) {
            m.beam(foot - Y * .26f, foot - a.right * (side * 2.f * (a.w - .54f)) - Y * .26f, .21f, slate);
            m.ball(foot + Y * 1.02f + a.right * (w * side), .13f, lit(0xffad4d, 6));
        }
    }
}
// End the deck at the first complete bridge section. The two longitudinal
// borders of an open street mouth are joined by the landing mesh below.
struct Cuts {
    int first = 0, last = 0;
    vector<std::pair<float, float>> mouths;
    bool open(float s, float pad = 0) const {
        for (auto [a, b] : mouths)
            if (s >= a - pad && s <= b + pad)
                return true;
        return false;
    }
};
void road(Mesh& m, World* world, const Route& r, Random& rnd, const Cuts& cuts) {
    bool bridge = r.kind != 0;
    float start = r.p[cuts.first].s, finish = r.p[cuts.last].s;
    for (int i = cuts.first + 1; i <= cuts.last; i++) {
        Node a = r.p[i - 1], b = r.p[i];
        V l = a.p - a.right * a.w, u = a.p + a.right * a.w;
        V ll = b.p - b.right * b.w, uu = b.p + b.right * b.w;
        V normal = unit(cross(ll - l, u - l));
        m.quad(l, ll, uu, u, normal, {0xffffff, bridge ? Carpet : Paving}, {a.s, 0}, {b.s, 1});
        m.quad(l - Y * .94f, ll - Y * .94f, uu - Y * .94f, u - Y * .94f, -normal, slate);
        for (int k : {-1, 1}) {
            if (k == 1 && cuts.open((a.s + b.s) * .5f))
                continue;
            V p = a.p + a.right * (k * a.w), q = b.p + b.right * (k * b.w);
            m.quad(p, q, q - Y * .94f, p - Y * .94f, a.right * float(k), slate);
            m.beam(p - Y * .65f, q - Y * .65f, .105f, metal);
            m.beam(p - Y * .11f, q - Y * .11f, .122f, trim);
            m.tube(p - Y * .21f, q - Y * .21f, .051f, lit(bridge ? 0xff932a : 0xffad61, 4), 5);
        }
        if (i % 54 == 0)
            m.flush();
    }
    int spans = r.kind == 3 ? 1 : max(1, int(roundf(r.size() / (bridge ? 23.f : 16.f))));
    for (int k = 0; k < spans; k++) {
        float l = start + (finish - start) * k / spans, end = start + (finish - start) * (k + 1) / spans;
        span(m, world, r, l, end, rnd);
        Node a = r.at(l + (r.kind == 1 ? 1.64f : 0.f));
        if (bridge && (k || !cuts.first)) {
            for (int side : {-1, 1})
                lamp(m, a.p + a.right * ((a.w - .14f) * side), r.kind == 1 ? 2.23f : 1.52f);
        } else if (!bridge && k % 3 == 0 && !cuts.open(a.s, 1.5f))
            lamp(m, a.p + a.right * (a.w - .26f), 1.73f);
        if (k % 6 == 5)
            m.flush();
    }
    m.flush();
    if (bridge) {
        // A low frieze of brass studs follows both open edges, with no invisible railing.
        for (float s = start + .35f; s < finish; s += 1.06f) {
            Node a = r.at(s);
            for (int k : {-1, 1}) {
                V f = a.p + a.right * ((a.w - .22f) * k);
                m.cone(f, f + Y * .094f, .106f, .066f, metal, 6);
                m.ball(f + Y * .082f, .061f, lit(0xffc257, 4.5f), 5);
            }
        }
        m.flush(110);
    }
}

// Fan-shaped apron with a continuous soffit, masonry shoulders, copper
// string courses and a pair of lanterns. Row order runs street to bridge.
void landing(Mesh& m, World* world, const Landing& j) {
    const auto& p = j.points;
    // Use metric coordinates for the inlay so skewed deck UVs cannot
    // shear the bronze medallion. Pack two 16-bit values into the unused
    // colour field on this material.
    V center = p[4][4], forward = flat(p[8][4] - p[0][4]);
    float clearance = 3.f;
    for (int i = 0; i < 9; i++)
        for (V q : {p[i][0], p[i][8], p[0][i], p[8][i]})
            clearance = min(clearance, length(V{q.x - center.x, 0, q.z - center.z}));
    auto encode = [&](V q, V axis) {
        return u32(sat(.5f + dot(q - center, axis) / max(8.f, clearance * 6.f)) * 65535 + .5f);
    };
    auto underside = [&](int i, int k) {
        float f = i * .125f;
        return p[i][k] - Y * (.94f + 2.1f * f * (1 - f));
    };
    for (int i = 0; i < 8; ++i) {
        for (int k = 0; k < 8; ++k) {
            V a = p[i][k], b = p[i + 1][k], c = p[i + 1][k + 1], d = p[i][k + 1];
            V n = unit(cross(d - b, c - a));
            if (n.y < 0)
                n = -n;
            m.quad(a, b, c, d, n, {0xffffff, Mosaic}, {i * .125f, k * .125f},
                   {(i + 1) * .125f, (k + 1) * .125f});
            for (auto v = m.v.end() - 4; v != m.v.end(); ++v)
                v->col = encode(v->p, forward) | (encode(v->p, forward.right()) << 16);
            m.quad(underside(i, k), underside(i + 1, k), underside(i + 1, k + 1), underside(i, k + 1), -n,
                   slate);
        }
    }
    for (int k : {0, 8}) {
        int inner = k == 0 ? 1 : 7;
        auto edge = [&](int i) { return flat(p[i][k] - p[i][inner]); };
        auto rib = [&](int i) {
            float t = i * .125f;
            return underside(i, k) - edge(i) * .27f - Y * (.19f + 2.95f * powf(fabsf(t * 2 - 1), 2.8f));
        };
        for (int i = 0; i < 8; ++i) {
            V a = p[i][k], b = p[i + 1][k], u = underside(i, k), v = underside(i + 1, k);
            V out = unit(edge(i) + edge(i + 1));
            m.quad(a, b, v, u, out, {0x965666, Stone});
            m.beam(a - Y * .1f, b - Y * .1f, .135f, trim);
            m.tube(a - Y * .255f, b - Y * .255f, .065f, lit(0xffa24e, 3.7f), 8);
            m.beam(u, v, .105f, metal);
            m.beam(a - Y * .49f, b - Y * .49f, .056f, metal);
            V r = rib(i), s = rib(i + 1);
            V inset = edge(i) * .27f, next = edge(i + 1) * .27f;
            m.quad(u, v, s + next, r + inset, out, slate);
            m.quad(u - inset * 2, v - next * 2, s - next, r - inset, -out, slate);
            m.quad(r + inset, s + next, s - next, r - inset, -Y, slate);
            m.beam(r + inset, s + next, .155f, i % 2 ? trim : Paint(0xbd8061, Stone));
            m.beam(r, s, .215f, dark);
            // Low segmented coping and bronze railing, leaving the junction open.
            V delta = b - a;
            world_block(world, (a + b) * .5f + Y * .39f, flat(delta),
                        {length(V{delta.x, 0, delta.z}) * .5f, .39f + fabsf(delta.y) * .5f, .071f});
            m.beam(a + Y * .083f, b + Y * .083f, .11f, slate);
            m.tube(a + Y * .77f, b + Y * .77f, .052f, metal);
            m.tube(a + Y * .36f, b + Y * .36f, .024f, metal);
            m.cone(a + Y * .15f, a + Y * .77f, .054f, .041f, dark, 7);
            if (i % 2 == 0)
                m.ball(a + Y * .77f, .075f, lit(0xffc563, 2.4f));
        }
        for (int i : {0, 8}) {
            V q = p[i][k];
            m.block(q + Y * .32f, edge(i), .54f, .87f, .54f, slate);
            m.block(q + Y * .78f, edge(i), .64f, .125f, .64f, trim);
            m.block(q + Y * .62f, edge(i), .57f, .059f, .57f, metal);
            m.cone(q - Y * 1.1f, rib(i) - Y * .5f, .52f, .35f, slate, 8);
            m.cone(rib(i) - Y * .45f, rib(i) - Y * .6f, .47f, .44f, metal, 8);
            m.cone(rib(i) - Y * .6f, rib(i) - Y * 1.3f, .38f, .045f, dark, 8);
            if (i == 0)
                lamp(m, q + Y * .84f, 1.32f);
            else
                m.ball(q + Y * 1.01f, .174f, lit(0xffb752, 4.3f));
        }
        V seal = p[4][k] - Y * .92f, out = edge(4);
        m.cone(seal, seal + out * .205f, .455f, .384f, metal, 12);
        m.cone(seal + out * .205f, seal + out * .24f, .339f, .315f, dark, 12);
        m.ball(seal + out * .265f, .135f, lit(0xffbc56, 3));
    }
    m.flush();
}

// The helix is inhabited along its inner bank. Short buttresses and smaller
// dwellings break up the silhouette below the cantilevered outer bank.
void district(Mesh& m, World* w, const Route& route, const Tower& t, Random& rnd) {
    int i = 0;
    for (float s = 1; s < route.size(); i++) {
        float width = rnd(4.2f, 9.35f), depth = rnd(5.2f, 10.4f);
        Node a = route.at(s + width * .5f);
        float height = rnd(4.3f, 13.8f);
        V out = a.right;
        V p = a.p - out * (a.w + depth * .5f + rnd(-.18f, .76f)) - Y * .43f;
        if (rnd.chance(.88f)) {
            house(m, w, rnd, p, out, width, height, depth, 2);
            if (height < 9 && rnd.chance(.52f)) {
                house(m, w, rnd, p + Y * (height + .16f) - out * 1.24f, out, width * .84f, rnd(3.5f, 8.f),
                      depth * .72f, 1);
            }
            m.beam(p - Y * rnd(5, 10) - out * 2, p + out * (depth * .4f), .29f, slate);
        }
        if (rnd.chance(.33f)) {
            float h = rnd(3.6f, 7.3f);
            V bottom = a.p - Y * (h + 1.82f) + out * rnd(.15f, 1.55f);
            house(m, w, rnd, bottom, out, width * .91f, h, 5.15f, 1, true);
            m.beam(bottom - out * 3.5f - Y * 4, bottom + out * 1.47f, .18f, metal);
        }
        s += width + rnd(-.5f, .98f);
        if (i % 9 == 8)
            m.flush();
        if (i % 7 == 3 && s + 14 < route.size()) {
            // A short strand of cut-paper flags between the shopfronts.
            Node n = route.at(s + 12);
            V from = a.p - a.right * (a.w + .12f) + Y * 4.61f;
            V to = n.p - n.right * (n.w + .12f) + Y * 4.95f;
            V across = flat(to - from);
            V last = from;
            for (int j = 1; j <= 18; j++) {
                float f = j / 18.f;
                V next = mix(from, to, f) - Y * (4.28f * f * (1 - f));
                m.tube(last, next, .014f, metal, 4);
                V q = (last + next) * .5f;
                m.ball(q, .056f, lit(0xffcc71, 6), 5);
                V tip = q + out * .11f - Y * (j % 2 ? .58f : .43f);
                m.quad(q - across * .28f, q + across * .28f, tip + across * .19f, tip - across * .19f, out,
                       {flags[(j + i) % 5], Silk});
                last = next;
            }
        }
    }
    m.flush();
    // Staggered interior terraces around a narrow spine leave light wells.
    V root{t.x, 0, t.z};
    float topY = t.hi * t.rise + t.base;
    m.cone(root - Y * 120, root + Y * topY, t.r * .23f, t.r * .15f, {0x47344d, Stone}, 12);
    for (float y = -98; y < topY; y += rnd(7.f, 10.5f)) {
        int n = 10 + rnd.id(5);
        float rad = t.r * rnd(.21f, .41f);
        V c = root + Y * y + heading(y * .13f) * rnd(0, 3);
        m.cone(c - Y * 1.44f, c, rad, rad + 3, slate, 14);
        for (int j = 0; j < n; j++) {
            V d = heading(j * tau / n + y);
            house(m, w, rnd, c + d * (rad + rnd(-2, 2.5f)), d, rnd(5, 9), rnd(6, 15), rnd(4.5f, 8), 1);
        }
        m.flush();
    }
    V crown = root + Y * topY;
    for (int j = 0; j < 11; j++) {
        V d = heading(j * tau / 11);
        V q = crown + d * t.r * rnd(.21f, .49f);
        house(m, w, rnd, q - Y * 3, d, 7, 14, 8, 1);
        if (j % 2 == 0)
            spire(m, q + Y * 10, rnd(1.6f, 3), rnd(5, 16), rnd, true);
    }
    house(m, w, rnd, crown, Z, 14, 20, 15, 2);
    spire(m, crown + Y * 19, 6, 14, rnd, true);
    m.flush();
}
void distant(Mesh& m, Random& rnd) {
    // Geometry, not skybox cards. The most distant districts are simplified.
    for (int ring = 0; ring < 3; ring++) {
        int total = 20 + ring * 11;
        for (int k = 0; k < total; k++) {
            float angle = tau * (k + rnd(-.28f, .28f)) / total + ring * 1.75f;
            V root = heading(angle) * rnd(284 + ring * 122.f, 338 + ring * 122.f);
            float h = rnd(62, 223), r = rnd(16, 37), phase = rnd(0, tau);
            V tip = root + Y * h;
            m.cone(root - Y * 138, tip, r * .28f, r * .22f, {0x4c4362, Distant}, 10);
            for (float y = -116; y < h; y += 10.3f) {
                float a = y * .136f + phase, rad = r * (.76f + .25f * sinf(a));
                V base = root + Y * y + heading(a) * r * .38f;
                m.cone(base - Y * 2, base, rad * .68f, rad, slate, 10);
                // Only the rim emits light. A second lid would coincide with the terrace floor.
                m.cone(base - Y * .32f, base - Y * .045f, rad * 1.012f, rad * 1.012f, lit(0xffaf6a, 1.64f),
                       10, false);
                int n = 9;
                for (int j = 0; j < n; j++) {
                    V d = heading(a * .11f + tau * j / n);
                    V p = base + d * (rad * rnd(.59f, 1.12f));
                    float ht = rnd(6, 19), wid = rnd(6, 12);
                    m.block(p + Y * (ht * .5f), d, wid, ht, 9, {rnd.color(plaster), Distant});
                    m.block(p + Y * ht, d, wid + .6f, .46f, 9.6f, {0x502953, Distant});
                    for (int s : {-1, 1}) {
                        V side = d.right() * float(s);
                        m.panel(p + side * (wid * .5f + .08f) + Y * (ht * .5f), d * 4.f, Y * (ht * .45f),
                                side, {panes[(k + j) % 8], Window, 3.17f}, {3, float(max(2, int(ht / 3)))});
                    }
                    m.panel(p + d * 4.6f + Y * (ht * .5f), d.right() * (wid * .44f), Y * (ht * .45f), d,
                            {rnd.color(panes), Window, rnd(3, 8)}, {3, float(max(2, int(ht / 3)))});
                    if (rnd.chance(.21f))
                        m.cone(p + Y * ht, p + Y * (ht + 6), wid * .64f, .1f, {rnd.color(tiles), Distant}, 6);
                }
            }
            spire(m, tip, 5, rnd(12, 29), rnd, false);
            m.flush();
        }
    }
}
void cable(Mesh& m, vector<Cable>& lines, V a, V b, float sag, int index, Random& rnd) {
    V dir = flat(b - a), x = dir.right();
    Cable c{a, b, sag, rnd(0, 1), rnd(2.4f, 4.4f) / length(b - a), index};
    if (index == 0)
        c.phase = .46f;
    lines.push_back(c);
    V prev = a;
    for (int i = 1; i <= 54; i++) {
        V p = c.point(i / 54.f);
        m.tube(prev, p, .064f, dark, 5);
        m.tube(prev + Y * .42f, p + Y * .42f, .029f, dark, 4);
        m.tube(prev + x * 1.36f + Y * .23f, p + x * 1.36f + Y * .23f, .027f, dark, 4);
        if (i % 6 == 0) {
            m.beam(p, p + Y * .43f, .036f, metal);
            m.ball(p + Y * .44f, .068f, lit(0xff8349, 4), 5);
        }
        prev = p;
    }
    for (V q : {a, b}) {
        m.cone(q - Y * 11, q + Y * .83f, .3f, .13f, dark, 8);
        m.beam(q - x * 2, q + x * 2, .13f, metal);
        m.ball(q + Y, .22f, lit(0xff6b39, 7));
    }
    m.flush();
}
void make(Mesh& m, World* w, vector<Cable>& lines) {
    Random rng;
    int nt;
    const Tower* towers = world_towers(w, &nt);
    vector<Route> paths;
    for (int i = 0;; i++) {
        int n, k;
        auto p = world_route(w, i, &n, &k);
        if (!p)
            break;
        paths.push_back({p, n, k});
    }
    m.v.reserve(10500000);
    m.ix.reserve(21500000);
    int count;
    const Landing* landings = world_landings(w, &count);
    vector<Cuts> cuts(paths.size());
    for (size_t i = 0; i < paths.size(); ++i)
        cuts[i].last = paths[i].n - 1;
    for (int i = 0; i < count; ++i) {
        const auto& j = landings[i];
        auto& cut = cuts[j.bridge];
        if (j.cut < paths[j.bridge].n / 2)
            cut.first = j.cut;
        else
            cut.last = j.cut;
        auto p = paths[j.road].p + j.first;
        cuts[j.road].mouths.emplace_back(p[0].s, p[8].s);
    }
    for (size_t i = 0; i < paths.size(); ++i)
        road(m, w, paths[i], rng, cuts[i]);
    for (int i = 0; i < count; ++i)
        landing(m, w, landings[i]);
    for (int i = 0; i < nt; i++)
        district(m, w, paths[i + 1], towers[i], rng);
    distant(m, rng);
    cable(m, lines, {-53, 25.3f, 32}, {62, 21.3f, 18}, 6.45f, 0, rng);
    cable(m, lines, {-51, 36, 49}, {63, 21, 57}, 9, 1, rng);
    cable(m, lines, {-53, 10, 42}, {26, 31, 112}, 8.4f, 2, rng);
    for (int i = 0; i < nt; i++) {
        auto a = towers[i];
        for (int j = i + 1; j < nt; j++) {
            auto b = towers[j];
            if (length(V{b.x - a.x, 0, b.z - a.z}) > 235)
                continue;
            int n = 1 + rng.id(3);
            for (int k = 0; k < n; k++) {
                float h = rng(-48, 64);
                V p = world_point(a, (h - a.base) / a.rise);
                V q = world_point(b, (h + rng(-26, 26) - b.base) / b.rise);
                V u = flat(V{a.x, 0, a.z} - p), v = flat(V{b.x, 0, b.z} - q);
                cable(m, lines, p + u * 7 + Y * 11, q + v * 7 + Y * 11, rng(4, 13), rng.id(8), rng);
            }
        }
    }
    // Petals lying on the golden causeway, each aligned to the deck slope.
    auto& entry = paths[0];
    float carpetEnd = entry.p[cuts[0].last].s;
    for (int i = 0; i < 24000; i++) {
        Node a = entry.at(rng(0, carpetEnd));
        float t = rng(-1, 1);
        V p = a.p + a.right * (a.w * t) + Y * rng(.009f, .03f);
        V d = heading(rng(0, tau));
        m.panel(p, d * rng(.017f, .068f), (d.right() + Y * rng(.03f, .33f)) * rng(.018f, .048f), Y,
                {rng.chance(.5f) ? 0xffb31cu : 0xf55a0cu, Petal, rng(.12f, 1.3f)});
    }
    // Marigold garlands line the curb. Each bloom has two whorls of petals.
    for (int side : {-1, 1}) {
        for (float s = .5f; s < carpetEnd - .5f; s += rng(.105f, .171f)) {
            Node a = entry.at(s);
            if (sinf(.99f * s + side * .5f) < -.3f)
                continue;
            V o = a.p + a.right * (side * (a.w - rng(.02f, .22f))) + Y * rng(.076f, .163f);
            float r = rng(.09f, .162f);
            Paint outer(rng.chance(.52f) ? 0xf84d09 : 0xe9920b, Silk, .45f);
            m.ball(o - Y * .064f, r * .78f, 0x402d28, 6);
            for (int j = 0; j < 10; j++) {
                V d = heading(tau * j / 10 + s), h = d.right();
                V tip = o + (d + Y * rng(.13f, .43f)) * r;
                m.quad(o - h * r * .12f, tip - h * r * .32f, tip + h * r * .32f, o + h * r * .12f,
                       unit(Y - d * .28f), outer);
                tip = o + (d * .64f + Y * .47f) * r;
                m.quad(o - h * r * .05f, tip - h * r * .22f, tip + h * r * .22f, o + h * r * .05f,
                       unit(Y - d * .65f), {0xff990e, Silk, .64f});
            }
            m.ball(o + Y * (r * .41f), r * .36f, lit(0xffb817, .8f), 6);
        }
    }
    m.flush(120);
}
// A shallow barrel vault. End fascias and transverse ribs follow the same profile.
void carRoof(Mesh& m, V sill, V d, float width, float depth, float rise, Paint enamel, bool nearView) {
    V x = d.right();
    m.block(sill - Y * .066f, d, 2 * width, .118f, 2 * depth, dark);
    m.block(sill - Y * .031f, d, 2 * width + .044f, .041f, 2 * depth + .044f, metal);
    auto point = [&](float u, float z) { return sill + x * (width * u) + Y * (rise * (1 - u * u)) + d * z; };
    int sections = nearView ? 16 : 8;
    for (int i = 0; i < sections; ++i) {
        float a = 2.f * i / sections - 1, b = 2.f * (i + 1) / sections - 1;
        V normal = unit(Y + x * ((a + b) * rise / width));
        V l = point(a, -depth), r = point(b, -depth), f = point(b, depth), g = point(a, depth);
        m.quad(l, g, f, r, normal, enamel);
        for (int s : {-1, 1}) {
            V from = point(a, depth * s), to = point(b, depth * s);
            m.quad(from, to, to - Y * (to.y - sill.y + .012f), from - Y * (from.y - sill.y + .012f),
                   d * float(s), enamel);
        }
        if (nearView)
            for (int k = -2; k <= 2; ++k) {
                float z = k * depth * .5f;
                m.tube(point(a, z), point(b, z), abs(k) == 2 ? .033f : .016f, metal, 6);
            }
    }
    if (nearView)
        for (int k : {-1, 1}) {
            V edge = sill + x * (k * width) - Y * .092f;
            m.tube(edge - d * depth, edge + d * depth, .02f, metal, 6);
        }
}
void car(Mesh& m, const Cable& c, float t, V eye) {
    V p = c.point(t);
    float distance = length(p - eye);
    if (distance > 320)
        return;
    V d = flat(c.b - c.a), x = d.right();
    Paint paint(c.color % 3 == 1 ? 0x168a98 : 0xc53832, Stucco);
    V base = p - Y * 3.9f;
    m.beam(p - Y * 1.55f, p, .065f, metal);
    m.beam(p - d * .44f, p + d * .44f, .09f, dark);
    for (int k : {-1, 1}) {
        V gear = p + d * (k * .35f) + Y * .09f;
        m.cone(gear - x * .11f, gear + x * .11f, .16f, .16f, dark);
        m.beam(p - Y * .59f, base + Y * 2.41f + d * (k * .93f), .046f, dark);
    }
    m.block(base + Y * .38f, d, 2.12f, .8f, 3.27f, paint);
    for (int side : {-1, 1}) {
        V q = base + x * (side * 1.083f) + Y * .419f;
        m.cone(q, q + x * (side * .038f), .226f, .222f, metal, 12);
        m.ball(q + x * (side * .042f), .109f, lit(0xffaf36, 3.24f));
        for (int k : {-1, 1})
            m.block(q + d * float(k) * .9f, d, .043f, .29f, 1.02f, paint);
        m.light(q + x * float(side), 2.87f, amber * .76f, .009f);
    }
    m.block(base + Y * 1.42f, d, 2, 1.32f, 3.13f, lit(0xffa745, 1.42f));
    carRoof(m, base + Y * 2.13f, d, 1.14f, 1.78f, .31f, paint, distance < 38);
    for (float h : {.11f, .71f, .84f, 1.93f})
        m.block(base + Y * h, d, 2.19f, .078f, 3.32f, metal);
    for (int k : {-1, 1}) {
        for (int j = 0; j <= 4; j++) {
            V post = base + x * (k * 1.023f) + d * ((j - 2) * .78f);
            m.block(post + Y * 1.41f, d, .108f, 1.27f, .119f, dark);
        }
        m.block(base + d * (1.59f * k) + Y * 1.42f, d, .1f, 1.25f, .093f, dark);
        if (distance < 38) {
            // Transom bars, lamp bezels and a brass sill under each window.
            m.block(base + x * (1.038f * k) + Y * 1.7f, d, .054f, .041f, 3.08f, dark);
            m.block(base + d * (1.599f * k) + Y * 1.7f, d, 2.04f, .041f, .051f, dark);
            V bezel = base + d * (1.635f * k) + Y * .49f;
            m.cone(bezel, bezel + d * (k * .11f), .23f, .19f, metal, 16);
            for (int s : {-1, 1}) {
                V axle = p + d * (k * .35f) + Y * .09f + x * (s * .113f);
                m.cone(axle, axle + x * (s * .038f), .099f, .082f, metal, 10);
            }
        }
        m.ball(base + d * (1.68f * k) + Y * .49f, .15f, lit(0xffdd90, 8));
    }
    m.light(base + Y * 1.27f, 5.f, amber, .045f);
}
void transit(Mesh& m, const vector<Cable>& cables, float time, V eye) {
    for (const auto& c : cables) {
        for (int k = 0; k < 3; k++) {
            float s = fmodf(c.phase + c.speed * time + k / 3.f, 1.f);
            car(m, c, s, eye);
        }
    }
}
} // namespace city
