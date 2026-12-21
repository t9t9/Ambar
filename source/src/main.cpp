#include "menu.hpp"
#include "tour.hpp"
#include "city.hpp"
#include "traveler.hpp"
#include "lanterns.hpp"
#include "audio.hpp"
#include <windowsx.h>
#include <chrono>

namespace {
using Clock = std::chrono::steady_clock;
struct Input : Frontend {
    bool keys[256]{};
    bool drag = false, jump = false, reset = false, home = false, capture = false, fullscreen = false;
    bool active = true, paused = false, quality = false;
    bool use = false, muted = false;
    int stop = -1;
    POINT anchor{};
    float yaw = -.072f, pitch = .024f, zoom = 6.4f;
    RECT previous{};
    void clear() {
        std::fill_n(keys, 256, false);
        drag = false;
        jump = use = reset = home = false;
        stop = -1;
        if (GetCapture()) {
            ReleaseCapture();
            SetCursor(LoadCursor(nullptr, IDC_ARROW));
        }
    }
    bool touring = false, returnMenu = false, boats = false;
    float tourTime = 0;
    void toggleTour(bool fleet = false) {
        clear();
        if (touring && fleet != boats) {
            boats = fleet;
            tourTime = 0;
            paused = false;
            return;
        }
        boats = fleet;
        if (!touring) {
            returnMenu = menu;
            menu = false;
            tourTime = 0;
        } else
            menu = returnMenu;
        touring = !touring;
        if (!touring)
            boats = false;
        paused = false;
    }
    void mainMenu() {
        touring = boats = false;
        clear();
        menu = true;
        guide = paused = false;
        selected = 0;
    }
    void toggleGuide() {
        clear();
        guide = !guide;
    }
    void activate(HWND window) {
        clear();
        if (guide)
            guide = false;
        else if (selected == 0) {
            menu = paused = false;
            started = true;
        } else if (selected == 1)
            guide = true;
        else if (selected == 2)
            toggleTour();
        else if (window)
            PostMessage(window, WM_CLOSE, 0, 0);
    }
} input;
void toggleFullscreen(HWND window) {
    input.fullscreen = !input.fullscreen;
    if (input.fullscreen) {
        GetWindowRect(window, &input.previous);
        MONITORINFO mi{sizeof(mi)};
        GetMonitorInfo(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &mi);
        RECT r = mi.rcMonitor;
        SetWindowLongPtr(window, GWL_STYLE, WS_POPUP | WS_VISIBLE);
        SetWindowPos(window, HWND_TOP, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_FRAMECHANGED);
    } else {
        RECT r = input.previous;
        SetWindowLongPtr(window, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE);
        SetWindowPos(window, HWND_NOTOPMOST, r.left, r.top, r.right - r.left, r.bottom - r.top,
                     SWP_FRAMECHANGED);
    }
}
LRESULT CALLBACK handle(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    switch (msg) {
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    case WM_ACTIVATEAPP:
        input.active = w != 0;
        if (!w)
            input.clear();
        return 0;
    case WM_KEYDOWN:
        if (l & (1u << 30))
            return 0;
        if ((w == 'T' || w == 'B') && !input.guide) {
            input.toggleTour(w == 'B');
            return 0;
        }
        if (input.touring && !input.guide && w != VK_ESCAPE && w != 'H' && w != VK_F1 && w != VK_F9 &&
            w != VK_F11 && w != VK_F2 && w != 'P' && w != 'M')
            return 0;
        if (input.visible()) {
            if (w == VK_RETURN)
                input.activate(hwnd);
            else if (w == VK_ESCAPE)
                input.mainMenu();
            else if (w == 'H' || w == VK_F1)
                input.toggleGuide();
            else if (!input.guide && (w == VK_UP || w == VK_DOWN))
                input.selected = (input.selected + (w == VK_UP ? 3 : 1)) % 4;
            else if (w == VK_F11)
                toggleFullscreen(hwnd);
            else if (w == VK_F9)
                input.capture = true;
            else if (w == VK_F2)
                input.quality = true;
            else if (w == 'M')
                input.muted = !input.muted;
            return 0;
        }
        if (w < 256)
            input.keys[w] = true;
        if (!input.paused && w >= '1' && w <= '6')
            input.stop = int(w - '1');
        switch (w) {
        case 'F':
            input.use = !input.paused;
            break;
        case 'M':
            input.muted = !input.muted;
            break;
        case VK_ESCAPE:
            input.mainMenu();
            break;
        case 'H':
        case VK_F1:
            input.toggleGuide();
            break;
        case VK_F2:
            input.quality = true;
            break;
        case VK_F11:
            toggleFullscreen(hwnd);
            break;
        case VK_F9:
            input.capture = true;
            break;
        case VK_SPACE:
            input.jump = !input.paused;
            break;
        case VK_HOME:
            input.home = true;
            break;
        case 'R':
            input.reset = true;
            break;
        case 'P':
            input.paused = !input.paused;
            break;
        }
        return 0;
    case WM_KEYUP:
        if (w < 256)
            input.keys[w] = false;
        return 0;
    case WM_LBUTTONDOWN:
        if (input.visible()) {
            int index = input.hit(hwnd, GET_X_LPARAM(l), GET_Y_LPARAM(l));
            if (index >= 0) {
                if (!input.guide)
                    input.selected = index;
                input.activate(hwnd);
            }
        }
        return 0;
    case WM_RBUTTONDOWN:
        if (input.visible() || input.touring)
            return 0;
        input.drag = true;
        GetCursorPos(&input.anchor);
        SetCapture(hwnd);
        SetCursor(nullptr);
        return 0;
    case WM_RBUTTONUP:
        input.drag = false;
        ReleaseCapture();
        SetCursor(LoadCursor(nullptr, IDC_ARROW));
        return 0;
    case WM_CAPTURECHANGED:
        input.drag = false;
        return 0;
    case WM_SETCURSOR:
        if (input.drag) {
            SetCursor(nullptr);
            return TRUE;
        }
        break;
    case WM_MOUSEMOVE:
        if (input.visible()) {
            int index = input.hit(hwnd, GET_X_LPARAM(l), GET_Y_LPARAM(l));
            if (index >= 0 && !input.guide)
                input.selected = index;
            return 0;
        }
        if (input.drag) {
            POINT cur{};
            GetCursorPos(&cur);
            int x = cur.x - input.anchor.x, y = cur.y - input.anchor.y;
            input.yaw += x * .0042f;
            input.pitch = std::clamp(input.pitch + y * .0034f, -.73f, 1.34f);
            if (x || y)
                SetCursorPos(input.anchor.x, input.anchor.y);
        }
        return 0;
    case WM_MOUSEWHEEL:
        if (input.visible() || input.touring)
            return 0;
        input.zoom = std::clamp(input.zoom * expf(-GET_WHEEL_DELTA_WPARAM(w) * .00112f), 2.55f, 34.f);
        return 0;
    }
    return DefWindowProc(hwnd, msg, w, l);
}
HWND createWindow(HINSTANCE instance) {
    SetProcessDPIAware();
    WNDCLASS wc{};
    wc.lpfnWndProc = handle;
    wc.hInstance = instance;
    wc.lpszClassName = L"AmbarCityWindow";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
    RegisterClass(&wc);
    RECT work{};
    SystemParametersInfo(SPI_GETWORKAREA, 0, &work, 0);
    int w = min(int((work.right - work.left) * .9), 1740),
        h = min(int((work.bottom - work.top) * .88), w * 9 / 16);
    RECT r{0, 0, w, h};
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    HWND window = CreateWindow(wc.lpszClassName,
                               tr(L"ÁMBAR   ·   빛의 도시      |      H  조작 안내",
                                  L"ÁMBAR   ·   City of Light      |      H  Controls"),
                               WS_OVERLAPPEDWINDOW, (work.right + work.left - r.right + r.left) / 2,
                               (work.bottom + work.top - r.bottom + r.top) / 2, r.right - r.left,
                               r.bottom - r.top, nullptr, nullptr, instance, nullptr);
    if (!window)
        throw std::runtime_error("Window creation failed");
    return window;
}
struct Game {
    WorldPtr world{world_create(), world_destroy};
    Renderer gfx;
    Traveler traveler;
    LanternFleet fleet;
    Tram tram;
    Audio audio;
    AcousticScene sound;
    vector<Cable> lines;
    Mesh live;
    Player player{};
    float time = 0, zoom = input.zoom, boom = zoom;
    float menuTime = 0;
    V launchOffset{};
    float launchAge = 1;
    V visualFoot() const { return player.p + launchOffset * (1 - Tram::smooth(launchAge / .145f)); }
    int quality = 1;
    void init(HWND window, bool warp) {
        gfx.init(window, warp);
        Mesh map;
        city::make(map, world.get(), lines);
        tram.init(world.get(), map);
        fleet.init(world.get(), map);
        // Live sessions vary, while offscreen replay stays frame-reproducible.
        if (window) {
            u32 session = static_cast<u32>(GetTickCount64());
            for (auto& lane : fleet.lanes)
                lane.seed ^= session;
        }
        logFile << "Boat lanes: " << fleet.lanes.size() << std::endl;
        logFile << "Centreline collision failures: " << world_validate(world.get()) << std::endl;
        logFile << map.v.size() << " vertices, " << map.ix.size() / 3 << " triangles, " << map.lights.size()
                << " lights, " << map.batches.size() << " batches, " << lines.size() << " cable lines"
                << std::endl;
        gfx.upload(gfx.fixed, map, false);
        player = world_tick(world.get(), 0, {}, 0, 0, 0);
        tram.locate(player);
    }
    Camera orbit(float dt) {
        V forward = heading(input.yaw);
        float pitch = input.pitch + player.open * (.164f - traveler.pitch * .49f);
        V dir = forward * cosf(pitch) - Y * sinf(pitch);
        zoom = mix(zoom, input.zoom, 1 - expf(-12 * dt));
        V target = visualFoot() + Y * (min(2.17f, .86f + .225f * zoom) + .42f * player.open);
        float size = zoom * (1 + .48f * player.open);
        V pivot = visualFoot() + Y * 1.26f;
        V span = target - dir * size - pivot;
        if (tram.on >= 0) {
            float r = std::clamp(zoom * 1.38f, 4.7f, 28.f);
            V at = player.p + Y * 1.61f;
            return {at - dir * r, dir, 1.02f};
        }
        if (pivot.y + span.y < LanternFleet::water + .22f)
            span.y = LanternFleet::water + .22f - pivot.y;
        float len = world_camera(world.get(), pivot, span);
        boom = min(len, mix(boom, len, 1 - expf(-9 * dt)));
        V eye = pivot + unit(span) * boom;
        eye.y = max(eye.y, LanternFleet::water + .22f);
        return {eye, eye.y < LanternFleet::water + .25f ? unit(target - eye) : dir,
                .958f + player.open * .096f};
    }
    void display(Camera c, float dt) {
        input.paint(gfx);
        live.clear();
        float sceneTime = input.menu ? menuTime : time + (input.touring ? input.tourTime : 0);
        Tram traffic = tram;
        if (input.touring)
            traffic.clock = fmodf(traffic.clock + input.tourTime, Tram::period);
        city::transit(live, lines, sceneTime, c.p);
        fleet.draw(live, c.p, sceneTime, world.get());
        for (int i = 0; i < Tram::count; i++)
            traffic.cabin(live, i, c.p);
        if (!input.menu && !input.touring) {
            Player pose = player;
            pose.p = visualFoot();
            traveler.draw(live, pose, dt, time, world.get());
        }
        gfx.hud(!input.touring && player.grounded ? tram.hud() : std::pair<std::wstring, std::wstring>{});
        motes(live, c.p, sceneTime);
        Player hero = player;
        if (input.touring || input.menu)
            hero.p.y = hero.shadow = -1000;
        gfx.render(c, hero, sceneTime, live);
    }
    Camera tourCamera() const {
        return input.boats ? fleet.watch(time + input.tourTime) : Tour::at(input.tourTime);
    }
    void screen(float dt) {
        if (input.touring) {
            if (!input.paused && !input.guide)
                input.tourTime += dt;
            display(tourCamera(), 0);
        } else if (input.menu) {
            menuTime += dt;
            float drift = sinf(menuTime * .083f);
            display({{-5 + drift * 4, 31 + 1.3f * drift, -20}, unit({.28f - drift * .049f, -.28f, 1}), 1.06f},
                    0);
        } else {
            float elapsed = input.paused || input.guide ? 0 : dt;
            if (elapsed > 0)
                advance(elapsed);
            display(orbit(elapsed), elapsed);
        }
    }
    void advance(float dt) {
        Player prior = player;
        launchAge += dt;
        if (input.home) {
            input.yaw = -.072f;
            input.pitch = .024f;
            input.zoom = 6.4f;
        }
        V f = heading(input.yaw);
        V dir = f * float(input.keys['W'] - input.keys['S']) +
                f.right() * float(input.keys['D'] - input.keys['A']);
        if (input.home || input.reset)
            tram.reset();
        world_altitude(world.get(), input.keys['E'] - input.keys['Q']);
        if (tram.on >= 0 && input.jump) {
            player = tram.jumpOff(world.get(), f, dir);
            // Smooth the visual vault over the rail while physics already
            // accepts a second jump press, even on the very next tick.
            launchOffset = prior.p - player.p;
            launchAge = dt;
            input.jump = input.use = false;
            input.stop = -1;
        }
        if (tram.on < 0)
            player = world_tick(world.get(), dt, dir, input.keys[VK_SHIFT], input.jump,
                                input.home ? 2 : input.reset);
        if (player.grounded || input.home || input.reset)
            launchAge = 1;
        int before = tram.on;
        tram.tick(dt, world.get(), player, input.use, input.stop, input.yaw);
        if (before < 0 && tram.on >= 0)
            input.pitch = .126f;
        input.use = false;
        input.stop = -1;
        input.home = input.reset = input.jump = false;
        time += dt;
        traveler.simulate(player, dt, time);
        sound.update(player, prior, tram, lines, heading(input.yaw).right(), time,
                     before < 0 && tram.on >= 0);
    }
    void verifyTransit() {
        // Run the entire circuit, including waiting, a manual exit, and
        // selecting a stop before arrival. Do this on a copy of the timetable.
        Tram route = tram;
        Player a = player;
        float yaw = 0;
        auto require = [](bool pass) {
            if (!pass)
                throw std::runtime_error("Tram regression");
        };
        for (int i = 0; i < Tram::count; ++i) {
            route.reset();
            route.clock = Tram::dwell + .3f;
            a = world_alight(world.get(), route.stops[i].road, 0);
            auto tick = [&](bool f = false, int select = -1) {
                route.tick(1 / 60.f, world.get(), a, f, select, yaw);
            };
            tick(true);
            require(route.waiting == i);
            for (int j = 0; j < 430 && route.on < 0; j++)
                tick();
            require(route.on == i);
            for (int j = 0; j < 240; j++)
                tick();
            require(!route.stopped() && length(a.p - route.position(i, route.progress())) < .03f);
            for (float phase : {.18f, .5f, .86f}) {
                Tram test = route;
                test.clock = Tram::dwell + Tram::travel * phase;
                test.booked = Tram::next(i);
                auto exit = test.jumpOff(world.get(), heading(yaw), {});
                require(test.on < 0 && test.booked < 0 && !exit.grounded && !exit.gliding);
                for (int j = 0; j < 9; j++)
                    exit = world_tick(world.get(), 1 / 60.f, {}, 0, 0, 0);
                exit = world_tick(world.get(), 1 / 60.f, {}, 0, 1, 0);
                require(exit.gliding && !exit.grounded);
            }
            if (i % 3 == 0)
                tick(true);
            if (i % 3 == 1)
                tick(false, Tram::next(i));
            for (int j = 0; j < 400 && !route.stopped(); j++)
                tick();
            if (i % 3 == 2)
                tick(true);
            require(route.on < 0 && a.grounded && length(a.p - route.stops[Tram::next(i)].road) < .4f);
            for (int j = 0; j < 30; j++)
                a = world_tick(world.get(), 1 / 60.f, heading(yaw), 0, 0, 0);
            require(a.grounded && length(a.p - route.stops[Tram::next(i)].road) > 1.5f);
        }
        logFile << "6 stations: boarding, 18 airborne exits, station exits and walking passed" << std::endl;
        player = world_tick(world.get(), 0, {}, 0, 0, 2);
    }
    void photos(int w, bool all) {
        fs::create_directories(L"shots");
        gfx.resize(w, w * 9 / 16, 1.6f);
        auto shot = [&](Camera cam, const wchar_t* file) {
            display(cam, 1 / 60.f);
            gfx.save(fs::path(L"shots") / file);
        };
        shot(orbit(.1f), L"arrival.png");
        if (!all)
            return;
        auto press = [](WPARAM key) {
            handle(nullptr, WM_KEYDOWN, key, 0);
            handle(nullptr, WM_KEYUP, key, 0);
        };
        input.mainMenu();
        screen(0);
        gfx.save(L"shots/menu.png");
        press(VK_DOWN);
        press(VK_RETURN);
        if (!input.guide || !input.menu)
            throw std::runtime_error("Menu selection failed");
        screen(.1f);
        gfx.save(L"shots/help.png");
        press('H');
        press(VK_UP);
        press(VK_RETURN);
        if (!input.started || input.visible() || time != 0)
            throw std::runtime_error("Start menu failed");
        int seen = 0;
        for (auto& lane : fleet.lanes)
            for (int i = 0; i < 40; ++i) {
                int n = LanternFleet::count(lane, i);
                if (n < 3 || n > 6)
                    throw std::runtime_error("Lantern count");
                seen |= 1 << (n - 3);
                float start = LanternFleet::cycle * i - lane.offset;
                auto first = LanternFleet::at(lane, start + LanternFleet::release(0));
                auto last = LanternFleet::at(lane, start + LanternFleet::release(n - 1));
                if (first.speed > 0 || last.speed > 0 || length(flat(first.dir) - flat(last.dir)) > .001f)
                    throw std::runtime_error("Boat moving during release");
            }
        if (seen != 15)
            throw std::runtime_error("Lantern variation");
        for (int i = 0; i < 7500; ++i) {
            Camera view = fleet.watch(i / 30.f);
            if (length(view.dir) < .99f || world_camera(world.get(), view.p - Y * .3f, Y * .6f) < .59f)
                throw std::runtime_error("Lantern camera blocked");
        }
        logFile << "Boat stop, 3-6 lanterns and camera checks passed" << std::endl;
        press('B');
        if (!input.touring || !input.boats)
            throw std::runtime_error("Boat tour missing");
        for (int tick : {0, 38, 76, 85, 95, 106, 118, 128, 138, 148, 168, 188, 201}) {
            input.tourTime = tick * .1f;
            screen(0);
            gfx.save(fs::path("shots") / ("boat" + std::to_string(tick) + ".png"));
        }
        press('B');
        if (input.touring || time != 0)
            throw std::runtime_error("Boat tour return");
        press('T');
        int blocked = 0;
        for (int j = 0; j < int(Tour::period * 30); ++j) {
            float t = j / 30.f;
            Camera c = Tour::at(t);
            if (world_camera(world.get(), c.p - Y * 3.f, Y * 6) < 5.99f) {
                if (blocked++ % 10 == 0)
                    logFile << "Blocked at " << t << std::endl;
            }
            if (j % 420 == 0) {
                input.tourTime = t;
                screen(0);
                gfx.save(fs::path("shots") / ("tour" + std::to_string(j / 420) + ".png"));
            }
        }
        press('T');
        if (input.touring || input.visible() || time != 0 || tram.clock != 0)
            throw std::runtime_error("Tour return failed");
        logFile << "Tour blocked samples: " << blocked << std::endl;
        if (blocked)
            throw std::runtime_error("Tour path obstructed");
        verifyTransit();
        int jointCount;
        auto joints = world_landings(world.get(), &jointCount);
        int samples = 0;
        for (int idx = 0; idx < jointCount; ++idx) {
            const auto& j = joints[idx];
            if (idx == 0 || idx == 2 || idx == 8) {
                auto& p = j.points;
                V center = p[4][4], along = flat(p[8][4] - p[0][4]), side = along.right();
                V eye = center + along * 10 + Y * 6.8f + side * 2.65f;
                if (idx == 2)
                    eye = center + along * 7 + Y * 2.15f;
                if (idx == 8)
                    eye = center + side * 11 + Y * 3 + along * 3;
                input.toggleTour();
                shot({eye, unit(center - eye), 1.08f}, idx == 0   ? L"landing.png"
                                                       : idx == 2 ? L"approach.png"
                                                                  : L"abutment.png");
                input.toggleTour();
            }
            for (int lane : {2, 4, 6})
                for (int sign : {-1, 1}) {
                    int n, k;
                    const Node* road = world_route(world.get(), j.road, &n, &k);
                    const Node* bridge = world_route(world.get(), j.bridge, &n, &k);
                    int step = j.cut < n / 2 ? 1 : -1;
                    V path[11];
                    path[0] = road[j.first + lane].p;
                    for (int row = 0; row < 9; ++row)
                        path[row + 1] = j.points[row][lane];
                    Node exit = bridge[j.cut + step * 2];
                    path[10] = exit.p + exit.right * (exit.w * (1.f - .25f * lane) * step);
                    auto target = [&](int i) { return path[sign > 0 ? i : 10 - i]; };
                    Player a = world_alight(world.get(), target(0), 0);
                    for (int i = 1; i <= 10; ++i) {
                        for (int frame = 0; frame < 180; ++frame) {
                            V dir = target(i) - a.p;
                            dir.y = 0;
                            if (length(dir) < .23f)
                                break;
                            a = world_tick(world.get(), 1 / 120.f, flat(dir), 0, 0, 0);
                            if (!a.grounded || frame == 179) {
                                logFile << "Junction failure " << idx << " bridge " << j.bridge << " dir "
                                        << sign << " lane " << lane << " part " << i << std::endl;
                                throw std::runtime_error("Landing traversal failed");
                            }
                        }
                    }
                    ++samples;
                }
        }
        logFile << "Landing crossings: " << samples << std::endl;
        player = world_tick(world.get(), 0, {}, 0, 0, 2);
        for (int i = 0; i < 128; i++) {
            input.keys['W'] = i < 55;
            input.keys['D'] = i >= 55;
            if (i == 61)
                input.use = true;
            advance(1 / 30.f);
            if (i == 53)
                shot(orbit(1), L"station.png");
        }
        if (tram.on != 0)
            throw std::runtime_error("Entry boarding failed");
        input.keys['W'] = input.keys['D'] = false;
        input.stop = 2;
        for (int i = 0; i < 520; i++) {
            advance(1 / 30.f);
            if (i == 90) {
                shot(orbit(1), L"tram.png");
                V dir = tram.direction(tram.on), focus = player.p + Y * 2.05f;
                V eye = focus - dir * 3.43f + dir.right() * 7.72f + Y * 1.87f;
                shot({eye, unit(focus - eye), .84f}, L"cabin.png");
                eye = focus + dir * 6.52f - dir.right() * 2.83f - Y * .71f;
                shot({eye, unit(focus - eye), .94f}, L"cabin-front.png");
            }
            if (i == 18) {
                press('T');
                screen(.05f);
                press('P');
                screen(.05f);
                if (input.tourTime != .05f)
                    throw std::runtime_error("Tour pause failed");
                press('T');
                if (input.touring || tram.on != 0 || tram.booked != 2)
                    throw std::runtime_error("Tour changed rider");
                auto checkpoint = tram;
                Player rider = player;
                float when = time;
                press(VK_ESCAPE);
                screen(.075f);
                if (!input.menu || tram.clock != checkpoint.clock || tram.booked != 2)
                    throw std::runtime_error("Menu changed timetable");
                press(VK_RETURN);
                press(VK_SPACE);
                for (int j = 0; j < 12; ++j)
                    advance(1 / 60.f);
                if (tram.on >= 0 || tram.booked >= 0 || player.grounded || player.gliding ||
                    player.vel.y <= 0)
                    throw std::runtime_error("Tram exit failed");
                shot(orbit(.2f), L"jump-off.png");
                press(VK_SPACE);
                input.keys['E'] = true;
                for (int j = 0; j < 45; ++j)
                    advance(1 / 60.f);
                input.keys['E'] = false;
                float oldYaw = input.yaw;
                input.yaw = player.facing + .46f;
                shot(orbit(1), L"climb.png");
                input.yaw = oldYaw;
                if (!player.gliding || player.vel.y < 7 || traveler.pitch <= 0)
                    throw std::runtime_error("Tram flight failed");
                press('H');
                screen(.075f);
                if (!input.guide || input.menu || !player.gliding)
                    throw std::runtime_error("Help failed");
                press('H');
                input.keys['Q'] = true;
                for (int j = 0; j < 74; ++j)
                    advance(1 / 60.f);
                input.keys['Q'] = false;
                shot(orbit(1), L"dive.png");
                if (!player.gliding || player.vel.y >= 0 || traveler.pitch >= 0)
                    throw std::runtime_error("Flight pitch failed");
                press(VK_SPACE);
                advance(1 / 60.f);
                if (player.gliding || player.vel.y >= 0)
                    throw std::runtime_error("Fold failed");
                logFile << "Menu, guide, resume, mid-ride jump, deploy, climb, dive and fold passed"
                        << std::endl;
                tram = checkpoint;
                player = rider;
                time = when;
                traveler.pitch = 0;
            }
        }
        if (tram.on >= 0 || length(player.p - tram.stops[2].road) > 1.f)
            throw std::runtime_error("Stop selection failed");
        logFile << "Arrived at stop 3" << std::endl;
        shot(orbit(1), L"platform.png");
        input.home = true;
        advance(1 / 60.f);
        for (int j = 0; j < 127; j++) {
            V dir = unit(V{.82f, 0, 1});
            player = world_tick(world.get(), 1 / 60.f, dir, 1, j == 8 || j == 35, 0);
            time += 1 / 60.f;
            traveler.simulate(player, 1 / 60.f, time);
        }
        if (!player.gliding)
            throw std::runtime_error("Flight replay did not open the canopy");
        logFile << "Glide " << player.gliding << " at " << player.p.x << ", " << player.p.y << ", "
                << player.p.z << std::endl;
        input.yaw = .41f;
        input.pitch = .235f;
        shot(orbit(1), L"flight.png");
        shot({{-5, 31, -20}, unit({.28f, -.28f, 1}), 1.06f}, L"city.png");
        shot({{-27, -9, 19}, unit({.87f, .27f, .36f}), 1.02f}, L"viaduct.png");
        // Drive the public movement API, with the actual generated building colliders.
        player = world_tick(world.get(), 0, {}, 0, 0, 2);
        auto route = [&](size_t index) {
            int n, k;
            auto p = world_route(world.get(), index, &n, &k);
            return Route{p, n, k};
        };
        auto navigate = [&](const Route& r, float start, float end) {
            int ticks = 0;
            for (float s = start; s < end; s += .83f) {
                auto target = r.at(s);
                while (length(V{target.p.x - player.p.x, 0, target.p.z - player.p.z}) > .68f) {
                    V dir = flat(target.p - player.p);
                    input.yaw = atan2f(dir.x, dir.z);
                    input.keys['W'] = input.keys[VK_SHIFT] = true;
                    advance(1 / 120.f);
                    if (++ticks > 10000 || !player.grounded) {
                        logFile << "Failed at " << s << " m  " << player.p.x << "," << player.p.y << ","
                                << player.p.z << std::endl;
                        throw std::runtime_error("Traversal lost the road");
                    }
                }
            }
            logFile << "Ran " << end - start << " m in " << ticks << " ticks. Height " << player.p.y
                    << std::endl;
        };
        Route entry = route(0), helix = route(1);
        navigate(entry, 24, entry.size());
        auto nearest = std::min_element(helix.p, helix.p + helix.n, [&](Node a, Node b) {
            return length(a.p - player.p) < length(b.p - player.p);
        });
        float at = nearest->s;
        navigate(helix, at, at + 76);
        input.pitch = .122f;
        input.zoom = 5.36f;
        shot(orbit(1), L"terrace.png");
        navigate(helix, at + 76, at + 239);
        shot(orbit(1), L"ascent.png");
        navigate(helix, at + 239, helix.size() - 1);
        input.yaw += .33f;
        input.pitch = .125f;
        input.zoom = 5.82f;
        shot(orbit(1), L"summit.png");
    }
    // A deterministic controller replay used to record the gameplay preview.
    // Its movement, camera, cloth and rendering use the interactive code paths.
    AcousticScene tourSound() const {
        AcousticScene result = sound;
        auto cam = tourCamera();
        Player listener{};
        listener.p = cam.p - Y;
        Tram traffic = tram;
        traffic.reset();
        traffic.justArrived = false;
        traffic.clock = fmodf(traffic.clock + input.tourTime, Tram::period);
        result.update(listener, listener, traffic, lines, flat(cam.dir.right()), time + input.tourTime,
                      false);
        return result;
    }
    void film(bool rehearsal, bool tour, bool boats) {
        HANDLE sink = GetStdHandle(STD_OUTPUT_HANDLE);
        if (!rehearsal && GetFileType(sink) != FILE_TYPE_PIPE)
            throw std::runtime_error("Pipe --film to an RGBA encoder");
        fs::create_directories(L"build");
        gfx.resize(rehearsal ? 864 : 1600, rehearsal ? 486 : 900, 1.5f);
        auto smooth = [](float a, float b, float t) {
            float s = sat((t - a) / (b - a));
            return s * s * (3 - 2 * s);
        };
        bool onGround = true, wasFlying = false;
        std::ofstream pcm("build/preview.pcm", std::ios::binary);
        if (!pcm)
            throw std::runtime_error("Cannot create preview soundtrack");
        int16_t buffer[3200];
        input.mainMenu();
        if (tour || boats) {
            input.toggleTour(boats);
            for (int i = 0; i < int((boats ? 20.f : Tour::period) * 30); ++i) {
                input.tourTime = i / 30.f;
                screen(0);
                audio.synth.render(buffer, 1600, tourSound());
                pcm.write((char*)buffer, sizeof buffer);
                gfx.writeFrame(sink);
            }
            logFile << "Tour recording complete" << std::endl;
            return;
        }
        for (int frame = 0; frame < 660; frame++) {
            float t = frame / 30.f;
            if (frame == 42)
                input.activate(nullptr);
            input.keys['W'] = (frame >= 51 && frame < 112) || frame >= 248;
            input.use = frame == 111;
            if (frame == 135)
                input.stop = 1;
            input.jump =
                frame == 204 || frame == 217 || frame == 390 || frame == 407 || frame == 510 || frame == 529;
            input.keys['E'] = (frame >= 218 && frame < 325) || (frame >= 409 && frame < 460);
            input.keys['Q'] = frame >= 466 && frame < 499;
            if (frame > 130 && frame < 204)
                input.yaw -= .004f;
            if (frame >= 204) {
                input.yaw = -.06f + 1.78f * smooth(6.8f, 10, t) + 2.28f * smooth(10, 15, t) +
                            2.1f * smooth(15, 21, t);
                input.pitch =
                    .126f + .22f * smooth(7, 9, t) - .24f * smooth(10, 13, t) + .19f * smooth(14, 18, t);
            }
            if (frame == 588)
                input.mainMenu();
            if (frame == 608)
                input.toggleGuide();
            screen(1 / 30.f);
            if (onGround != bool(player.grounded) || wasFlying != bool(player.gliding) || frame % 60 == 0) {
                logFile << "Frame " << frame << " ground=" << player.grounded << " gliding=" << player.gliding
                        << " riding=" << tram.on << " height=" << player.p.y << std::endl;
                onGround = player.grounded != 0;
                wasFlying = player.gliding != 0;
            }
            AcousticScene scene = sound;
            if (input.visible())
                scene.air = scene.walk = scene.cable = 0;
            audio.synth.render(buffer, 1600, scene);
            pcm.write((char*)buffer, sizeof buffer);

            if (!rehearsal)
                gfx.writeFrame(sink);
            else if (frame % 45 == 0 || frame == 659)
                gfx.save(fs::path(L"build") / (std::to_wstring(frame) + L".png"));
        }
        logFile << "660 frames complete." << std::endl;
    }
    int run(HWND window) {
        input.mainMenu();
        audio.start();
        ShowWindow(window, SW_SHOW);
        UpdateWindow(window);
        auto last = Clock::now();
        auto timer = last;
        int count = 0;
        while (true) {
            MSG msg;
            while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
                if (msg.message == WM_QUIT)
                    return 0;
                TranslateMessage(&msg);
                DispatchMessage(&msg);
            }
            RECT rc{};
            GetClientRect(window, &rc);
            if (!input.active || IsIconic(window) || rc.right < 8 || rc.bottom < 8) {
                sound.muted = true;
                audio.set(sound);
                WaitMessage();
                last = Clock::now();
                continue;
            }
            if (input.quality || gfx.width != rc.right || gfx.height != rc.bottom) {
                if (input.quality) {
                    quality = (quality + 1) % 3;
                    input.quality = false;
                }
                constexpr float factors[] = {1, 1.35f, 2};
                gfx.resize(rc.right, rc.bottom, factors[quality]);
            }
            auto now = Clock::now();
            float dt = min(.075f, std::chrono::duration<float>(now - last).count());
            last = now;
            screen(dt);
            AcousticScene mixState = input.touring ? tourSound() : sound;
            if (input.visible())
                mixState.air = mixState.walk = mixState.cable = 0;
            mixState.muted = input.muted || input.paused;
            audio.set(mixState);
            if (input.capture) {
                input.capture = false;
                fs::create_directories(L"shots");
                SYSTEMTIME st;
                GetLocalTime(&st);
                wchar_t name[100];
                swprintf_s(name, L"shots/Ambar-%04d%02d%02d-%02d%02d%02d-%03d.png", st.wYear, st.wMonth,
                           st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
                gfx.save(name);
            }
            gfx.present();
            count++;
            float elapsed = std::chrono::duration<float>(now - timer).count();
            if (elapsed > .75f) {
                wchar_t title[180];
                swprintf_s(title,
                           tr(L"ÁMBAR   ·   빛의 도시       |       H  조작 안내       ·       %.0f%%     "
                              L"%d fps     %s",
                              L"ÁMBAR   ·   City of Light       |       H  Controls       ·       %.0f%%     "
                              L"%d fps     %s"),
                           gfx.scale * 100, int(count / elapsed + .5f),
                           input.paused    ? tr(L"일시 정지", L"Paused")
                           : input.boats   ? tr(L"B  풍등 관람 종료", L"B  End boat tour")
                           : input.touring ? tr(L"T  관람 종료", L"T  End tour")
                                           : L"");
                SetWindowText(window, title);
                timer = now;
                count = 0;
            }
        }
    }
};
} // namespace
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR command, int) {
    std::wstring args(command);
    bool film = args.find(L"--film") != std::wstring::npos;
    bool offscreen = film || args.find(L"--capture") != std::wstring::npos;
    try {
        wchar_t exe[MAX_PATH];
        GetModuleFileName(nullptr, exe, MAX_PATH);
        fs::current_path(fs::path(exe).parent_path());
        logFile.open("Ambar.log", std::ios::trunc);
        check(CoInitializeEx(nullptr, COINIT_MULTITHREADED), "COM");
        // Private, process-scoped fonts. Nothing is installed on the host.
        for (int id : {102, 103}) {
            HRSRC resource = FindResourceW(instance, MAKEINTRESOURCEW(id), RT_RCDATA);
            DWORD count = 0;
            if (!resource || !AddFontMemResourceEx(LockResource(LoadResource(instance, resource)),
                                                   SizeofResource(instance, resource), nullptr, &count))
                throw std::runtime_error("Could not load embedded Pretendard font");
        }
        auto g = std::make_unique<Game>();
        HWND window = offscreen ? nullptr : createWindow(instance);
        g->init(window, args.find(L"--warp") != std::wstring::npos);
        if (film) {
            g->film(args.find(L"--test") != std::wstring::npos, args.find(L"--tour") != std::wstring::npos,
                    args.find(L"--boats") != std::wstring::npos);
            return 0;
        }
        if (offscreen) {
            g->photos(args.find(L"--small") != std::wstring::npos ? 1152 : 1920,
                      args.find(L"--all") != std::wstring::npos);
            return 0;
        }
        return g->run(window);
    } catch (const std::exception& e) {
        logFile << e.what() << std::endl;
        if (!offscreen)
            MessageBoxA(nullptr, e.what(), "Ambar", MB_ICONERROR);
        return 1;
    }
}
