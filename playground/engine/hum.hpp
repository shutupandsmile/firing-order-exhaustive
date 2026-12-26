// Two steady sounds many games lay under an engine: a gearbox whine whose pitch follows the revs, and a whir that hardly changes.
// Both are calculated from a short list of notes. They join after the microphone, so the engine's own loudness does not push them around.
#pragma once

struct Note { double hz, dB, q; };           // q: how pure it is, 1 = wide noise, 0 = a clean tone

struct HumSpec {
    double level = -13, whine = 0, whir = 0, low = .5;       // dB for both, dB each, and how deep the whine starts (1 = normal pitch)
    std::vector<Note> gears = {{27, -11.5, 4}, {38, -12, 4}, {57, -12, 5}, {83, -11, 0}, {130, -12, 5}, {226, -15, 6}, {400, -13, 3}, {606, -13, 14}, {651, -11.5, 18}, {697, -12.5, 16}, {974, -11, 18}, {1042, -13, 14}, {1319, -14, 0}, {1968, -19, 0}, {3400, -17, 1.2}, {7000, -23, 1}};
    std::vector<Note> whirs = {{38, -16.5, 0}, {76, -14.5, 0}, {155, -12, 0}, {245, -14, 8}, {370, -16, 5}, {455, -12, 14}, {660, -9, 8}, {728, -2.8, 13}, {1400, -17, 1.5}, {3000, -21, 1.2}, {7000, -26, 1}};
};

struct Hum {
    static constexpr int MOST = 20;
    struct Voice {
        Biquad band[MOST]; double ph[MOST]{}, loud = 0, pitch = 1;
        double run(const std::vector<Note>& notes, Rng& r, double wander) {
            double y = 0;
            for (size_t i = 0; i < notes.size() && i < MOST; ++i) {
                const double f = notes[i].hz * pitch;
                if (notes[i].q > 0) { y += band[i].run(r.bi()) * gain[i]; continue; }
                ph[i] += f * (1 + wander) / RATE; ph[i] -= std::floor(ph[i]); y += std::sin(2 * PI * ph[i]) * gain[i];
            }
            return y;
        }
        // Sets the filters to the pitch of now; a filter lets through less noise the narrower it is, so the gain makes up for that.
        void tune(const std::vector<Note>& notes) {
            for (size_t i = 0; i < notes.size() && i < MOST; ++i) {
                const double f = std::min(notes[i].hz * pitch, .4 * RATE), a = std::pow(10, notes[i].dB / 20);
                if (notes[i].q > 0) band[i].bandpass(f, notes[i].q, RATE);
                gain[i] = notes[i].q > 0 ? a * std::sqrt(3 * (RATE / 2) / (PI / 2 * f / notes[i].q)) : a * std::sqrt(2.0);
            }
        }
        double gain[MOST]{};
    };
    HumSpec spec; Voice whine, whir; Rng r; double time = 0, wander = 0, sway = 0;

    static double toward(double a, double b, double step) { return std::fabs(b - a) <= step ? b : a + (b > a ? step : -step); }

    // revs: 0 at idle, 1 at the redline. Returns whether anything was added.
    bool run(float* out, int frames, double revs, double gas, int gear, bool running, double vol0, double vol1) {
        const double dt = double(frames) / RATE, base = std::pow(10, spec.level / 20); time += dt; revs = clampd(revs, 0, 1);
        const double sung = gear > 0 ? 1 + std::sin(.9 * PI * revs) : 1, shake = (1 - std::min(1.0, .2 * gear)) * std::sin(PI * revs) * std::sin(19 * time) * .2 * gas;
        whine.loud = toward(whine.loud, running ? .5 * MK.revwhine * sung * std::min(1.0, 10 * revs) * std::pow(10, spec.whine / 20) : 0, dt * (running ? 2 : 6));
        whine.pitch = toward(whine.pitch, 1 + (gear > 0 ? spec.low - 1 + (2 - spec.low) * std::min(1.0, .05 * gear + revs) + shake : 0), dt * 4);
        whir.loud = toward(whir.loud, running ? 2.1 * MK.hum * std::pow(10, spec.whir / 20) : 0, dt * (running ? 2 : 6)); whir.pitch = 1 + .2 * revs;
        if (whine.loud <= 0 && whir.loud <= 0) return false;
        whine.tune(spec.gears); whir.tune(spec.whirs);
        for (int i = 0; i < frames; ++i) {
            wander += .0004 * (r.bi() - wander); sway += .0002 * (r.bi() - sway); double y = 0;
            if (whine.loud > 0) y += whine.run(spec.gears, r, .25 * wander) * whine.loud * (1 + 6 * sway);
            if (whir.loud > 0) y += whir.run(spec.whirs, r, .1 * wander) * whir.loud * .38;
            y *= base * (vol0 + (vol1 - vol0) * i / frames); out[2 * i] += static_cast<float>(y); out[2 * i + 1] += static_cast<float>(y);
        }
        return true;
    }
};
