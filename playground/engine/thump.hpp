// A made-up piston thump: a short low knock that drops in pitch, with a burst of dull noise on top.
// One per cylinder, in several takes so it never repeats exactly.
#pragma once

struct Thump { double hz = 100, ms = 50, air = .3, bright = 1200, late = 0; };   // pitch, length, share of noise, its colour, how slowly it swells

static std::vector<float> makeThump(const Thump& t, unsigned seed) {
    constexpr double F = 44100; Rng r; r.s ^= 0x9e3779b9u * (seed + 11); const int n = static_cast<int>(t.ms / 1000 * F); std::vector<float> y(n); double ph = 0, a = 0, b = 0, low = 0, bang[4], top = 0;
    for (int k = 0; k < 4; ++k) bang[k] = k ? t.ms / 1000 * (.12 + .5 * r.uni()) : 0; const double hz = t.hz * (1 + .04 * r.bi()), cut = 1 - std::exp(-2 * PI * t.bright / F), cut2 = 1 - std::exp(-2 * PI * 160 / F);
    for (int i = 0; i < n; ++i) {
        const double s = i / F, u = double(i) / n; ph += hz * (1 + .9 * std::exp(-s / .006)) / F;
        const double body = std::sin(2 * PI * ph) * std::min(1.0, s / (.0008 + .001 * t.late * t.ms)) * std::exp(-3.2 * u);
        double gust = 0; for (int k = 0; k < 4; ++k) if (s > bang[k]) gust += (k ? .45 : 1) * std::min(1.0, (s - bang[k]) / .0006) * std::exp(-(s - bang[k]) / (.17 * t.ms / 1000));
        a += (r.bi() - a) * cut; b += (a - b) * cut; low += (b - low) * cut2;
        y[i] = static_cast<float>((body + t.air * 9 * gust * (b - low)) * smooth01((1 - u) / .25)); top = std::max(top, double(std::fabs(y[i])));
    }
    for (float& x : y) x = static_cast<float>(x / top * .85); return y;
}
