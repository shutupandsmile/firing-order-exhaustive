// Equalizer on the finished sound (RBJ biquads): low shelf, three peaks, high shelf, and a fourth peak at 4.5 kHz.
// That one comes last because saved setups count on the order. Without it, turbo flutter slips between 2.5 and 7 kHz.
#pragma once

struct Equalizer {
    static constexpr int BANDS = 6;
    double want[BANDS]{}, gain[BANDS]{}, k[BANDS][5]{}, z[BANDS][2][2]{}, level = 1;

    void design(int b) {
        static const double HZ[BANDS] = {90, 250, 800, 2500, 7000, 4500};
        const double A = std::pow(10, gain[b] / 40), w = 2 * PI * HZ[b] / RATE, c = std::cos(w); double b0, b1, b2, a0, a1, a2;
        if (b == 0 || b == 4) {
            const double s = b == 0 ? 1 : -1, r = std::sqrt(2 * A) * std::sin(w);
            b0 = A * ((A + 1) - s * (A - 1) * c + r); b1 = s * 2 * A * ((A - 1) - s * (A + 1) * c); b2 = A * ((A + 1) - s * (A - 1) * c - r);
            a0 = (A + 1) + s * (A - 1) * c + r;       a1 = -s * 2 * ((A - 1) + s * (A + 1) * c);    a2 = (A + 1) + s * (A - 1) * c - r;
        } else {
            const double al = std::sin(w) / (2 * 0.8);
            b0 = 1 + al * A; b1 = a1 = -2 * c; b2 = 1 - al * A; a0 = 1 + al / A; a2 = 1 - al / A;
        }
        const double n[5] = {b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0}; std::copy(n, n + 5, k[b]);
    }

    void settle() { std::copy(want, want + BANDS, gain); for (int b = 0; b < BANDS; ++b) design(b); }

    // Glides towards the sliders so a drag does not click.
    // limited: this is the last step, so peaks are rounded off. shaped: something before it could have made the sound louder.
    void run(float* out, int frames, bool limited = true, bool shaped = false) {
        bool any = false;
        for (int b = 0; b < BANDS; ++b) { const double step = clampd(want[b] - gain[b], -0.5, 0.5); if (step != 0) { gain[b] += step; design(b); } any = any || gain[b] != 0; }
        if (!any && level == 1 && !shaped) return;
        for (int i = 0; i < frames; ++i) for (int c = 0; c < 2; ++c) {
            double x = out[2 * i + c] * level;
            for (int b = 0; b < BANDS; ++b) { if (gain[b] == 0) { z[b][c][0] = z[b][c][1] = 0; continue; }
                const double y = k[b][0] * x + z[b][c][0]; z[b][c][0] = k[b][1] * x - k[b][3] * y + z[b][c][1]; z[b][c][1] = k[b][2] * x - k[b][4] * y; x = y; }
            out[2 * i + c] = static_cast<float>(limited ? Studio::limit(x) : x);
        }
    }
};
