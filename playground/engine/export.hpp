// Plays the fixed drive (start, idle, gears, engine braking, stop) faster than real time and returns it as a WAV file.
#pragma once
#include "rig.hpp"

static void put(std::string& s, unsigned v, int bytes) { for (int i = 0; i < bytes; ++i) s += static_cast<char>(v >> (8 * i) & 255); }

static std::string recordDrive(const Message& m) {
    flushDenormals(); auto rig = buildRig(m.want, 4242); const Tuning t = m.tune(4242); MK = t; const auto get = [&](const char* k, double normal) { const auto i = m.all.find(k); return i == m.all.end() ? normal : i->second; };
    Pedals p; p.style = static_cast<int>(clampd(get("style", 1), 0, 2)); p.hardLimit = get("hard", 0) > 0; p.recordGears = static_cast<int>(clampd(get("recordGears", 3), 1, 10)); p.act = RECORD; p.ignition = 0;
    const int mic = static_cast<int>(clampd(get("mic", 3), 0, 3)); rig->studio.volume = .7; rig->driver.coldStart(); rig->apply(m.live, mic); std::copy(rig->eq.want, rig->eq.want + 5, rig->eq.gain); for (int b = 0; b < 5; ++b) rig->eq.design(b);
    // Half a second unheard first: a fresh engine needs a moment to fill with still air.
    { Pedals off; off.ignition = 0; float quiet[SLICE * 2]; for (int i = 0; i < RATE / 2 / SLICE; ++i) rig->slice(off, quiet, 0, 0); }
    std::string pcm; pcm.reserve(12000000); float buf[SLICE * 2];
    for (int i = 0; i < 100 * RATE / SLICE; ++i) {
        rig->slice(p, buf, 1, 1); for (float y : buf) put(pcm, static_cast<unsigned>(static_cast<int>(clampd(std::isfinite(y) ? y : 0, -1, 1) * 8388607)), 3);
        if (!p.act) break;
    }
    std::string w = "RIFF"; put(w, static_cast<unsigned>(36 + pcm.size()), 4); w += "WAVEfmt "; put(w, 16, 4); put(w, 1, 2); put(w, 2, 2); put(w, RATE, 4); put(w, RATE * 6, 4); put(w, 6, 2); put(w, 24, 2); w += "data"; put(w, static_cast<unsigned>(pcm.size()), 4); return w + pcm;
}
