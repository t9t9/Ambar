#pragma once
#include "renderer.hpp"

// Continuous fly-through. Interpolate gaze separately so the camera can
// track a tower while travelling sideways past it.
struct Tour {
    struct Key {
        V eye, target;
    };
    static constexpr Key route[] = {
        {{-5, 31, -20}, {14, 14, 54}},   {{-12, 16, 17}, {14, 15, 82}},   {{-15, 36, 53}, {25, 34, 114}},
        {{-16, 78, 91}, {25, 47, 123}},  {{-28, 93, 135}, {23, 63, 123}}, {{4, 106, 169}, {33, 57, 118}},
        {{55, 115, 176}, {69, 51, 119}}, {{89, 99, 147}, {99, 40, 74}},   {{115, 83, 107}, {75, 25, 58}},
        {{133, 63, 65}, {65, 24, 37}},   {{129, 39, 16}, {72, 16, 30}},   {{98, 25, -14}, {52, 13, 22}},
        {{59, 14, -27}, {30, 9, 12}},    {{27, 21, -39}, {14, 6, 25}}};
    static constexpr int count = int(std::size(route));
    static constexpr float leg = 6.f, period = leg * count;
    static Camera at(float seconds) {
        float t = fmodf(seconds, period) / leg;
        int i = int(t);
        float u = t - i;
        auto sample = [&](V Key::* field) {
            V a = route[(i + count - 1) % count].*field, b = route[i % count].*field;
            V c = route[(i + 1) % count].*field, d = route[(i + 2) % count].*field;
            return b +
                   ((c - a) + ((a * 2 - b * 5 + c * 4 - d) + (b * 3 - a - c * 3 + d) * u) * u) * (.5f * u);
        };
        V eye = sample(&Key::eye);
        return {eye, unit(sample(&Key::target) - eye), 1.05f};
    }
};
