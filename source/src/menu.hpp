#pragma once
#include "renderer.hpp"

// The pointer and the painter share a layout expressed in 900-high design units.
struct MenuLayout {
    float scale, left, top;
    MenuLayout(int w, int h, bool guide) {
        scale = min(w / (guide ? 1210.f : 650.f), h / 900.f);
        top = (h - scale * 900) * .5f;
        left = guide ? (w - scale * 1080) * .5f : min(w * .089f, 194.f * scale);
    }
    int hit(int x, int y, bool guide) const {
        float u = (x - left) / scale, v = (y - top) / scale;
        if (guide)
            return u >= 388 && u <= 692 && v >= 746 && v <= 806 ? 0 : -1;
        if (u >= 0 && u <= 382)
            for (int i = 0; i < 4; ++i)
                if (v >= 481 + i * 78 && v <= 545 + i * 78)
                    return i;
        return -1;
    }
};

struct Frontend {
    bool menu = false, guide = false, started = false;
    int selected = 0, cached = -1;
    bool visible() const { return menu || guide; }
    int hit(HWND window, int x, int y) const {
        RECT r{};
        GetClientRect(window, &r);
        return MenuLayout(max(1L, r.right), max(1L, r.bottom), guide).hit(x, y, guide);
    }
    void paint(Renderer& gfx) {
        gfx.showOverlay = visible();
        if (!visible())
            return;
        int key = selected + 4 * int(started) + 8 * int(guide);
        float k = min(1.f, min(2560.f / gfx.width, 1600.f / gfx.height));
        int w = max(1, int(gfx.width * k)), h = max(1, int(gfx.height * k));
        if (gfx.overlay.w != w || gfx.overlay.h != h)
            gfx.overlay = gfx.target(w, h, DXGI_FORMAT_R8G8B8A8_UNORM);
        else if (key == cached)
            return;
        cached = key;
        MenuLayout layout(w, h, guide);
        auto size = [&](float n) { return int(roundf(n * layout.scale)); };
        auto Xp = [&](float x) { return int(roundf(layout.left + x * layout.scale)); };
        auto Yp = [&](float y) { return int(roundf(layout.top + y * layout.scale)); };
        HDC dc = CreateCompatibleDC(nullptr);
        BITMAPINFO info{};
        info.bmiHeader = {sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB};
        void* raw = nullptr;
        auto bmp = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &raw, nullptr, 0);
        if (!dc || !bmp) {
            if (bmp)
                DeleteObject(bmp);
            if (dc)
                DeleteDC(dc);
            throw std::runtime_error("Menu bitmap allocation failed");
        }
        auto old = SelectObject(dc, bmp);
        auto pixels = static_cast<u32*>(raw);
        std::fill_n(pixels, w * h, 0u);
        SetBkMode(dc, TRANSPARENT);
        constexpr COLORREF accent = RGB(255, 204, 128), cream = RGB(255, 244, 217), dim = RGB(193, 202, 225),
                           brassLine = RGB(154, 120, 81), navy = RGB(27, 27, 48), cyan = RGB(143, 226, 221);
        auto label = [&](const wchar_t* str, float x, float y, int height, COLORREF ink, bool bold = false,
                         int tracking = 0, UINT align = TA_LEFT) {
            HFONT font = CreateFontW(-max(1, size(float(height))), 0, 0, 0, bold ? FW_BOLD : FW_NORMAL, 0, 0,
                                     0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Pretendard");
            auto prev = SelectObject(dc, font);
            TEXTMETRICW tm{};
            GetTextMetricsW(dc, &tm);
            SetTextAlign(dc, TA_TOP | align);
            SetTextCharacterExtra(dc, size(float(tracking)));
            SetTextColor(dc, ink);
            TextOutW(dc, Xp(x), Yp(y) - tm.tmHeight / 2, str, int(wcslen(str)));
            SelectObject(dc, prev);
            DeleteObject(font);
        };
        auto line = [&](float x, float y, float xx, float yy, COLORREF color, float weight = 1.f) {
            auto pen = CreatePen(PS_SOLID, max(1, size(weight)), color);
            auto prev = SelectObject(dc, pen);
            MoveToEx(dc, Xp(x), Yp(y), nullptr);
            LineTo(dc, Xp(xx), Yp(yy));
            SelectObject(dc, prev);
            DeleteObject(pen);
        };
        auto box = [&](float x, float y, float dx, float dy, COLORREF color) {
            RECT rect{Xp(x), Yp(y), Xp(x + dx), Yp(y + dy)};
            auto brush = CreateSolidBrush(color);
            FillRect(dc, &rect, brush);
            DeleteObject(brush);
        };
        auto sun = [&](float x, float y, float r, COLORREF color) {
            for (int i = 0; i < 16; ++i) {
                float a = i * tau / 16, u = cosf(a), v = sinf(a),
                      len = r * (i % 4 == 0   ? 1.f
                                 : i % 2 == 0 ? .74f
                                              : .48f);
                line(x + u * r * .24f, y + v * r * .24f, x + u * len, y + v * len, color, 1.7f);
            }
            for (int i = 0; i < 32; ++i) {
                float a = i * tau / 32, b = (i + 1) * tau / 32;
                line(x + r * .57f * cosf(a), y + r * .57f * sinf(a), x + r * .57f * cosf(b),
                     y + r * .57f * sinf(b), color);
            }
        };
        if (!guide) {
            sun(194, 211, 38, accent);
            line(0, 211, 141, 211, brassLine);
            line(247, 211, 388, 211, brassLine);
            label(L"ÁMBAR", 194, 304, 105, cream, true, 3, TA_CENTER);
            label(tr(L"빛의 도시", L"CITY OF LIGHT"), 198, 398, 25, accent, true, 10, TA_CENTER);
            const wchar_t* names[] = {started ? tr(L"여행 계속", L"Resume Journey")
                                              : tr(L"여행 시작", L"Begin Journey"),
                                      tr(L"조작 안내", L"Controls"), tr(L"도시 관람", L"City Tour"),
                                      tr(L"게임 종료", L"Quit Game")};
            const wchar_t* hints[] = {L"ENTER", L"H", L"T", L""};
            for (int i = 0; i < 4; i++) {
                float y = 513.f + i * 78;
                bool sel = i == selected;
                if (sel) {
                    box(0, y - 32, 382, 64, accent);
                    line(5, y - 27, 377, y - 27, cream);
                    line(5, y + 27, 377, y + 27, cream);
                    line(19, y - 6, 25, y, navy, 2);
                    line(25, y, 19, y + 6, navy, 2);
                } else
                    line(0, y + 32, 382, y + 32, RGB(73, 72, 91));
                label(names[i], 42, y, 22, sel ? navy : cream, true);
                label(hints[i], 352, y, 15, sel ? navy : dim, true, 2, TA_RIGHT);
            }
        } else {
            sun(540, 108, 28, accent);
            label(tr(L"조작 안내", L"Controls"), 540, 172, 38, cream, true, 4, TA_CENTER);
            line(0, 226, 1080, 226, brassLine);
            line(540, 264, 540, 683, RGB(82, 78, 94));
            auto section = [&](int x, int y, const wchar_t* title) {
                label(title, float(x), float(y), 20, accent, true, 2);
            };
            auto row = [&](int x, int y, const wchar_t* keyName, const wchar_t* action) {
                label(keyName, float(x), float(y), 19, cyan, true);
                label(action, x + 184.f, float(y), 19, cream);
            };
            section(24, 270, tr(L"이동과 비행", L"Movement & Flight"));
            row(24, 319, L"W A S D", tr(L"카메라 기준 이동", L"Move relative to the camera"));
            row(24, 361, L"Shift", tr(L"달리기", L"Sprint"));
            row(24, 403, L"Space",
                tr(L"점프  /  공중에서 천 펼치기 · 접기", L"Jump  /  Open or fold glider in air"));
            row(24, 445, L"Q  /  E", tr(L"비행 중 하강  /  상승", L"Descend  /  Ascend in flight"));
            section(24, 520, tr(L"케이블카", L"Cable Car"));
            row(24, 569, L"F", tr(L"탑승 · 예약  /  하차", L"Board or wait  /  Get off"));
            row(24, 611, L"1 – 6", tr(L"하차역 선택 · 취소", L"Select or cancel a stop"));
            row(24, 653, L"Space",
                tr(L"뛰어내리기  /  한 번 더 눌러 비행", L"Jump off  /  Press again to glide"));
            section(588, 270, tr(L"카메라와 화면", L"Camera & Display"));
            row(588, 319, tr(L"오른쪽 드래그", L"Right-drag"), tr(L"시점 회전", L"Orbit camera"));
            row(588, 361, tr(L"마우스 휠", L"Mouse wheel"), tr(L"확대 · 축소", L"Zoom in or out"));
            row(588, 403, L"F2  /  F9  /  F11",
                tr(L"해상도  /  사진  /  전체 화면", L"Resolution  /  Photo  /  Fullscreen"));
            row(588, 445, L"T  /  B", tr(L"드론 관람  /  풍등 배 관람", L"City tour  /  Lantern boats"));
            section(588, 488, tr(L"여행 관리", L"Game"));
            row(588, 527, L"R  /  Home",
                tr(L"마지막 길  /  첫 다리로 복귀", L"Last path  /  Starting bridge"));
            row(588, 569, L"M  /  P", tr(L"소리 전환  /  일시 정지", L"Toggle sound  /  Pause"));
            row(588, 611, L"H  /  F1", tr(L"조작 안내 열기 · 닫기", L"Show or hide controls"));
            row(588, 653, L"Esc", tr(L"메인 화면으로 돌아가기", L"Return to main menu"));
            line(0, 708, 1080, 708, brassLine);
            box(388, 746, 304, 60, accent);
            label(tr(L"돌아가기     [ H ]", L"Back     [ H ]"), 540, 776, 20, navy, true, 1, TA_CENTER);
        }
        GdiFlush();
        // Premultiplied foreground plus the alpha of a navy scrim. The
        // transparency is composited over the live city after tone mapping.
        vector<u32> rgba(w * h);
        for (int x = 0; x < w; ++x) {
            float t = sat(((x - layout.left) / layout.scale - 160) / 610);
            float shade = guide ? .914f : .965f - .955f * t * t * (3 - 2 * t);
            for (int y = 0; y < h; ++y) {
                int i = y * w + x;
                u32 col = pixels[i], r = (col >> 16) & 255, g = (col >> 8) & 255, b = col & 255;
                float ink = sat(max(r, max(g, b)) / 100.f);
                float bg = (1 - ink) * shade;
                rgba[i] = u32(r + bg * 9) | (u32(g + bg * 13) << 8) | (u32(b + bg * 34) << 16) |
                          (u32((ink + bg) * 255 + .5f) << 24);
            }
        }
        SelectObject(dc, old);
        DeleteObject(bmp);
        DeleteDC(dc);
        gfx.ctx->UpdateSubresource(gfx.overlay.texture.Get(), 0, nullptr, rgba.data(), w * 4, 0);
    }
};
