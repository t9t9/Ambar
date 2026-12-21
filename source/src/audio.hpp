#pragma once
#include "tram.hpp"
#include <mmsystem.h>
#include <mutex>
#include <thread>
#include <atomic>

// Sound is generated in stereo at 48 kHz. Only control values and event
// counters cross the thread boundary. No graphics pointers reach the mixer.
struct AcousticScene {
    float cable = 0, pan = 0, speed = 0, air = 0, walk = 0;
    unsigned foot = 0, unfurl = 0, fold = 0, bell = 0;
    bool muted = false;
    void update(const Player& a, const Player& last, const Tram& line, const vector<Cable>& traffic, V right,
                float time, bool boarded) {
        if (a.grounded && !last.grounded && line.on < 0)
            foot++;
        if (a.grounded && last.grounded && a.stride > last.stride &&
            int(a.stride / pi) != int(last.stride / pi))
            foot++;
        if (a.gliding && !last.gliding)
            unfurl++;
        if (last.gliding && !a.gliding)
            fold++;
        if (boarded || (line.justArrived && (line.on >= 0 || line.distance < 13)))
            bell++;
        air = a.gliding ? sat(.59f + length(a.vel) * .026f) : 0;
        walk = sat(length(a.vel) / 19.4f);
        cable = pan = speed = 0;
        auto source = [&](V pos, float rate, float scale) {
            V delta = pos - a.p - Y;
            float d = length(delta);
            if (d >= 34)
                return;
            float g = sat(1 - d / 34);
            g *= g * scale;
            if (g > cable) {
                cable = g;
                pan = std::clamp(dot(unit(delta), right), -.85f, .85f);
                speed = rate;
            }
        };
        for (auto& c : traffic)
            for (int k = 0; k < 3; k++) {
                float u = fmodf(c.phase + c.speed * time + k / 3.f, 1.f);
                source(c.point(u) - Y * 2.6f, c.speed * length(c.b - c.a) * .18f, 1.f);
            }
        float move = sinf(pi * sat((line.clock - Tram::dwell) / Tram::travel));
        for (int i = 0; i < Tram::count; i++)
            source(line.position(i, line.progress()) + Y * 1.44f, move, i == line.on ? .46f : 1.f);
    }
};

struct Synth {
    static constexpr int rate = 48000;
    struct Stereo {
        float l = 0, r = 0;
    };
    struct Voice {
        double hz = 0, phase = 0, age = 20, life = 0;
        float pan = 0, amp = 0;
        bool bell = false;
        void play(int midi, float volume, float p, bool chime, double duration) {
            hz = 440. * exp2((midi - 69) / 12.);
            age = phase = 0;
            life = duration;
            pan = p;
            amp = volume;
            bell = chime;
        }
        void mixIn(Stereo& o) {
            if (age >= life)
                return;
            float t = float(age), x = float(phase);
            float env = bell ? (1 - expf(-t * 168)) * expf(-t * 1.36f) : sinf(pi * t / float(life));
            float y = bell ? sinf(x) + .34f * sinf(2.005f * x) * expf(-t * 2) +
                                 .15f * sinf(4.014f * x) * expf(-t * 4)
                           : sinf(x + .16f * sinf(t * 2)) + .53f * sinf(1.0017f * x) + .17f * sinf(2 * x);
            float level = y * amp * env * sat(float(life - age) * 6);
            o.l += level * (1 - pan);
            o.r += level * (1 + pan);
            age += 1. / rate;
            phase += hz * 6.283185307179586 / rate;
        }
    };
    Voice pads[10], keys[10], door[2];
    uint64_t samples = 0;
    vector<Stereo> delay = vector<Stereo>(25341);
    Random rnd{701838};
    AcousticScene prev;
    float step = 5, cloth = 5, low = 0, mid = 0, breeze = 0, rumble = 0, grain = 0, flutter = 0;
    float footPitch = 1, footVolume = 1, rustle = 0, gust = 0, footTone = 0;
    float cable = 0, air = 0, pan = 0, velocity = 0, gain = 0, rotor = 0, wheel = 0, puff = 0, clothPower = 1;
    void music() {
        constexpr int beat = 30000;
        if (samples % beat != 0)
            return;
        constexpr int harmony[][5] = {{38, 50, 57, 60, 65}, {34, 46, 53, 57, 62}, {41, 48, 55, 57, 64},
                                      {36, 48, 55, 62, 64}, {38, 50, 57, 60, 65}, {31, 43, 50, 58, 65},
                                      {34, 46, 53, 57, 62}, {36, 48, 55, 62, 67}};
        constexpr int song[][8] = {{74, 0, 81, 77, 0, 76, 0, 72}, {70, 0, 74, 0, 77, 0, 81, 0},
                                   {84, 0, 81, 0, 79, 77, 0, 0},  {76, 79, 0, 0, 74, 0, 0, 0},
                                   {69, 0, 74, 0, 81, 0, 84, 0},  {82, 0, 79, 77, 0, 74, 0, 0},
                                   {77, 0, 81, 0, 74, 0, 70, 0},  {72, 0, 76, 0, 79, 0, 0, 0}};
        int tick = int((samples / beat) % 128), bar = (tick / 8) % 8;
        if (!samples) {
            for (int k = 0; k < 5; k++) {
                pads[5 + k].play(harmony[7][k], k == 0 ? .047f : .027f, (k % 2 ? .31f : -.31f), false, 10.);
                pads[5 + k].age = 5;
            }
        }
        if (tick % 8 == 0)
            for (int i = 0; i < 5; i++) {
                pads[(bar % 2) * 5 + i].play(harmony[bar][i], i == 0 ? .052f : .033f,
                                             (i % 2 ? .36f : -.36f) * (i > 0), false, 10.);
            }
        int note = song[bar][tick % 8];
        if (note)
            keys[tick % 10].play(note + (tick >= 64 && tick % 3 == 0 ? 12 : 0), .044f, rnd(-.55f, .55f), true,
                                 4.6);
    }
    void render(int16_t* output, int frames, const AcousticScene& s) {
        if (s.foot != prev.foot) {
            step = 0;
            footPitch = rnd(.85f, 1.15f);
            footVolume = rnd(.75f, 1.1f);
            puff = 0;
        }
        if (s.unfurl != prev.unfurl || s.fold != prev.fold) {
            cloth = 0;
            clothPower = s.unfurl != prev.unfurl ? 1.f : .57f;
        }
        if (s.bell != prev.bell) {
            door[0].play(86, .066f, -.15f, true, 2.4);
            door[1].play(93, .023f, .2f, true, 1.8);
        }
        prev = s;
        for (int i = 0; i < frames; i++, samples++) {
            music();
            Stereo o;
            for (auto& v : pads)
                v.mixIn(o);
            for (auto& v : keys)
                v.mixIn(o);
            for (auto& v : door)
                v.mixIn(o);
            auto& echo = delay[samples % delay.size()];
            float l = echo.l, r = echo.r;
            auto other = delay[(samples + 7146) % delay.size()];
            echo = {o.l + .38f * r + .22f * other.l, o.r + .4f * l + .21f * other.r};
            o.l += .29f * r + .18f * other.l;
            o.r += .29f * l + .2f * other.r;
            float w = rnd(-1, 1), w2 = rnd(-1, 1);
            low += .015f * (w - low);
            mid += .242f * (w - mid);
            breeze += .038f * (w2 - breeze);
            rumble += .007f * (w2 - rumble);
            grain += .58f * (w - grain);
            cable += (s.cable - cable) * .00048f;
            pan += (s.pan - pan) * .00053f;
            velocity += (s.speed - velocity) * .00025f;
            air += (s.air - air) * .00032f;
            gain += ((s.muted ? 0.f : 1.f) - gain) * .0016f;
            // A soft heel followed by two granular bursts of dry leaves.
            float fx = 0;
            if (step < .34f) {
                if (rnd.next() % 1000 < 5)
                    puff = rnd(.22f, 1.45f);
                puff *= .991f;
                float heel = sinf(tau * (109 - 126 * step) * step * footPitch) * expf(-step * 32);
                float crunch = (grain - mid) * (.035f + puff * .73f) + (mid - low) * .34f + low * .43f;
                footTone += .31f * (crunch - footTone);
                float leaves =
                    .79f * expf(-fabsf(step - .049f) * 21) + .39f * expf(-fabsf(step - .135f) * 24);
                fx += (heel * .14f + footTone * leaves * .49f) * sat(step * 190) * (.86f + .29f * s.walk) *
                      footVolume;
                step += 1.f / rate;
            }
            // Air rush, silk opening, then irregular tension pulses.
            gust += .000088f * (w * 68 - gust);
            rustle += .004f * (breeze - rustle);
            flutter += tau * (4.92f + 1.5f * sinf(.39f * flutter) + gust * 1.81f) / rate;
            if (flutter > tau * 100)
                flutter -= tau * 100;
            float flap = (.5f + .5f * sinf(flutter + .74f * sinf(flutter * 1.63f)));
            if (cloth < .82f) {
                float snap = expf(-fabsf(cloth - .056f) * 29) + .61f * expf(-fabsf(cloth - .214f) * 22) +
                             .38f * expf(-fabsf(cloth - .366f) * 15);
                fx += clothPower * snap *
                      (.65f * low + .166f * mid + .105f * sinf(452 * cloth) * expf(-cloth * 4)) *
                      sat(cloth * 160);
                cloth += 1.f / rate;
            }
            fx += air * ((low * .21f + rumble * .36f + rustle * .58f) * (.82f + .28f * gust) +
                         (mid - low) * .051f * flap * flap);
            o.l += fx + air * breeze * .092f;
            o.r += fx + air * (breeze - rumble) * .08f;
            // Cable sheave, electric motor harmonics and wheel joints.
            rotor += tau * (64.f + 59 * velocity) / rate;
            wheel += tau * (1.1f + 5.6f * velocity) / rate;
            if (rotor > tau)
                rotor -= tau;
            if (wheel > tau)
                wheel -= tau;
            float motor =
                .061f * sinf(rotor) + .036f * sinf(2 * rotor) + .021f * sinf(5 * rotor + .35f * sinf(wheel));
            float joint = expf(-wheel * 3.8f);
            float machinery =
                cable *
                (motor * (.29f + .71f * velocity) +
                 velocity * (.66f * rumble + .22f * breeze + joint * (.26f * mid + .07f * sinf(rotor * 3))));
            o.l += machinery * (1 - pan);
            o.r += machinery * (1 + pan);
            auto pcm = [&](float x) { return int16_t(32766 * tanhf(x * gain * 1.13f)); };
            output[2 * i] = pcm(o.l);
            output[2 * i + 1] = pcm(o.r);
        }
    }
};
struct Audio {
    static constexpr int block = 576;
    Synth synth;
    std::mutex guard;
    AcousticScene controls;
    std::atomic<bool> running{false};
    std::thread worker;
    void set(const AcousticScene& s) {
        std::lock_guard lock(guard);
        controls = s;
    }
    void start() {
        WAVEFORMATEX format{WAVE_FORMAT_PCM, 2, Synth::rate, Synth::rate * 4, 4, 16, 0};
        HWAVEOUT device{};
        if (waveOutOpen(&device, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
            logFile << "No audio device available." << std::endl;
            return;
        }
        running = true;
        worker = std::thread([this, device] {
            constexpr int count = 5;
            WAVEHDR headers[count]{};
            int16_t data[count][block * 2]{};
            for (int i = 0; i < count; i++) {
                auto& h = headers[i];
                h.lpData = (LPSTR)data[i];
                h.dwBufferLength = sizeof(data[i]);
                if (waveOutPrepareHeader(device, &h, sizeof h) != MMSYSERR_NOERROR)
                    running = false;
            }
            int index = 0;
            while (running) {
                WAVEHDR& h = headers[index];
                if (h.dwFlags & WHDR_INQUEUE) {
                    Sleep(2);
                    continue;
                }
                AcousticScene scene;
                {
                    std::lock_guard lock(guard);
                    scene = controls;
                }
                synth.render(data[index], block, scene);
                if (waveOutWrite(device, &h, sizeof h) != MMSYSERR_NOERROR)
                    break;
                index = (index + 1) % count;
            }
            waveOutReset(device);
            for (auto& h : headers)
                waveOutUnprepareHeader(device, &h, sizeof h);
            waveOutClose(device);
        });
        logFile << "Audio device opened, 48000 Hz stereo" << std::endl;
    }
    ~Audio() {
        running = false;
        if (worker.joinable())
            worker.join();
    }
};
