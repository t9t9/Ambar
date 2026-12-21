//! Deterministic city layout and fixed-step, metre-based movement.
//! Only repr(C) values and an opaque World handle cross the native boundary.
use std::collections::HashMap;
use std::f32::consts::TAU;
use std::ops::{Add, Mul, Sub};

#[repr(C)]
#[derive(Copy, Clone, Debug, Default)]
pub struct V {
    x: f32,
    y: f32,
    z: f32,
}
fn v(x: f32, y: f32, z: f32) -> V {
    V { x, y, z }
}
impl Add for V {
    type Output = Self;
    fn add(self, r: Self) -> Self {
        v(self.x + r.x, self.y + r.y, self.z + r.z)
    }
}
impl Sub for V {
    type Output = Self;
    fn sub(self, r: Self) -> Self {
        v(self.x - r.x, self.y - r.y, self.z - r.z)
    }
}
impl Mul<f32> for V {
    type Output = Self;
    fn mul(self, r: f32) -> Self {
        v(self.x * r, self.y * r, self.z * r)
    }
}
impl V {
    fn dot(self, r: V) -> f32 {
        self.x * r.x + self.z * r.z
    }
    fn cross(self, r: V) -> f32 {
        self.x * r.z - self.z * r.x
    }
    fn len(self) -> f32 {
        self.dot(self).sqrt()
    }
    fn unit(self) -> V {
        v(self.x, 0., self.z) * (1. / self.len().max(1e-6))
    }
    fn right(self) -> V {
        v(self.z, 0., -self.x)
    }
}
fn mix(a: V, b: V, t: f32) -> V {
    a + (b - a) * t
}

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct Node {
    p: V,
    right: V,
    width: f32,
    distance: f32,
}
struct Route {
    nodes: Vec<Node>,
    kind: i32,
}
impl Route {
    fn curve(count: usize, kind: i32, f: impl Fn(f32) -> (V, f32)) -> Self {
        let mut nodes = Vec::with_capacity(count + 1);
        let mut s = 0.;
        let mut last = V::default();
        for i in 0..=count {
            let t = i as f32 / count as f32;
            let (p, width) = f(t);
            let diff = f(t + 0.0001).0 - f(t - 0.0001).0;
            if i != 0 {
                s += (p - last).len();
            }
            nodes.push(Node {
                p,
                right: diff.unit().right(),
                width,
                distance: s,
            });
            last = p;
        }
        Route { nodes, kind }
    }
    fn bridge(a: V, b: V, c: V, d: V, width: f32, kind: i32) -> Self {
        let steps = (((a - b).len() + (b - c).len() + (c - d).len()) / 1.2).ceil() as usize;
        Self::curve(steps.max(32), kind, |t| {
            let u = 1. - t;
            let mut q =
                a * (u * u * u) + b * (3. * u * u * t) + c * (3. * u * t * t) + d * (t * t * t);
            q.y = a.y + (d.y - a.y) * t + 4. * t * u * if kind == 2 { 1.35 } else { 0.7 };
            if kind == 1 {
                let phase = ((t - 0.23) / 0.77).clamp(0., 1.);
                q.x -= 8.7 * (phase * TAU * 0.5).sin().powi(2);
                q.y -= 1.25 * (phase * TAU * 0.5).sin().powi(2);
            }
            if kind >= 2 {
                // Ease the grade at a junction so the arch enters the street flush.
                let ease = 0.18;
                let flat = (3.7 / (d - a).len()).min(0.15);
                let x = ((t.min(u) - flat) / (1. - 2. * flat)).max(0.);
                let rise = if x < ease {
                    x * x / (2. * ease)
                } else {
                    x - 0.5 * ease
                };
                let f = if t < 0.5 {
                    rise / (1. - ease)
                } else {
                    1. - rise / (1. - ease)
                };
                q.y = a.y + (d.y - a.y) * f + 3.8 * f * (1. - f);
            }
            (q, width + 0.32 * (2. * t - 1.).powi(8))
        })
    }
}
#[repr(C)]
#[derive(Clone, Copy)]
pub struct Tower {
    x: f32,
    z: f32,
    r: f32,
    rise: f32,
    base: f32,
    seed: f32,
    lo: f32,
    hi: f32,
}
impl Tower {
    fn point(self, turn: f32) -> V {
        let s = self.seed;
        let a = turn * TAU;
        let r = self.r
            * (1.
                + 0.112 * (2.4 * a + s).sin()
                + 0.072 * (3.7 * a + 2. * s).cos()
                + 0.094 * (0.73 * a + 4. * s).cos());
        v(
            self.x + r * a.sin() + 4.7 * (a * 0.51 + s).sin(),
            self.base
                + self.rise * turn
                + 1.12 * (2.7 * a + s).sin()
                + 0.73 * (1.5 * a + 3. * s).cos(),
            self.z - r * a.cos() + 3.6 * (a * 0.39 + s).cos(),
        )
    }
    fn station(self, other: Tower, alt: f32) -> (V, V) {
        self.offset_station(other, alt, 0.)
    }
    fn offset_station(self, other: Tower, alt: f32, offset: f32) -> (V, V) {
        let out = v(other.x - self.x, 0., other.z - self.z).unit();
        let theta = out.x.atan2(-out.z) / TAU;
        let t = theta
            + ((alt - self.base) / self.rise - theta)
                .round()
                .clamp((self.lo - theta).ceil(), (self.hi - theta).floor());
        let t = t + offset;
        let outward = (self.point(t + 0.001) - self.point(t - 0.001))
            .unit()
            .right();
        (self.point(t), outward)
    }
}
fn layout() -> (Vec<Tower>, Vec<Route>) {
    let params = [
        (24., 121., 34., 32., 3., 0.3, 2.35),
        (-65., 52., 28., 28., -2., 2.3, 2.61),
        (78., 42., 33., 35., 5., 4.1, 1.66),
        (-99., 166., 37., 37., 5., 5.4, 2.94),
        (141., 147., 30., 28., -7., 9.2, 2.54),
        (-40., -69., 32., 30., 2., 1.2, 2.02),
        (86., -83., 29., 35., -2., 7.3, 2.63),
        (-178., -11., 38., 32., 1., 8.3, 2.41),
        (199., 9., 36., 31., 7., 12.8, 3.15),
        (27., 248., 39., 37., 0., 3.7, 3.47),
        (-109., -163., 31., 29., 2., 8.5, 2.36),
        (170., -157., 27., 32., 7., 9.7, 2.33),
    ];
    let towers: Vec<_> = params
        .iter()
        .map(|&(x, z, r, rise, base, seed, hi)| Tower {
            x,
            z,
            r,
            rise,
            base,
            seed,
            lo: -86. / rise,
            hi,
        })
        .collect();
    let mut routes = Vec::new();
    let e = towers[0].point(-0.098);
    routes.push(Route::bridge(
        v(0., 0., -24.),
        v(0., 0., 27.),
        v(-6., 0., 65.),
        e,
        3.56,
        1,
    ));
    // All bridge landings are evaluated on the same helix as the render mesh.
    for t in &towers {
        routes.push(Route::curve(
            ((t.hi - t.lo) * t.r * TAU / 1.15) as usize,
            0,
            |u| {
                let k = t.lo + u * (t.hi - t.lo);
                (
                    t.point(k),
                    3.68 + 0.46 * (k * 13. + t.seed).sin() + 0.32 * (k * 27.).cos(),
                )
            },
        ));
    }
    for &(i, j, h) in &[
        (0, 1, 0.),
        (0, 2, 14.),
        (1, 2, -22.),
        (0, 3, 26.),
        (0, 4, -5.),
        (1, 3, -18.),
        (2, 4, 33.),
        (1, 5, 7.),
        (2, 6, -9.),
        (5, 6, 15.),
        (1, 7, 35.),
        (5, 7, -27.),
        (2, 8, 0.),
        (4, 8, -39.),
        (3, 9, -4.),
        (4, 9, 28.),
        (0, 9, 43.),
        (5, 10, 29.),
        (6, 11, 39.),
        (10, 11, -17.),
        (6, 8, -43.),
        (0, 1, 47.),
        (0, 2, -40.),
        (1, 3, 46.),
        (1, 2, 50.),
        (5, 6, -45.),
        (3, 7, 1.),
        (8, 11, 8.),
    ] {
        let (a, u) = towers[i].station(towers[j], h);
        let (mut d, mut w) = towers[j].station(towers[i], h);
        for alt in [h - 22., h + 22.] {
            let (probe, exit) = towers[j].station(towers[i], alt);
            if (probe.y - a.y).abs() < (d.y - a.y).abs() {
                d = probe;
                w = exit;
            }
        }
        // Give the lower link its own approach: sharing the upper landing
        // with the second link between the same two towers stacks both decks.
        if i == 0 && j == 2 && h < 0. {
            (d, w) = towers[j].offset_station(towers[i], d.y, -0.085);
        }
        let l = (a - d).len();
        let bend = u.right() * (((i * 7 + j * 17) as f32 + h).sin() * l * 0.032);
        routes.push(Route::bridge(
            a,
            a + u * (l * 0.33) + bend,
            d + w * (l * 0.33) + bend,
            d,
            2.88,
            if i == 1 && j == 2 && h > 0. { 3 } else { 2 },
        ));
    }
    // The causeway continues behind the spawn to a real lower terrace.
    let (a, u) = towers[5].station(towers[0], 0.);
    routes.push(Route::bridge(
        a,
        a + u * 16.,
        v(0., 0., -38.),
        v(0., 0., -24.),
        3.56,
        2,
    ));
    (towers, routes)
}

#[derive(Clone, Copy)]
struct Tri {
    a: V,
    b: V,
    c: V,
    center: V,
}
impl Tri {
    fn height(self, p: V) -> Option<f32> {
        let d = self.b - self.a;
        let e = self.c - self.a;
        let k = d.cross(e);
        if k.abs() < 1e-6 {
            return None;
        }
        let u = (p - self.a).cross(e) / k;
        let w = d.cross(p - self.a) / k;
        (u >= -0.0001 && w >= -0.0001 && u + w <= 1.0001).then_some(self.a.y + u * d.y + w * e.y)
    }
}
#[derive(Clone, Copy)]
struct Block {
    p: V,
    axis: V,
    half: V,
}
impl Block {
    fn local(self, p: V) -> (f32, f32) {
        (
            (p - self.p).dot(self.axis),
            (p - self.p).dot(self.axis.right()),
        )
    }
    fn contains(self, p: V, r: f32) -> bool {
        let (x, z) = self.local(p);
        x.abs() < self.half.x + r && z.abs() < self.half.z + r
    }
}
#[derive(Default)]
struct Cell {
    triangles: Vec<Tri>,
    houses: Vec<Block>,
    obstacles: Vec<Block>,
}
#[derive(Default)]
struct Grid(HashMap<(i32, i32), Cell>);
fn key(x: f32) -> i32 {
    (x / 10.).floor() as i32
}
impl Grid {
    fn add(&mut self, p: V, r: f32, mut f: impl FnMut(&mut Cell)) {
        for x in key(p.x - r)..=key(p.x + r) {
            for z in key(p.z - r)..=key(p.z + r) {
                f(self.0.entry((x, z)).or_default());
            }
        }
    }
    fn cell(&self, p: V) -> Option<&Cell> {
        self.0.get(&(key(p.x), key(p.z)))
    }
    fn floor(&self, p: V, limit: f32) -> (f32, Option<V>) {
        let mut h = -1000.;
        let mut mid = None;
        if let Some(cell) = self.cell(p) {
            for &t in &cell.triangles {
                if let Some(y) = t.height(p) {
                    if y <= limit && y > h {
                        h = y;
                        mid = Some(t.center);
                    }
                }
            }
            for &b in &cell.houses {
                let roof = b.p.y + b.half.y;
                if roof > h && roof <= limit && b.contains(p, 0.02) {
                    h = roof;
                    mid = None;
                }
            }
        }
        (h, mid)
    }
    fn collide(&self, mut p: V) -> V {
        for _ in 0..3 {
            let Some(cell) = self.cell(p) else { break };
            let mut hit = false;
            for &b in &cell.houses {
                if p.y + 1.66 <= b.p.y - b.half.y || p.y >= b.p.y + b.half.y - 0.03 {
                    continue;
                }
                let (x, z) = b.local(p);
                let dx = b.half.x + 0.29 - x.abs();
                let dz = b.half.z + 0.29 - z.abs();
                if dx <= 0. || dz <= 0. {
                    continue;
                }
                p = p + if dx < dz {
                    b.axis * dx.copysign(x)
                } else {
                    b.axis.right() * dz.copysign(z)
                };
                hit = true;
            }
            if !hit {
                break;
            }
        }
        p
    }
}

#[repr(C)]
#[derive(Clone, Copy, Default, Debug)]
pub struct Player {
    p: V,
    vel: V,
    facing: f32,
    grounded: i32,
    gliding: i32,
    stride: f32,
    open: f32,
    turn: f32,
    shadow: f32,
}
// Grid shared with the renderer. Row zero is the actual outer edge of
// the helical road. The last row is the cut section of the bridge.
#[repr(C)]
pub struct Landing {
    bridge: i32,
    road: i32,
    first: i32,
    cut: i32,
    points: [[V; 9]; 9],
}
fn junctions(routes: &[Route]) -> Vec<Landing> {
    let mut result = Vec::new();
    for (id, bridge) in routes.iter().enumerate().filter(|(_, r)| r.kind != 0) {
        let n = bridge.nodes.len();
        for end in [0, n - 1] {
            let tip = bridge.nodes[end];
            let mut nearest = (2.0, 0, 0);
            for (road, r) in routes.iter().enumerate().filter(|(_, r)| r.kind == 0) {
                for (i, node) in r.nodes.iter().enumerate() {
                    let delta = node.p - tip.p;
                    let error = delta.len() + delta.y.abs();
                    if error < nearest.0 {
                        nearest = (error, road, i);
                    }
                }
            }
            let (_, road, mid) = nearest;
            if road == 0 {
                continue;
            } // The two halves of the entry causeway.
            let nodes = &routes[road].nodes;
            let first = mid - 4;
            let cut = (0..n)
                .find(|&k| {
                    let i = if end == 0 { k } else { n - 1 - k };
                    (bridge.nodes[i].distance - tip.distance).abs() >= 9.6
                })
                .unwrap();
            let cut = if end == 0 { cut } else { n - 1 - cut };
            let rim = bridge.nodes[cut];
            let sign = if end == 0 { 1. } else { -1. };
            let mut points = [[V::default(); 9]; 9];
            for col in 0..=8 {
                let node = nodes[first + col];
                let start = node.p + node.right * node.width;
                let u = 1. - col as f32 * 0.25;
                let finish = rim.p + rim.right * (rim.width * u * sign);
                for (row, line) in points.iter_mut().enumerate() {
                    let t = row as f32 / 8.;
                    let mut p = mix(start, finish, t);
                    // Round the flare inward and ease out of the road's cross-slope.
                    p = p - rim.right * (sign * u * 0.55 * (4. * t * (1. - t)));
                    p.y = start.y + (finish.y - start.y) * t * (0.65 + 0.35 * t);
                    line[col] = p;
                }
            }
            result.push(Landing {
                bridge: id as i32,
                road: road as i32,
                first: first as i32,
                cut: cut as i32,
                points,
            });
        }
    }
    result
}

impl Grid {
    fn deck(&mut self, l: V, ll: V, rr: V, r: V) {
        let center = (l + ll + rr + r) * 0.25;
        for (a, b, c) in [(l, ll, rr), (l, rr, r)] {
            let rad = (a - center)
                .len()
                .max((b - center).len())
                .max((c - center).len())
                + 0.1;
            self.add(center, rad, |cell| {
                cell.triangles.push(Tri { a, b, c, center })
            });
        }
    }
}

pub struct World {
    landings: Vec<Landing>,
    towers: Vec<Tower>,
    routes: Vec<Route>,
    grid: Grid,
    player: Player,
    safe: V,
    grace: f32,
    air: f32,
    accum: f32,
    press: bool,
    altitude: f32,
}
impl World {
    fn new() -> Self {
        let (towers, mut routes) = layout();
        let mut grid = Grid::default();
        let landings = junctions(&routes);
        for j in &landings {
            for pair in j.points.windows(2) {
                for i in 0..8 {
                    grid.deck(pair[0][i], pair[1][i], pair[1][i + 1], pair[0][i + 1]);
                }
            }
        }
        for (id, route) in routes.iter().enumerate() {
            let mut lo = 0;
            let mut hi = route.nodes.len() - 1;
            for j in landings.iter().filter(|j| j.bridge == id as i32) {
                let cut = j.cut as usize;
                if cut < route.nodes.len() / 2 {
                    lo = cut;
                } else {
                    hi = cut;
                }
            }
            for pair in route.nodes[lo..=hi].windows(2) {
                let (a, b) = (pair[0], pair[1]);
                let l = a.p - a.right * a.width;
                let r = a.p + a.right * a.width;
                let ll = b.p - b.right * b.width;
                let rr = b.p + b.right * b.width;
                grid.deck(l, ll, rr, r);
            }
        }
        // The retained centreline also drives navigation and backing arches.
        // Snap the removed deck's stations to the actual joint surface.
        for j in &landings {
            let nodes = &mut routes[j.bridge as usize].nodes;
            let cut = j.cut as usize;
            let approach = if cut < nodes.len() / 2 {
                &mut nodes[..cut]
            } else {
                &mut nodes[cut + 1..]
            };
            for node in approach {
                let y = grid.floor(node.p, node.p.y + 1.).0;
                assert!((y - node.p.y).abs() < 1.);
                node.p.y = y;
            }
        }
        let mut w = Self {
            landings,
            towers,
            routes,
            grid,
            player: Player::default(),
            safe: V::default(),
            grace: 0.,
            air: 0.,
            accum: 0.,
            press: false,
            altitude: 0.,
        };
        w.reset(true);
        w
    }
    fn reset(&mut self, start: bool) {
        if start {
            self.safe = v(-0.43, 0., 0.);
        }
        let mut p = self.safe;
        p.y = self.grid.floor(p, p.y + 1.).0;
        self.player = Player {
            p,
            grounded: 1,
            shadow: p.y,
            ..Default::default()
        };
        self.grace = 0.1;
        self.air = 0.;
        self.press = false;
    }
    fn step(&mut self, dir: V, run: bool, dt: f32) {
        let a = &mut self.player;
        if self.press {
            self.press = false;
            if a.grounded == 1 || self.grace > 0. {
                // Semi-implicit Euler, 120 Hz. 63 positive steps sum to 3.21875 m.
                a.vel.y = 12.264286;
                a.grounded = 0;
                self.grace = 0.;
            } else if a.gliding == 0 {
                a.gliding = 1;
                a.vel.y = a.vel.y.clamp(-1.65, 3.);
                let f = if dir.len() > 0. {
                    dir
                } else {
                    v(a.facing.sin(), 0., a.facing.cos())
                };
                a.vel.x = f.x * 8.;
                a.vel.z = f.z * 8.;
            } else {
                a.gliding = 0;
                a.vel.y = a.vel.y.min(-2.);
                self.air = 0.;
            }
        }
        let flight = a.gliding == 1;
        let ground = a.grounded == 1;
        let speed = if flight {
            12.8
        } else if run {
            19.4
        } else {
            4.6
        };
        let desired = if flight && dir.len() < 0.01 {
            v(a.facing.sin(), 0., a.facing.cos()) * 9.
        } else {
            dir * speed
        };
        let k = if flight {
            3.9
        } else if ground {
            18.
        } else {
            6.
        };
        a.vel.x += (desired.x - a.vel.x) * k * dt;
        a.vel.z += (desired.z - a.vel.z) * k * dt;
        let mut turn = 0.;
        if a.vel.len() > 0.14 {
            let d = a.vel.x.atan2(a.vel.z) - a.facing;
            turn = d.sin().atan2(d.cos());
            a.facing += turn * dt * if flight { 6. } else { 16. };
        }
        a.turn += (turn.clamp(-0.6, 0.6) - a.turn) * dt * 7.;
        if ground {
            a.stride += a.vel.len() * dt * if run { 1.05 } else { 2.64 };
        }
        a.open = (a.open + if flight { dt * 3.75 } else { -dt * 7.5 }).clamp(0., 1.);
        if flight {
            let target = if self.altitude > 0. {
                8.5
            } else if self.altitude < 0. {
                -10.
            } else {
                -1.68
            };
            a.vel.y += (target - a.vel.y).clamp(-22. * dt, 22. * dt);
        } else {
            a.vel.y = (a.vel.y - 23. * dt).max(-36.);
        }
        let mut q = a.p + v(a.vel.x, 0., a.vel.z) * dt;
        q = self.grid.collide(q);
        let (h, mid) = self
            .grid
            .floor(q, a.p.y + if ground { 0.39 } else { 0.015 });
        q.y += dt * a.vel.y;
        if a.vel.y <= 0. && q.y <= h + if ground { 0.45 } else { 0. } {
            q.y = h;
            a.grounded = 1;
            a.gliding = 0;
            a.vel.y = 0.;
            self.grace = 0.09;
            self.air = 0.;
            if let Some(m) = mid {
                self.safe = m;
            }
        } else {
            a.grounded = 0;
            self.grace = (self.grace - dt).max(0.);
            self.air += dt;
            if a.vel.y > 0. {
                if let Some(c) = self.grid.cell(q) {
                    let probe = q;
                    let ceiling = c
                        .triangles
                        .iter()
                        .filter_map(|t| t.height(probe).map(|h| h - 0.85))
                        .chain(
                            c.houses
                                .iter()
                                .filter(|b| b.contains(probe, 0.23))
                                .map(|b| b.p.y - b.half.y),
                        );
                    for y in ceiling {
                        if a.p.y + 1.72 <= y && q.y + 1.72 > y {
                            q.y = y - 1.72;
                            a.vel.y = 0.;
                        }
                    }
                }
            }
        }
        // The mist basin lies just above the fall-reset plane. A deployed
        // glider can skim the water and regain altitude without walking on it.
        if flight && q.y < -94.95 {
            q.y = -94.95;
            a.vel.y = a.vel.y.max(0.);
        }
        a.p = q;
        a.shadow = h;
        if q.y < -96. || (self.air > 2.7 && !flight && q.y < self.safe.y - 42.) {
            self.reset(false);
        }
    }
}

#[no_mangle]
pub extern "C" fn world_create() -> *mut World {
    Box::into_raw(Box::new(World::new()))
}
#[no_mangle]
pub unsafe extern "C" fn world_destroy(w: *mut World) {
    drop(Box::from_raw(w));
}
#[no_mangle]
pub extern "C" fn world_towers(w: &World, n: &mut i32) -> *const Tower {
    *n = w.towers.len() as i32;
    w.towers.as_ptr()
}
#[no_mangle]
pub extern "C" fn world_point(t: Tower, k: f32) -> V {
    t.point(k)
}
#[no_mangle]
pub extern "C" fn world_landings(w: &World, n: &mut i32) -> *const Landing {
    *n = w.landings.len() as i32;
    w.landings.as_ptr()
}
#[no_mangle]
pub extern "C" fn world_route(w: &World, i: usize, n: &mut i32, kind: &mut i32) -> *const Node {
    if let Some(r) = w.routes.get(i) {
        *n = r.nodes.len() as i32;
        *kind = r.kind;
        r.nodes.as_ptr()
    } else {
        std::ptr::null()
    }
}
#[no_mangle]
pub extern "C" fn world_block(w: &mut World, p: V, axis: V, half: V) -> i32 {
    // A house may overhang a path. Always reserve clearance above its centre.
    let block = Block { p, axis, half };
    let r = half.len() + 1.65;
    for x in key(p.x - r)..=key(p.x + r) {
        for z in key(p.z - r)..=key(p.z + r) {
            if let Some(cell) = w.grid.0.get(&(x, z)) {
                if cell.triangles.iter().any(|t| {
                    t.center.y + 2.4 > p.y - half.y
                        && t.center.y < p.y + half.y + 0.1
                        && block.contains(t.center, 1.37)
                }) {
                    return 0;
                }
            }
        }
    }
    w.grid.add(p, r, |c| c.houses.push(block));
    1
}

#[no_mangle]
pub extern "C" fn world_occluder(w: &mut World, p: V, axis: V, half: V) {
    let block = Block { p, axis, half };
    w.grid
        .add(p, half.len() + 0.4, |cell| cell.obstacles.push(block));
}
#[no_mangle]
pub extern "C" fn world_below(w: &World, p: V) -> f32 {
    w.grid.floor(p, p.y).0
}

#[no_mangle]
pub extern "C" fn world_validate(w: &World) -> i32 {
    w.routes
        .iter()
        .flat_map(|r| r.nodes.iter())
        .filter(|n| {
            let q = w.grid.collide(n.p);
            (q - n.p).len() > 0.03 || (w.grid.floor(n.p, n.p.y + 0.1).0 - n.p.y).abs() > 0.11
        })
        .count() as i32
}
#[no_mangle]
pub extern "C" fn world_altitude(w: &mut World, value: i32) {
    w.altitude = value.clamp(-1, 1) as f32;
}
#[no_mangle]
pub extern "C" fn world_platform(w: &mut World, center: V, right: V, along: V) {
    let pts = [
        center - right - along,
        center + right - along,
        center + right + along,
        center - right + along,
    ];
    for i in 1..3 {
        let tri = Tri {
            a: pts[0],
            b: pts[i],
            c: pts[i + 1],
            center,
        };
        w.grid.add(center, right.len() + along.len(), |cell| {
            cell.triangles.push(tri)
        });
    }
}
#[no_mangle]
pub extern "C" fn world_alight(w: &mut World, p: V, facing: f32) -> Player {
    w.safe = p;
    w.reset(false);
    w.player.facing = facing;
    w.accum = 0.;
    w.player
}
#[no_mangle]
pub extern "C" fn world_eject(w: &mut World, p: V, vel: V, safe: V) -> Player {
    // The cabin was driving the visible rider. Start a fresh airborne state
    // without inheriting the boarding platform's jump buffer or ground grace.
    w.safe = safe;
    w.accum = 0.;
    w.air = 0.;
    w.grace = 0.;
    w.press = false;
    w.player = Player {
        p,
        vel,
        facing: vel.x.atan2(vel.z),
        shadow: -1000.,
        ..Default::default()
    };
    w.player
}
#[no_mangle]
pub extern "C" fn world_tick(
    w: &mut World,
    dt: f32,
    dir: V,
    run: i32,
    jump: i32,
    reset: i32,
) -> Player {
    if reset != 0 {
        w.reset(reset == 2);
    }
    w.accum += dt.clamp(0., 0.125);
    w.press |= jump != 0;
    const STEP: f32 = 1. / 120.;
    while w.accum >= STEP {
        w.step(dir.unit(), run != 0, STEP);
        w.accum -= STEP;
    }
    w.player
}
#[no_mangle]
pub extern "C" fn world_camera(w: &World, eye: V, offset: V) -> f32 {
    let len = (offset.dot(offset) + offset.y * offset.y).sqrt().max(0.01);
    let mut s = 0.12;
    while s < len {
        let p = eye + offset * (s / len);
        if let Some(c) = w.grid.cell(p) {
            if c.houses
                .iter()
                .chain(&c.obstacles)
                .any(|&b| b.contains(p, 0.24) && (p.y - b.p.y).abs() < b.half.y + 0.27)
                || c.triangles.iter().any(|t| {
                    t.height(p)
                        .is_some_and(|h| p.y >= h - 1.3 && p.y <= h + 0.19)
                })
            {
                return (s - 0.18).max(0.32).min(len);
            }
        }
        s += 0.12;
    }
    len
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn jump_glide_and_land() {
        let mut w = World::new();
        let forward = v(-0.114, 0., 1.);
        let start = w.player.p.y;
        for i in 0..24 {
            world_tick(&mut w, 1. / 60., forward, 0, (i == 0) as i32, 0);
        }
        assert!(w.player.p.y > start + 1.4);
        for i in 0..24 {
            world_tick(&mut w, 1. / 60., forward, 0, (i == 0) as i32, 0);
        }
        assert!(w.player.gliding == 1 && w.player.open > 0.99);
        for _ in 0..150 {
            world_tick(&mut w, 1. / 60., forward, 0, 0, 0);
        }
        assert!(w.player.grounded == 1 && w.player.gliding == 0 && w.player.open == 0.);
    }
    #[test]
    fn glide_over_mist_and_climb() {
        let mut w = World::new();
        let safe = w.safe;
        world_eject(&mut w, v(300., -94., 300.), v(0., -4., 0.), safe);
        world_tick(&mut w, 1./60., V::default(), 0, 1, 0);
        world_altitude(&mut w,-1);
        for _ in 0..150 { world_tick(&mut w, 1./60., V::default(), 0, 0, 0); }
        assert_eq!(w.player.p.y, -94.95);
        assert_eq!(w.player.gliding, 1);
        world_altitude(&mut w,1);
        for _ in 0..60 { world_tick(&mut w, 1./60., V::default(), 0, 0, 0); }
        assert!(w.player.p.y > -90.);
    }
    #[test]
    fn cabin_exit_uses_next_press_for_flight() {
        let mut w = World::new();
        let safe = w.safe;
        let p = safe + v(0., 20., 0.);
        let vel = v(7., 6., 3.);
        w.press = true;
        world_eject(&mut w, p, vel, safe);
        let dt = 1. / 60.;
        let a = world_tick(&mut w, dt, V::default(), 0, 0, 0);
        assert!(a.p.y > p.y && a.grounded == 0 && a.gliding == 0);
        let a = world_tick(&mut w, dt, V::default(), 0, 1, 0);
        assert_eq!(a.gliding, 1);
        let a = world_tick(&mut w, dt, V::default(), 0, 1, 0);
        assert!(a.gliding == 0 && a.vel.y < 0.);
        let a = world_tick(&mut w, dt, V::default(), 0, 0, 1);
        assert!((a.p - safe).len() < 0.1 && a.grounded == 1);
    }
    #[test]
    fn doubled_height_and_sprint() {
        let mut w = World::new();
        let start = w.player.p.y;
        let mut peak = 0f32;
        for i in 0..140 {
            let a = world_tick(&mut w, 1. / 120., V::default(), 0, (i == 0) as i32, 0);
            peak = peak.max(a.p.y - start);
        }
        assert!((peak - 2. * 1.609375).abs() < 0.001, "{peak}");
        for _ in 0..90 {
            world_tick(&mut w, 1. / 120., v(0., 0., 1.), 1, 0, 0);
        }
        assert!((w.player.vel.len() - 19.4).abs() < 0.001);
    }
    #[test]
    fn flight_control_and_fold() {
        let mut w = World::new();
        world_altitude(&mut w, 1);
        for i in 0..150 {
            world_tick(
                &mut w,
                1. / 120.,
                v(0., 0., 1.),
                0,
                (i == 0 || i == 32) as i32,
                0,
            );
        }
        assert!(w.player.p.y > 7. && w.player.vel.y > 8.);
        world_altitude(&mut w, -1);
        for _ in 0..100 {
            world_tick(&mut w, 1. / 120., v(0., 0., 1.), 0, 0, 0);
        }
        assert!(w.player.vel.y < -8. && w.player.gliding == 1);
        for i in 0..18 {
            world_tick(&mut w, 1. / 120., V::default(), 0, (i == 0) as i32, 0);
        }
        assert!(w.player.vel.y < -11. && w.player.gliding == 0 && w.player.open == 0.);
        world_tick(&mut w, 0.02, V::default(), 0, 1, 0);
        assert_eq!(w.player.gliding, 1);
    }
    #[test]
    fn landing_seams_and_corners() {
        let w = World::new();
        assert_eq!(w.landings.len(), 58);
        for j in &w.landings {
            let bridge = &w.routes[j.bridge as usize].nodes;
            let cut = j.cut as usize;
            let span = bridge[cut];
            let dir = if cut < bridge.len() / 2 { 1. } else { -1. };
            let road = &w.routes[j.road as usize].nodes;
            for i in 0..9 {
                let node = road[j.first as usize + i];
                let edge = node.p + node.right * node.width;
                let end = span.p + span.right * (dir * span.width * (1. - i as f32 * 0.25));
                for (a, b) in [(j.points[0][i], edge), (j.points[8][i], end)] {
                    assert!((a - b).len() < 0.0001 && (a.y - b.y).abs() < 0.0001);
                }
            }
            for pair in j.points.windows(2) {
                for i in 0..8 {
                    let a = pair[0][i];
                    let b = pair[1][i];
                    let c = pair[1][i + 1];
                    let d = pair[0][i + 1];
                    for (s, t) in [(b, c), (c, d)] {
                        assert!((s - a).cross(t - a) > 0.001, "Folded landing {}", j.bridge);
                        let mid = (a + s + t) * (1. / 3.);
                        assert!((w.grid.floor(mid, mid.y + 0.02).0 - mid.y).abs() < 0.001);
                    }
                }
            }
        }
    }
    #[test]
    fn connected_decks() {
        let w = World::new();
        for r in &w.routes {
            for a in &r.nodes {
                let h = w.grid.floor(a.p, a.p.y + 0.08).0;
                assert!((h - a.p.y).abs() < 0.09);
            }
        }
        for r in w.routes.iter().filter(|r| r.kind != 0) {
            for a in [r.nodes.first().unwrap(), r.nodes.last().unwrap()] {
                let count = w
                    .routes
                    .iter()
                    .filter(|q| !std::ptr::eq(*q, r))
                    .filter(|q| {
                        q.nodes
                            .iter()
                            .any(|n| (n.p - a.p).len() < 1.6 && (n.p.y - a.p.y).abs() < 0.6)
                    })
                    .count();
                assert!(count > 0, "dangling {:?}", a.p);
            }
        }
    }
    #[test]
    fn every_route_can_be_run() {
        let mut w = World::new();
        for i in 0..w.routes.len() {
            let nodes = w.routes[i].nodes.clone();
            w.safe = nodes[0].p;
            w.reset(false);
            for n in nodes.iter().skip(1) {
                for j in 0..90 {
                    let delta = n.p - w.player.p;
                    if delta.len() < 0.41 {
                        break;
                    }
                    w.step(delta.unit(), true, 1. / 120.);
                    assert!(
                        w.player.grounded == 1 && j < 89 && (w.player.p.y - n.p.y).abs() < 2.,
                        "Route {i} at {}, p={:?}, goal={:?}",
                        n.distance,
                        w.player.p,
                        n.p
                    );
                }
            }
        }
    }
    #[test]
    fn steering_and_input_edges() {
        let mut w = World::new();
        let origin = w.player.p;
        for _ in 0..60 {
            world_tick(&mut w, 1. / 60., v(0., 0., 1.), 0, 0, 0);
        }
        let walk = (w.player.p - origin).len();
        w.reset(true);
        for _ in 0..60 {
            world_tick(&mut w, 1. / 60., v(0., 0., 1.), 1, 0, 0);
        }
        assert!((w.player.p - origin).len() > walk * 1.9);
        w.reset(true);
        world_tick(&mut w, 0.001, V::default(), 0, 1, 0);
        world_tick(&mut w, 0.016, V::default(), 0, 0, 0);
        assert!(w.player.vel.y > 0. && w.player.gliding == 0);
        world_tick(&mut w, 0.02, v(1., 0., 0.), 0, 1, 0);
        for _ in 0..6 {
            world_tick(&mut w, 0.02, v(1., 0., 0.), 0, 0, 0);
        }
        assert!(w.player.gliding == 1 && w.player.vel.x > 8.);
    }
    #[test]
    fn wall_and_camera_clearance() {
        let mut w = World::new();
        let p = w.player.p + v(2.9, 2., 0.);
        assert_eq!(world_block(&mut w, p, v(1., 0., 0.), v(0.3, 2., 1.)), 1);
        let boom = world_camera(&w, w.player.p + v(0., 1., 0.), v(5., 0., 0.));
        assert!(boom > 1.5 && boom < 2.6);
        for _ in 0..60 {
            world_tick(&mut w, 1. / 60., v(1., 0., 0.), 1, 0, 0);
        }
        assert!(w.player.p.x < p.x - 0.57);
    }
    #[test]
    fn walk_off_and_recover() {
        let mut w = World::new();
        for _ in 0..100 {
            world_tick(&mut w, 1. / 60., v(1., 0., 0.), 1, 0, 0);
        }
        assert!(w.player.grounded == 0 && w.player.p.y < 0.);
        for _ in 0..200 {
            world_tick(&mut w, 1. / 60., V::default(), 0, 0, 0);
        }
        assert_eq!(w.player.grounded, 1);
    }
}
