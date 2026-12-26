// =============================================================================
//  FIRING ORDER  -  a physically based engine sound simulator in pure C++17
//  SPDX-License-Identifier: MIT
//  Copyright (c) 2026 Meenic. Taken from firing-order.cpp at commit 5a431e8 and changed for the playground; see ../README.md.
// =============================================================================
#pragma once
#if defined(__SSE2__) || defined(_M_X64)
  #include <xmmintrin.h>
  #define HAS_SSE 1
#endif

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

// =============================================================================
//  1. CONSTANTS AND SMALL HELPERS
// =============================================================================

constexpr double PI   = 3.14159265358979323846;
constexpr int    RATE = 48000;            // output sample rate
constexpr double SR   = RATE * 2.0;       // simulation rate (2x oversampled)
constexpr double DT   = 1.0 / SR;

constexpr double PATM = 101325.0;         // Pa
constexpr double RGAS = 287.0;            // J/(kg K)
constexpr double GAM  = 1.33;             // heat capacity ratio (hot-gas average)

static double clampd(double x, double lo, double hi) { return x < lo ? lo : (x > hi ? hi : x); }
static double smooth01(double x) { x = clampd(x, 0, 1); return x * x * (3 - 2 * x); }
static double lpCoef(double fc, double sr = SR) { return 1.0 - std::exp(-2 * PI * fc / sr); }

// Very small numbers make CPUs crawl; tell the CPU to round them to zero.
static void flushDenormals() {
#ifdef HAS_SSE
    _mm_setcsr(_mm_getcsr() | 0x8040);
#endif
}

struct Rng {
    uint32_t s = 0x9E3779B9u;
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    double uni()   { return next() * (1.0 / 4294967296.0); }       // 0..1
    double bi()    { return uni() * 2.0 - 1.0; }                    // -1..1
    double gauss() { return (uni() + uni() + uni() + uni() - 2.0) * 1.732; }
};

struct OnePole {                                                    // 6 dB/oct low-pass
    double a = 1, z = 0;
    void   set(double fc, double sr = SR) { a = lpCoef(fc, sr); }
    double lp(double x) { z += a * (x - z); return z; }
    double hp(double x) { z += a * (x - z); return x - z; }
};

struct Biquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void bandpass(double f, double q, double sr) {
        double w = 2 * PI * f / sr, al = std::sin(w) / (2 * q), a0 = 1 + al;
        b0 = al / a0; b1 = 0; b2 = -b0; a1 = -2 * std::cos(w) / a0; a2 = (1 - al) / a0;
    }
    void lowpass(double f, double q, double sr) {
        double w = 2 * PI * f / sr, al = std::sin(w) / (2 * q), a0 = 1 + al, c = std::cos(w);
        b1 = (1 - c) / a0; b0 = b2 = b1 / 2; a1 = -2 * c / a0; a2 = (1 - al) / a0;
    }
    double run(double x) {
        double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

struct Delay {
    std::vector<float> buf;
    size_t mask = 0, w = 0;
    void init(double maxSamples) {
        size_t n = 16;
        while (n < static_cast<size_t>(maxSamples) + 8) n <<= 1;
        buf.assign(n, 0.0f); mask = n - 1; w = 0;
    }
    void write(double x) { buf[w & mask] = static_cast<float>(x); ++w; }
    double read(double d) const {                                   // d >= 1
        size_t i = static_cast<size_t>(d);
        double f = d - static_cast<double>(i);
        return buf[(w - i) & mask] * (1 - f) + buf[(w - i - 1) & mask] * f;
    }
};

// =============================================================================
//  2. PIPES: one-dimensional pressure waves running in both directions
// =============================================================================

struct Pipe {
    Delay fwd, bwd;                 // fwd runs away from the engine, bwd runs back
    OnePole lossF, lossB;           // wall friction eats the high frequencies
    double D = 10;                  // travel time in samples
    double S = 1e-3, Z = 1, Y = 1;  // area, impedance, admittance
    double g = 1;                   // broadband loss
    double steep = 0, shF = 0;      // wave steepening (loud peaks travel faster)
    double outF = 0, outB = 0;      // what arrives at the far end / the engine end

    void init(double len, double area, double c, double rho, double lossHz, double gain, double steepness) {
        S = area; Z = rho * c / S; Y = 1 / Z;
        D = std::max(3.0, len / c * SR);
        fwd.init(D * 1.5 + 8); bwd.init(D * 1.5 + 8);
        lossF.set(lossHz); lossB.set(lossHz);
        g = gain; steep = steepness;
    }
    void arrive(double speed) {     // speed: relative speed of sound (hot gas is faster)
        double d = D / speed;
        // Finite-amplitude waves: crests catch up with troughs and form shock fronts.
        double k = clampd(outF * 8.9e-6 * steep, -0.14, 0.14);
        shF += 0.25 * (k - shF);
        outF = lossF.lp(fwd.read(std::max(1.0, d * (1 - shF)))) * g;
        outB = lossB.lp(bwd.read(std::max(1.0, d))) * g;
    }
    void send(double inF, double inB) { fwd.write(inF); bwd.write(inB); }
};

// Gas flow through a valve between a volume (cylinder) and the end of a pipe.
// Solved implicitly, so it stays stable no matter how far the valve is open.
// Returns mass flow out of the volume in kg/s; Upipe is the flow entering the pipe.
static inline double valveFlow(double Pc, double Tc, double V, double Pp, double Tp,
                               double Z, double A, double& Upipe) {
    if (Pp < 0.1 * PATM) Pp = 0.1 * PATM;
    const double d    = Pc - Pp;
    const bool   out  = d >= 0;
    const double Pu   = out ? Pc : Pp, Pd = out ? Pp : Pc, Tu = out ? Tc : Tp;
    const double rho  = Pu / (RGAS * Tu);
    // Volume change on the way through: the gas expands, and takes on the pipe's temperature.
    const double rat  = std::min(6.0, Pu / Pd) * (out ? Tp / Tc : 1.0);
    const double comp = GAM * Pc * DT / V;
    const double Zt   = out ? Z * rat + comp : Z + comp * rat;
    const double k    = 2 * A * A / rho;
    double U = 0.5 * (-k * Zt + std::sqrt(k * k * Zt * Zt + 4 * k * std::fabs(d)));
    U = std::min(U, 0.67 * A * std::sqrt(RGAS * Tu));               // choked at sonic speed
    if (!out) {                                                     // density at the actual port pressure
        Upipe = -U;
        return -U * std::max(0.1 * PATM, Pp - Z * U) / (RGAS * Tp);
    }
    Upipe = U * rat;
    return U * rho;
}

// =============================================================================
//  3. ENGINE DESCRIPTION
// =============================================================================

struct Mock { double life=1, noise=0.26, whine=1, flut=1, rate=1, len=1, pitch=1, agc=0.46, grow=1, drift=1, gust=1, fix=1, kick=0.42, spool=1, breath=1, blen=1, bpitch=1, drv=0, box=1, gw=1, hiss=0.26, puls=1, jet=0.4, turb=1, mech=1, tone=1, fill=1, dist=0, revwhine=0, hum=0; unsigned seed=0;
    double beat=0, miss=0, leak=0, rattle=0, tick=0, belt=0, dust=0, gamepop=0, box4=0, pops=1, wobl=1, open=1, calm=1, thin=1, lift=1, blowLift=1, kickOn=1, rich=1, soft=1, rush=0.156, blowNoise=0.9, blowGain=1.9, clean=1; int fv=6, bv=6, sv=5;
    double whistle8=0, blower8=0, tone8=1, whine8=1, hiss8=1, pops8=0, drone8=0, starve=0, diesel8=0, lash=0;
    double mounts=0, floor=0, slosh=0, wires=0, junk=0, thump=0, badstart=0, cold=0, wet=0, tyres=0; };
static thread_local Mock MK;                     // the page thread builds engines while the sound thread plays one
enum class Kind  { FourStroke, TwoStroke, Rotary };
enum class Blown { None, Turbo, Roots };
enum class Valve { None, BlowOff, Flutter };

struct CylSpec  { double fireDeg; int bank; double headerLen; int header; }; // header -1 = its own
struct PipeSpec { double len, dia, lossHz, gain; };                          // metres, metres, Hz, 0..1

struct EngineSpec {
    std::string name, blurb;
    Kind   kind = Kind::FourStroke;
    bool   diesel = false;
    std::vector<CylSpec> cyl;
    std::vector<double> strength;                // how hard each cylinder pushes, 1 = normal; empty = all alike

    double litres = 2, boreStroke = 1.0, compression = 10.5, rodRatio = 1.7;
    double idle = 850, redline = 6500, inertia = 0.12;
    double breath = 1.0;                         // valve area multiplier
    double evo = 128, evc = 374, ivo = 346, ivc = 588;   // valve timing, deg after firing TDC
    double friction = 1.0;
    double burnVar = 0.03;                       // how much each combustion differs
    double burnDur = 52;
    bool   flap = false;                         // the sound comes from a loose flap, see flapSound()

    double headerDia = 0.042;
    std::vector<PipeSpec> exhaust;               // per bank, collector to tip
    int    crossAfter = -1;                      // X-pipe after this exhaust section
    double crossMix = 0;
    double steep = 1.0;                          // exhaust rasp
    double exNoise = 1.0;                        // turbulence hiss
    double airHz = 11000;                        // distance to the listener dulls the exhaust

    double runnerLen = 0.32, plenum = 3.0;       // metres, litres
    double ductLen = 0.45;

    Blown  blown = Blown::None;
    double boostBar = 0, spool = 1.0, whistle = 1.0;
    int    turbos = 1, rotor = 0;                // rotor of a supercharger: 0 lobes, 1 screws, 2 centrifugal wheel
    double wheelSize = 1;                        // turbo wheel against the size its power asks for
    Valve  bov = Valve::None;

    double crackle = 0.0;                        // pops on the overrun, 0..1
    double exLevel = 1, inLevel = 0.35, mechLevel = 0.18, gearWhine = 0;
    double dryClutch = 0;                        // rattle of a dry clutch's loose plates, 0..1
    std::array<double, 3> block{{850, 1900, 3600}};      // structure resonances, Hz

    double mass = 1400, vmax = 260;              // vehicle
    int    gears = 6;
    double spread = 4.2, shiftTime = 0.22;       // first-to-top ratio spread; under 0.1 s = quick-shift
    std::vector<double> customRatios;            // Optional forward gear ratios (1st..top)
    double grip = 0.9;                           // tyre grip through the driven wheels, in g
    double squeal = 1.0;                         // tyre noise (0 on dirt)
    double pedalTime = 0.20;                     // seconds for the foot to push the gas right down
    bool   propeller = false;                    // propeller load instead of a car
    double propGear = 1.0; int propBlades = 3; double propLevel = 0.5;
};

// =============================================================================
//  4. THE ENGINE SIMULATION
// =============================================================================

struct Telemetry {
    double rpm = 0, throttle = 0, pedal = 0, brake = 0, clutch = 1, map = 1, boost = 0, kmh = 0, kw = 0, nm = 0, slip = 0, g = 0;
    int  gear = 0;
    bool running = false, limiter = false, shifting = false, clutchSlip = false, traction = false, launch = false;
    bool automatic = false, tcOn = true;
};

struct Mode {                                     // one ringing piece of metal
    double a1 = 0, a2 = 0, g = 0, y1 = 0, y2 = 0;
    void set(double f, double t60, double gain) { const double r = std::exp(-6.9 * DT / t60), w = 2 * PI * f * DT; a1 = 2 * r * std::cos(w); a2 = -r * r; g = gain * std::sin(w); }
    double run(double x) { const double y = g * x + a1 * y1 + a2 * y2; y2 = y1; y1 = y; return y; }
};
struct ShiftBox {
    struct Hit { double at = -1, len = 0, force = 0; int bank = 0; };
    struct Rub { double at = -1, len = 0, force = 0; };
    static constexpr int NH = 32; Hit hits[NH]; Rub rubs[4]; int next = 0, nextRub = 0; Mode m[3][6]; Rng r; Biquad air, grind; double ph1 = 0, ph2 = 0, wh = 0, loud = 1; int gear = 0, style = 0;
    void hit(int bank, double at, double len, double force) { hits[next] = {at + 1e-6, len, force * (0.82 + 0.36 * r.uni()), bank}; next = (next + 1) % NH; }
    void rub(double at, double len, double force) { rubs[nextRub] = {at, len, force}; nextRub = (nextRub + 1) % 4; }
    // One stop of the lever: the knob and rod click, the rail in the gearbox answers a moment later.
    double at4[5]{}; int nAt = 0; void stop(double at, double force) { if (nAt < 4) at4[nAt++] = at; hit(0, at, 0.0006, 0.75 * force); hit(1, at + 0.002 + 0.002 * r.uni(), 0.0013, 0.9 * force); hit(0, at + 0.011 + 0.008 * r.uni(), 0.0005, 0.25 * force); }
    // style 0 = paddles, 1 = manual handle, 2 = automatic. Returns when the new gear is in; bite = when the clutch holds again.
    double change(int how, int to, double hard, double& bite) {
        const int from = gear; nAt = 0; style = how; gear = to; const double j = 1 + 0.07 * r.bi(), pace = 1 + 0.13 * r.bi();
        static const double F[3][3][6] = {{{1500, 2150, 3150, 4300, 5600, 7200}, {430, 690, 1020, 1500, 2200, 2900}, {76, 118, 176, 262, 340, 460}},
                                          {{880, 1320, 1950, 2700, 3650, 5100}, {255, 415, 640, 960, 1420, 2050}, {54, 82, 124, 186, 270, 380}},
                                          {{1050, 1600, 2300, 3300, 4400, 5900}, {210, 330, 520, 760, 1100, 1600}, {50, 76, 112, 165, 240, 330}}};
        static const double T[3][6] = {{.040, .032, .026, .020, .014, .010}, {.085, .070, .055, .042, .032, .024}, {.150, .130, .100, .080, .060, .045}};
        static const double G[3][6] = {{.7, 1, .9, .7, .45, .3}, {.8, 1, 1, .8, .6, .4}, {1, .9, .8, .6, .45, .3}};
        for (int b = 0; b < 3; ++b) for (int i = 0; i < 6; ++i) m[b][i].set(F[how][b][i] * j * (1 + 0.03 * r.bi()), T[b][i] * (how == 0 ? 0.6 : 1), G[b][i]);
        if (how == 0) {
            hit(0, 0, 0.0004, 0.55); rub(0.004, 0.035, 0.45); const double t = 0.045 + 0.008 * r.uni();
            hit(0, t, 0.0004, 1.25); hit(1, t + 0.0012, 0.0008, 1.25); hit(2, t + 0.004, 0.004, 0.45 + 0.6 * hard);
            bite = t + 0.02; return t;
        }
        if (how == 2) {                          // the driver's hand, one notch; then oil pressure closes the next clutch pack
            stop(0, 0.55); hit(0, 0.028, 0.0006, 0.35); rub(0.06, 0.09, 0.40);
            const double t = 0.17 + 0.03 * r.uni(); hit(1, t, 0.0035, 0.75); hit(2, t + 0.004, 0.010, 0.75 + 0.6 * hard); hit(1, t + 0.03, 0.003, 0.25);
            bite = t + 0.14; return t;
        }
        // manual: clutch down, out of gear, neutral, across the gate if the column changes, in, clutch up
        hit(2, 0, 0.006, 0.30); hit(1, 0.004, 0.003, 0.30);
        double t = 0.060 * pace; stop(t, 0.60);                                             // out of the old gear
        t += (0.066 + 0.012 * r.uni()) * pace; stop(t, 0.42);                               // the middle
        if (from > 0 && (from - 1) / 2 != (to - 1) / 2) { t += (0.068 + 0.014 * r.uni()) * pace; stop(t, 0.50); }        // one column over
        const double go = (0.095 + 0.02 * r.uni()) * pace; rub(t + go * 0.35, go * 0.6, 1.0); t += go;       // synchro rings rub the gear to speed
        at4[nAt++] = t; hit(0, t, 0.0007, 1.35); hit(1, t + 0.001, 0.0016, 1.75); hit(2, t + 0.003, 0.005, 1.10); hit(1, t + 0.016 + 0.006 * r.uni(), 0.0014, 0.55); hit(0, t + 0.019 + 0.006 * r.uni(), 0.0005, 0.40);
        bite = t + (0.085 + 0.02 * r.uni()) * pace; hit(2, bite, 0.009, 0.55 + 0.95 * hard); hit(1, bite + 0.004, 0.003, 0.35 + 0.45 * hard); hit(1, bite + 0.075, 0.002, 0.22);
        return t;
    }
    double run(double rpm, double load) {
        double y = 0, x[3] = {0, 0, 0}; const double w = r.bi();
        for (auto& h : hits) { if (h.at <= -1) continue; h.at -= DT; if (h.at > 0) continue; const double u = -h.at / h.len; if (u >= 1) { h.at = -1; continue; }
            x[h.bank] += h.force * (1 - std::cos(2 * PI * u)) * DT / h.len * (1 + 0.6 * w); }
        for (int b = 0; b < 3; ++b) { double s = 0; for (auto& q : m[b]) s += q.run(x[b]); y += s * (b == 0 ? 1.0 : b == 1 ? 1.25 : 0.95); }
        double sc = 0; for (auto& q : rubs) { if (q.at <= -1) continue; q.at -= DT; const double u = -q.at / q.len; if (u >= 1) q.at = -1; else if (u > 0) sc += q.force * std::sin(PI * u); }
        if (!set) { set = true; air.bandpass(4200, 0.8, SR); grind.bandpass(1250, 1.1, SR); }
        y += (air.run(w * sc) * (style ? 0.12 : 0.5) + grind.run(w * sc) * (style ? 0.55 : 0.1));
        y *= MK.box * (style == 0 ? 1.25 : style == 1 ? 1.75 : 2.3) * loud;
        if (gear > 0) {                          // gear teeth sing with the load; every gear has its own note, direct drive hardly any
            static const double Z[8] = {15, 19, 24, 27, 31, 34, 37, 40}; const int k = std::min(gear, 8) - 1; const bool direct = gear == (style == 1 ? 4 : style == 2 ? 3 : 6);
            const double lay = rpm / 60 * 0.70; ph1 += lay * Z[k] * DT; ph1 -= std::floor(ph1); ph2 += rpm / 60 * 23 * DT; ph2 -= std::floor(ph2);
            const double want = (direct ? 0.12 : 1.0 - 0.09 * k) * (0.15 + 0.85 * load) * clampd(rpm / 3500, 0.1, 1.3) * (style ? 1.0 : 0.45); wh += (want - wh) * DT * 25;
            y += MK.gw * wh * (style == 1 ? 0.075 : 0.050) * (std::sin(2 * PI * ph1) + 0.45 * std::sin(4 * PI * ph1 + 0.6) + 0.35 * std::sin(2 * PI * ph2));
        }
        return y;
    }
    bool set = false;
};
struct ShiftBox4 {
    struct Hit { double at = -1, len = 0, force = 0; int bank = 0; };
    Hit hits[12]; int next = 0; Mode m[3][4]; Rng r; Biquad air, grind; OnePole soft; double hiss = 0, hissAt = -1, scr = 0, scrT = -1, scrLen = 0, ph1 = 0, ph2 = 0, wh = 0; int gear = 0, style = 0;
    void hit(int bank, double at, double len, double force) { hits[next] = {at + 1e-6, len, force * (0.8 + 0.4 * r.uni()), bank}; next = (next + 1) % 12; }
    // style 0 = paddles, 1 = handle. hard = how much torque the gears take up again, 0..1
    void change(int how, int to, double hard) {
        style = how; gear = to; const double j = 1 + 0.08 * r.bi();
        static const double F[2][3][4] = {{{1900, 3150, 4700, 6900}, {420, 760, 1240, 2050}, {72, 118, 190, 270}}, {{760, 1380, 2250, 3700}, {148, 262, 455, 790}, {46, 71, 112, 165}}};
        static const double T[2][3][4] = {{{.022, .018, .013, .009}, {.040, .032, .024, .018}, {.070, .055, .040, .035}}, {{.060, .045, .034, .022}, {.115, .090, .070, .050}, {.170, .140, .100, .080}}};
        static const double G[3][4] = {{.8, 1, .7, .45}, {1, .9, .7, .5}, {1, .9, .6, .35}};
        for (int b = 0; b < 3; ++b) for (int i = 0; i < 4; ++i) m[b][i].set(F[how][b][i] * j * (1 + 0.03 * r.bi()), T[how][b][i], G[b][i]);
        if (how == 0) {                          // actuator tick, dogs snap in, a small nudge
            hit(0, 0.000, 0.0004, 0.35); hissAt = 0.004; hiss = 0;
            const double t = 0.045 + 0.008 * r.uni();
            hit(0, t, 0.0003, 0.75); hit(1, t + 0.0012, 0.0007, 0.65); hit(2, t + 0.004, 0.004, 0.30 + 0.45 * hard);
        } else {                                 // out of the gate, across, synchro, into the gate, then the clutch takes up the slack
            hit(0, 0.000, 0.0009, 0.45); hit(1, 0.003, 0.002, 0.40); hit(0, 0.012 + 0.01 * r.uni(), 0.0006, 0.22);
            const double t = 0.135 + 0.035 * r.uni(); scrT = t - 0.050; scrLen = 0.045;
            hit(0, t, 0.0008, 0.80); hit(1, t + 0.001, 0.0022, 1.00); hit(2, t + 0.003, 0.006, 0.55);
            hit(0, t + 0.017 + 0.012 * r.uni(), 0.0006, 0.30); hit(1, t + 0.021 + 0.012 * r.uni(), 0.0015, 0.30);
            const double b = t + 0.085 + 0.02 * r.uni(); hit(2, b, 0.009, 0.45 + 0.85 * hard); hit(1, b + 0.004, 0.003, 0.20 + 0.45 * hard);
        }
    }
    double run(double rpm, double load) {
        double y = 0, x[3] = {0, 0, 0}; const double w = r.bi();
        for (auto& h : hits) { if (h.at <= -1) continue; h.at -= DT; if (h.at > 0) continue; const double u = -h.at / h.len; if (u >= 1) { h.at = -1; continue; }
            x[h.bank] += h.force * (1 - std::cos(2 * PI * u)) * DT / h.len * (1 + 0.6 * w); }
        for (int b = 0; b < 3; ++b) { double s = 0; for (auto& q : m[b]) s += q.run(x[b]); y += s * (style ? (b == 0 ? 0.75 : b == 1 ? 1.0 : 1.0) : (b == 0 ? 1.15 : b == 1 ? 1.5 : 1.7)); }
        if (hissAt > -1) { hissAt -= DT; if (hissAt <= 0) { hiss = std::exp(hissAt / 0.012) * (1 - std::exp(hissAt / 0.002)); if (hissAt < -0.08) { hissAt = -1; hiss = 0; } } }
        if (scrT > -1) { scrT -= DT; const double u = -scrT / std::max(scrLen, 1e-6); scr = u > 0 && u < 1 ? std::sin(PI * u) : 0; if (u >= 1) scrT = -1; }
        if (!set) { set = true; air.bandpass(5200, 0.9, SR); grind.bandpass(1500, 1.6, SR); }
        y += air.run(w * hiss) * 0.50 + grind.run(w * scr) * 0.55;
        if (gear > 0) {                          // gear teeth sing with the load; every gear has its own note, direct drive hardly any
            static const double Z[8] = {15, 19, 24, 27, 31, 34, 37, 40}; const int k = std::min(gear, 8) - 1; const bool direct = gear == (style ? 4 : 6);
            const double lay = rpm / 60 * 0.70; ph1 += lay * Z[k] * DT; ph1 -= std::floor(ph1); ph2 += rpm / 60 * 23 * DT; ph2 -= std::floor(ph2);
            const double want = (direct ? 0.12 : 1.0 - 0.09 * k) * (0.15 + 0.85 * load) * clampd(rpm / 3500, 0.1, 1.3) * (style ? 1.0 : 0.45); wh += (want - wh) * DT * 25;
            y += MK.gw * wh * (style ? 0.075 : 0.050) * (std::sin(2 * PI * ph1) + 0.45 * std::sin(4 * PI * ph1 + 0.6) + 0.35 * std::sin(2 * PI * ph2));
        }
        return y;
    }
    bool set = false;
};
#include "wear.hpp"
#include "round8.hpp"
#include "loose.hpp"
class Engine {
public:
    Blower8 blow8; StarterMotor crank8; Slack slack; double banged = 0, thirst = 0, thirstTo = 0, cough = 0; Rng faults;
    LooseBits loose; double dry = 0, sparkOut = 0;                       // round 9: chance that a bang gets no fuel, no spark
    void bang(double amp) { Bank& b = banks[static_cast<size_t>(faults.uni() * .999 * banks.size())]; b.popAmp = amp * 1.15; b.popEnv = b.popTail = 1; b.popRise = 0; b.popTau = 0.0022 + 0.0020 * faults.uni(); b.cluster = 1; ++pops; }
    Wear wear; double gamePop = 0;
    ShiftBox4 shifter4; ShiftBox shifter; double boxOut = 0;
    double boxEnv = 0.6, leakOut = 0, leakAv = 0, exAv = 0;
    double changeGear(int style, int to, double hard, double& bite) {
        const double t = shifter.change(style, to, hard, bite); if (MK.sv == 4) { shifter4.change(style ? 1 : 0, to, hard); shifter4.gear = 0; } fillT = MK.fill > 0 ? bite + 0.03 : 0; fillTo = MK.fill * (style == 1 ? 0.42 : style == 0 ? 0.60 : 0.85); return t;
    }
public:
public:
    EngineSpec spec;

    explicit Engine(const EngineSpec& s, bool calibrate = true) : spec(s) {
        rng.s ^= MK.seed * 2654435761u; if (!rng.s) rng.s = 1; faults.s ^= (MK.seed + 13) * 0x9e3779b1u; if (!faults.s) faults.s = 1;
        build();
        if (spec.blown != Blown::None) blow8.init(spec);
        if (calibrate) calibrateLevels();
    }

    // ---- controls ------------------------------------------------------------
    // The pedals are targets: a foot needs a moment to travel, see pedals().
    void setThrottle(double t) { gasTarget = clampd(t, 0, 1); }
    void setBrake(double b)    { brakeTarget = clampd(b, 0, 1); }
    void setClutch(double c)   { clutchTarget = clampd(c, 0, 1); }              // 1 = pedal pushed down
    void setAutomatic(bool on) { automatic = on && !spec.propeller; }
    void setTraction(bool on)  { tcOn = on; }
    void toggleIgnition()      { if (ignition) ignition = false; else start(); }
    void start()               { ignition = true; starter = 5.0; catchT = 0.45 + 0.5 * rng.uni(); }
    // The host program owns the crankshaft speed. Call before every short slice of audio.
    // The pedal is the game's injection, which has its own travel already. cut = the game's limiter took the fuel away.
    void follow(double rpmNow, bool fire, bool cranking, bool cut) {
        holdRpm = true; ignition = fire || cranking; omega = rpmNow * 2 * PI / 60;
        catchT = fire ? 0 : 1; starter = cranking ? 1 : 0; gameCut = cut; pedal = gasTarget;
    }
    bool sparking() const      { return spark; }
    int pops = 0, blowoffs = 0;                  // sounds synthesized, for the tests
    bool gameCut = false, softLimit = false;     // softLimit: burn less near the redline instead of cutting the spark
    double limitHeat = 1;
    bool softNow() const      { return softLimit && !launchHold; }
    void warmStart()           { ignition = true; catchT = 0; omega = spec.idle * 2 * PI / 60; }
    // Bench mode hands control back to stepCar() and allows live rasp tuning without rebuilding pipes.
    void releaseFollow()       { holdRpm = false; gameCut = false; }
    void setRasp(double s) {
        spec.steep = s;
        for (auto& h : headers) h.pipe.steep = s;
        for (auto& b : banks) for (auto& p : b.pipes) p.steep = s;
    }
    void setSpeedKmh(double k) {
        vel = std::max(0.0, k / 3.6);
        wheel = vel;
        if (gear > 0 && wheel > 0.5) {
            omega = std::max(spec.idle * 2 * PI / 60, wheel * ratio(gear));
            locked = true;
        }
    }
    void setGearDirect(int g) {
        gear = std::max(0, std::min(spec.gears, g));
        shifting = false;
        if (gear > 0 && wheel > 0.5) {
            omega = std::max(spec.idle * 2 * PI / 60, wheel * ratio(gear));
            locked = true;
        } else {
            locked = false;
        }
    }

    enum class Shift { Ok, AtEnd, TooFast };
    Shift shift(int dir) {
        if (spec.propeller) return Shift::AtEnd;
        const int from = shifting ? shiftTo : gear;
        int to = std::max(0, std::min(spec.gears, from + dir));
        if (to == from) return Shift::AtEnd;
        // From neutral while rolling, pick the gear that suits the speed.
        if (from == 0) while (to < spec.gears && gearRpm(to) > spec.redline * 0.85) ++to;
        if (dir < 0 && to > 0 && gearRpm(to) > spec.redline * 1.02) return Shift::TooFast;   // would over-rev
        if (shifting && swapped) { queued = dir; return Shift::Ok; }                       // finish this one first
        if (shifting) { shiftTo = to; return Shift::Ok; }
        beginShift(to);
        return Shift::Ok;
    }
    Shift userShift(int dir) { userHold = 2.5; return shift(dir); }     // the automatic leaves the driver's choice alone for a bit
    void neutral() { if (gear || shifting) { queued = 0; beginShift(0); } }
    double gearRpm(int g) const { return wheel * ratio(g) * 60 / (2 * PI); }              // rpm the wheels would ask for

    Telemetry telemetry() const {
        Telemetry t;
        t.rpm = rpm(); t.throttle = thr; t.pedal = pedal; t.brake = brake; t.clutch = 1 - clutchPedal;
        t.map = pPlenum / PATM; t.boost = boost / 1e5;
        t.kmh = vel * 3.6; t.nm = showT; t.kw = std::max(0.0, showT * omega / 1000);
        t.gear = shifting && swapped ? shiftTo : gear;
        t.running = ignition && rpm() > spec.idle * 0.5; t.limiter = limiting;
        t.shifting = shifting; t.clutchSlip = gear > 0 && !shifting && !locked && pedal > 0.03 && ignition;
        t.slip = slip; t.g = accel / 9.81; t.traction = tcCut > 0.08; t.launch = launchHold; t.automatic = automatic; t.tcOn = tcOn;
        return t;
    }
    double rpm() const { return omega * 60 / (2 * PI); }

    double road = 0, surge = 0, whine = 0, surgeLevel = 1;             // tyres and wind, a fifth microphone signal written by step()

    // One simulation step. Fills the exhaust (stereo), intake and mechanical signals.
    void step(double& exL, double& exR, double& in, double& mech) {
        pedals();
        gearbox();
        controls();
        const double dTheta = (omega + (holdRpm ? MK.wobl * settle() * wobW : 0)) * DT;                               // crank radians this step
        thetaDeg += dTheta * (180 / PI);
        if (thetaDeg >= cycle) thetaDeg -= cycle;

        const double gasSpeed = 0.86 + 0.18 * heat;
        for (auto& h : headers) { h.pipe.arrive(gasSpeed); h.U = 0; }
        for (auto& b : banks) { b.drift += (rng.bi() - b.drift) * 0.0022; b.gust += (rng.bi() - b.gust) * 0.0016; for (auto& p : b.pipes) p.arrive(gasSpeed * (1 + 0.55 * MK.wobl * MK.drift * (MK.calm > 0 ? 1 - 0.8 * smooth01((rpm() / spec.redline - 0.3) / 0.4) : 1) * b.drift)); }

        double torque = 0, knock = 0, runnerFlow = 0;
        for (auto& c : cyls) {
            if (spec.kind == Kind::TwoStroke) stepTwoStroke(c, dTheta, torque, knock, runnerFlow);
            else                              stepFourStroke(c, dTheta, torque, knock, runnerFlow);
        }

        stepIntake(runnerFlow, in);
        stepExhaust(exL, exR);
        if (spec.flap) exL = exR = flapSound();
        stepCrank(torque);
        stepMechanical(knock, mech);

        if (MK.leak > 0) {   // a leak is never louder than the exhaust it leaks from, however small the engine
            const double q = MK.leak * 0.07 * leakOut; leakAv += (q * q - leakAv) * DT * 6; exAv += (exL * exL - exAv) * DT * 6;
            const double fit = std::min(1.0, 0.8 * std::sqrt(exAv / (leakAv + 1e-30))); exL += fit * q; exR += fit * 0.57 * q; } exL *= gEx * spec.exLevel; exR *= gEx * spec.exLevel;
        boxEnv += (std::fabs(exL) - boxEnv) * DT * 4; shifter.loud = clampd(boxEnv / 0.45, 0.6, 1.8); if (!wear.ready) wear.init(static_cast<int>(cyls.size())); gamePop = MK.gamepop > 0 ? wear.pops() : 0; banged -= banged * DT * 4; if (MK.starve > 0) { cough -= DT; if (cough <= 0) { cough = 0.12 + 0.9 * faults.uni() * faults.uni(); thirstTo = faults.uni() < 0.55 ? 0.5 + 0.9 * faults.uni() : 0.05; } thirst += (thirstTo - thirst) * DT * 18; }
        boxOut = MK.lash * 0.7 * slack.run() + loose.run() + wear.run(rpm() / spec.redline, thrLP) * shifter.loud + shifter.run(rpm(), thrLP) + MK.box4 * shifter4.run(rpm(), thrLP); whine = blowerSound(); in = in * gIn * spec.inLevel + whine;
        if (spec.propeller) { double p = propSound(); exL += p; exR += p; }
    }

public:
    struct Cylinder {
        CylSpec s{};
        int header = 0;
        double V = 0, P = PATM, T = 400, m = 0, mf = 0;   // volume, pressure, temp, mass, fresh mass
        double back = 0;                                   // burnt gas pushed back into the intake
        double Q = 0, xb = 0, burnStart = 0, burnDur = 50; // heat release
        bool   armed = true, burning = false;
        double Ux = 0;                                     // last exhaust flow
        double mood = 0, odd = 0, tired = 0, premixed = 0, flash = 5; double trim = 1;                                   // each cylinder is a little different
        double Pcc = PATM;                                 // crankcase pressure (two-stroke)
        double lastPh = 0;
        Pipe   runner;
    };
    struct Header { Pipe pipe; int bank = 0; double U = 0, Ulast = 0; };
    struct Bank {
        std::vector<Pipe> pipes;
        std::vector<int>  heads;
        OnePole tip, n1, n2, air;
        OnePole top, leakN, leakHp, leakTop; double leakP = 0, popRough = 0, sideU = 0, sideP = 0, quiet = 0, jetAv = 1e-9, burst = 0, puls = 1, fuel = 0, popEnv = 0, popTail = 0, popAmp = 0, popRise = 0, popTau = 0.002, cluster = 0, drift = 0, gust = 0, hiss1 = 0, hiss2 = 0, fav = 0, hiss3 = 0, hiss4 = 0, spare = 0, airC = 1, panL = 0.7, panR = 0.7;
        double pj = 0, fIn = 0;
    };

    std::vector<Cylinder> cyls;
    std::vector<Header>   headers;
    std::vector<Bank>     banks;
    Pipe duct;
    OnePole ductTip, inNoise;
    Rng rng;
    Rng plates{0x5bd1e995u}; double clink = 0; Biquad basket[3];      // see clutchRattle()

    double cycle = 720, norm = 1;             // shaft degrees per cycle; scale to 4-stroke degrees
    double Vd = 0, Vc = 0, crankR = 0, rodL = 0, pistonA = 0;
    double Aex = 0, Ain = 0, Athr = 0, Vpl = 0;

    double omega = 0, thetaDeg = 0;
    double pedal = 0, thr = 0, thrLP = 0, idleTrim = 0.02, idleAir = 0, idleSpark = 1, rateLP = 0, lastRpm = 0, brake = 0;
    double gasTarget = 0, brakeTarget = 0, clutchTarget = 0, clutchPedal = 0, want = 0, alpha = 0, lastOmega = 0;
    double pPlenum = PATM, boost = 0, turbo = 0, exFlow = 0, exFlowRef = 1, throttleFlow = 0;
    double heat = 0.4, torqueLP = 0, peakTorque = 100;
    bool   ignition = false;
    double catchT = 0, starter = 0, fuelCut = 0, limitHold = 0;
    bool   limiting = false, overrun = false, cutSpark = false;
    bool   holdRpm = false;
    // gearbox and clutch
    int    gear = 0, shiftFrom = 0, shiftTo = 0, queued = 0;
    bool   shifting = false, swapped = false, quick = false, locked = false, automatic = false, launchHold = false;
    double shiftT = 0, bite = 1, twist = 0, shaftT = 0, autoWait = 0, userHold = 0, matchedT = 0;
    // car
    double vel = 0, accel = 0, wheel = 0, slip = 0, tyreF = 0, gTop = 1, tcCut = 0, tcHeld = 0, showT = 0;
    bool   tcOn = true;
    double hw[7]{}; Biquad sg1, sg2; double spoolUp = 0; Biquad br1, br2, sp1; int sgN = 0, sgN2 = 0; double chopA = 1, bovLen = 1, chopK = 0, chopJ = 1, sgT = 0; double bovPhase = 0, bovT = 0, bovAmp = 0, lastThr = 0;
    double phTurbo = 0, phBlower = 0, phGear = 0, phStart = 0, phProp = 0;
    OnePole bovLp, bovHp, propLp, propHp, whLp, roadLp, windLp, windHp, scrubLp;
    Biquad sq1, sq2;
    double sqEnv = 0, clunk = 0;
    double gulp = 0, gulpAv = 1e-6, phBlade = 0, dive = 0, bovGate = 1; double fillT = 0, fillTo = 0, sinceLift = 9, blowLP = 0, breathT = 0; double wob = 0, wobW = 0, tMean = 0;

    // loose flap
    double push = 0, gut = 0, tank = 1, flapX = -1, flapV = 0, flowWas = 0, leak = 0, grip = 1;
    OnePole sway, soft, wet;
    Biquad cheeks;

    Biquad res[3];
    double tick = 0; OnePole tickLp, knockHp, mechLp;

    double gEx = 1, gIn = 1, gMech = 1;
    int can = -1; double sideC = 0, sideL = 0;

    // ---- construction --------------------------------------------------------
    void build() {
        const int n = static_cast<int>(spec.cyl.size());
        cycle = spec.kind == Kind::Rotary ? 1080 : (spec.kind == Kind::TwoStroke ? 360 : 720);
        norm  = spec.kind == Kind::Rotary ? 720.0 / 1080.0 : 1.0;
        Vd = spec.litres * 1e-3 / n;
        if (spec.kind == Kind::Rotary) Vd = spec.litres * 1e-3 / (n / 3.0);     // three faces per rotor
        Vc = Vd / (spec.compression - 1);
        const double bore = std::cbrt(4 * Vd * spec.boreStroke / PI);
        pistonA = PI * bore * bore / 4;
        crankR = Vd / pistonA / 2;
        rodL = crankR * 2 * spec.rodRatio;
        Aex = 0.120 * pistonA * spec.breath;
        Ain = 0.155 * pistonA * spec.breath;
        const int breathers = spec.kind == Kind::Rotary ? n / 3 : n;
        // Few cylinders share a throttle poorly (their intake strokes do not overlap), so it must be larger.
        Athr = 0.085 * pistonA * breathers * spec.breath * std::pow(std::max(1.0, 4.0 / breathers), 0.7);
        if (spec.kind == Kind::TwoStroke) Athr *= 1.4;
        Vpl = spec.plenum * 1e-3;

        const double cEx = 575, rhoEx = 0.40, cIn = 345, rhoIn = 1.19;

        int nb = 0;
        for (auto& c : spec.cyl) nb = std::max(nb, c.bank + 1);
        banks.resize(nb);
        const double Sh = PI * spec.headerDia * spec.headerDia / 4;

        cyls.resize(n);
        for (int i = 0; i < n; ++i) {
            Cylinder& c = cyls[i];
            c.s = spec.cyl[i];
            c.odd = rng.bi(); { const double u = rng.uni(); c.tired = u * u; } c.trim = 1 + 0.012 * c.odd;
            c.V = volume(0); c.m = PATM * c.V / (RGAS * 400);
            const double Sr = 0.28 * pistonA * spec.breath;
            c.runner.init(spec.runnerLen * (1 + 0.008 * rng.bi()), Sr, cIn, rhoIn, 6500, 1.0, 0);   // no broadband loss: it would act as an air leak
            int h = c.s.header;
            if (h < 0) h = static_cast<int>(headers.size());
            if (h >= static_cast<int>(headers.size())) {
                headers.resize(h + 1);
                headers[h].bank = c.s.bank;
                headers[h].pipe.init(c.s.headerLen * (1 + 0.004 * rng.bi()), Sh, cEx * 1.06, rhoEx, 14000, 0.985, spec.steep);
                banks[c.s.bank].heads.push_back(h);
            }
            c.header = h;
        }
        for (int b = 0; b < nb; ++b) {
            Bank& bk = banks[b];
            for (auto& p : spec.exhaust) {
                bk.pipes.emplace_back();
                // small left/right length differences keep the two tips from sounding cloned
                bk.pipes.back().init(p.len * (1 + 0.035 * b / std::max(1, nb)), PI * p.dia * p.dia / 4,
                                     cEx * 0.95, rhoEx, p.lossHz, p.gain, spec.steep);
            }
            const double rTip = spec.exhaust.back().dia / 2;
            bk.tip.set(clampd(0.18 * cEx / rTip, 800, 9000));
            bk.n1.set(3200); bk.leakN.set(3500); bk.leakHp.set(420); bk.leakTop.set(4200); bk.top.set(3000); bk.n2.set(260); bk.air.set(spec.airHz); airA = bk.air.a;
            const double pan = nb == 1 ? 0 : (2.0 * b / (nb - 1) - 1) * 0.55;
            bk.panL = std::cos((pan + 1) * PI / 4); bk.panR = std::sin((pan + 1) * PI / 4);
        }

        duct.init(spec.ductLen, Athr * 1.7, cIn, rhoIn, 7000, 0.97, 0);
        ductTip.set(clampd(0.18 * cIn / std::sqrt(Athr * 1.7 / PI), 500, 6000));
        inNoise.set(3500);

        for (int i = 0; i < 3; ++i) res[i].bandpass(spec.block[i], i == 0 ? 2.2 : 3.0, SR);
        tickLp.set(5500); knockHp.set(700); mechLp.set(9000);
        kOpen = lpCoef(25); kClose = lpCoef(spec.shiftTime < 0.1 ? 18 : 11);
        bovLp.set(5200); bovHp.set(900); propLp.set(700); propHp.set(60); whLp.set(9000);
        basket[0].bandpass(1450, 9, SR); basket[1].bandpass(2350, 12, SR); basket[2].bandpass(3600, 14, SR);
        roadLp.set(260); windLp.set(900); windHp.set(250); scrubLp.set(2600);
        sway.set(2.5); soft.set(2600); wet.set(3500); cheeks.bandpass(250, 1.1, SR);
        sq1.bandpass(815, 14, SR); sq2.bandpass(1240, 11, SR);

        for (size_t i = 1; i < spec.exhaust.size(); ++i) if (spec.exhaust[i].dia > 1.3 * spec.exhaust[0].dia && (can < 0 || spec.exhaust[i].dia > spec.exhaust[can].dia)) can = static_cast<int>(i);
        const double hz = 0.5 * spec.redline / 120 * n * norm / nb * (spec.kind == Kind::TwoStroke ? 2 : 1), w = 2 * PI * hz, room = clampd(0.0011 * spec.litres / nb, 0.0004, 0.004);
        sideC = DT * GAM * PATM / room; sideL = DT * w * w * room / (GAM * PATM);
        const double perCycle = spec.kind == Kind::TwoStroke ? 2 : 1;
        const double shown = spec.litres * (spec.kind == Kind::Rotary ? 2 : 1);
        peakTorque = 95 * shown * perCycle * (1 + 0.8 * spec.boostBar);
        exFlowRef = shown * 1e-3 * perCycle * 1.1 * spec.redline / 120 * 0.42;
        gTop = spec.redline * 2 * PI / 60 / (spec.vmax / 3.6);
    }

    // Run on a virtual dyno for a moment and set each microphone to the same level,
    // so exLevel / inLevel / mechLevel mean the same thing for every engine.
    void calibrateLevels() {
        Engine t(spec, false);
        t.ignition = true; t.holdRpm = true; t.gasTarget = t.pedal = 1; t.heat = 1; t.turbo = 1;
        t.omega = spec.redline * 0.7 * 2 * PI / 60;
        double e = 0, i = 0, m = 0; int k = 0;
        OnePole hL, hR, hI; hL.set(35); hR.set(35); hI.set(35);
        const int warm = static_cast<int>(SR * 0.45), total = static_cast<int>(SR * 0.85);
        t.spec.exLevel = t.spec.inLevel = t.spec.mechLevel = 1; t.muteExtras = true;
        for (int s = 0; s < total; ++s) {
            double a, b, c, d; t.step(a, b, c, d);
            a = hL.hp(a); b = hR.hp(b); c = hI.hp(c);
            if (s > warm) { e += a * a + b * b; i += c * c; m += d * d; ++k; }
        }
        gEx = 1 / std::sqrt(e / k + 1e-12);
        gIn = 1 / std::sqrt(i / k + 1e-12);
        gMech = 1 / std::sqrt(m / k + 1e-12);
    }
    bool muteExtras = false;

    // ---- geometry ------------------------------------------------------------
    double volume(double deg) const {
        const double a = deg * PI / 180;
        if (spec.kind == Kind::Rotary) return Vc + Vd * 0.5 * (1 - std::cos(a));
        const double s = crankR * std::sin(a);
        return Vc + pistonA * (crankR + rodL - crankR * std::cos(a) - std::sqrt(rodL * rodL - s * s));
    }
    // Opening of a valve (smooth cam) or port (quick, square-ish) at an angle, 0..1.
    double opening(double ph, double open, double close) const {
        double u = (ph - open) / (close - open);
        if (u <= 0 || u >= 1) return 0;
        double s = std::sin(PI * u);
        return spec.kind == Kind::FourStroke ? s * s * (1.35 - 0.35 * s * s) : std::sqrt(s);
    }

    // ---- the driver's feet ----------------------------------------------------------
    static double travel(double now, double to, double secondsUp, double secondsDown) {
        return now + clampd(to - now, -DT / secondsDown, DT / secondsUp);
    }
    void pedals() {
        pedal       = travel(pedal, gasTarget, spec.pedalTime, spec.pedalTime * 0.55);
        brake       = travel(brake, brakeTarget, 0.25, 0.12);
        clutchPedal = travel(clutchPedal, clutchTarget, 0.09, 0.11);
    }

    // ---- gearbox: what the driver's hand, foot and the gearbox do during a shift ----------
    void beginShift(int to) {
        shiftFrom = gear; shiftTo = to; shifting = true; swapped = false; shiftT = matchedT = 0;
        quick = spec.shiftTime < 0.1 && gear > 0 && to > gear;
        if (gear == 0) { bite = 0; locked = false; }
    }
    void swapGear() {
        gear = shiftTo; swapped = true; twist = 0;
        clunk = 6.0 + 9.0 * clampd(std::fabs(shaftT) / peakTorque, 0, 1);              // dogs / synchros engaging
    }
    void finishShift() {
        shifting = false; autoWait = std::max(0.30, userHold); userHold = 0;
        if (queued) { const int q = queued; queued = 0; shift(q); }
    }
    void gearbox() {
        alpha += ((omega - lastOmega) / DT - alpha) * DT * 70; lastOmega = omega;          // crank acceleration
        want = pedal; cutSpark = false;
        double biteTo = 1, open = 0.045, close = 0.12;
        launchHold = spec.crackle >= 0.3 && !spec.diesel && ignition && gear == 1 && !shifting
                     && brake > 0.35 && pedal > 0.75 && vel < 0.7;

        if (shifting) {
            shiftT += DT;
            const double S = spec.shiftTime, idleW = spec.idle * 2 * PI / 60, redW = spec.redline * 2 * PI / 60;
            const double wt = std::max(wheel * ratio(shiftTo), idleW);                     // crank speed the new gear needs
            if (shiftTo == 0) {                                                            // out of gear
                biteTo = 0; open = 0.025;
                if (bite < 0.05 || gear == 0) { swapGear(); bite = 1; locked = false; finishShift(); }
            } else if (quick) {                                                            // sequential / dual clutch, foot stays down
                cutSpark = !(swapped && omega < wt * 1.05) && shiftT < S * 1.2 + 0.15;
                open = S * 0.3; close = S * 0.6;
                biteTo = swapped ? 1 : 0;
                if (!swapped && bite < 0.1 && shiftT > S * 0.5) { swapGear(); locked = true; }
                if (swapped && bite > 0.99 && !cutSpark) finishShift();
            } else if (shiftTo > shiftFrom && shiftFrom > 0) {                              // foot lifts, clutch, lever, clutch, foot down
                want = swapped ? pedal * smooth01((bite - 0.25) / 0.6) : 0;
                biteTo = swapped || shiftT < 0.03 ? 1 : 0;
                close = S * 0.8;
                if (!swapped && bite < 0.05 && shiftT > S * 0.6) { swapGear(); locked = wt > idleW * 1.1; }
                if (swapped && bite > 0.99) finishShift();
            } else {                                                                       // down: blip the gas to match revs
                if (!swapped && bite < 0.05 && shiftT > S * 0.5) { swapGear(); locked = wt > idleW * 1.1; bite = 0; }
                const double ahead = omega + alpha * 0.050;                                 // where the revs are heading
                if (std::fabs(omega - wt) < 0.030 * redW) matchedT += DT;
                const bool ready = swapped && (matchedT > 0.012 || shiftT > S + 0.50);
                biteTo = ready ? 1 : 0; close = 0.10;
                const double blip = clampd(9.0 * (wt * 1.01 - ahead) / redW + 0.05, 0, 0.95);
                want = ready ? std::max(pedal * smooth01((bite - 0.2) / 0.6), blip * (1 - bite) * 0.4) : blip;
                if (ready && bite > 0.99) finishShift();
            }
        } else if (automatic) automaticShifts();
        bite = travel(bite, biteTo, close, open);

        // Traction control: closes the throttle a little and drops the odd spark.
        if (tcOn && gear > 0 && !launchHold && pedal > 0.03) {
            const double over = slip - 0.17;                                            // aim for the peak of the tyre's grip
            tcHeld = clampd(tcHeld + over * DT * (over > 0 ? 9 : 14), 0, 0.8);
            tcCut = clampd(tcHeld + 0.6 * over, 0, 0.9) * (tcHeld > 0 ? 1 : 0);
        } else tcHeld = tcCut = 0;
        want *= 1 - 0.8 * tcCut;
    }
    void automaticShifts() {
        if (autoWait > 0) { autoWait -= DT; return; }
        const double red = spec.redline, r = rpm();
        if (!ignition || r < spec.idle * 0.7) return;
        if (gear == 0) { if (pedal > 0.03) shift(+1); return; }
        const double up = std::max(spec.idle * 1.8, red * (0.29 + 0.685 * pedal));
        const double down = red * std::max(0.17 + 0.55 * pedal, brake > 0.1 ? 0.32 + 0.34 * brake : 0.0);
        if (gear < spec.gears && locked && pedal > 0.02 && r > up && std::fabs(slip) < 0.25) shift(+1);
        else if (gear > 1 && gearRpm(gear - 1) < down) shift(-1);
    }

    // ---- idle control, limiter, turbo --------------------------------------------------
    void controls() {
        const double r = rpm(), red = spec.redline;
        thrLP += (want > thrLP ? kOpen : kClose) * (want - thrLP);

        // Idle governor: bleeds in just enough air (diesel: fuel) to keep the engine turning.
        const double err = clampd((spec.idle - r) / spec.idle, -1, 1);
        rateLP += ((r - lastRpm) / (DT * spec.idle) - rateLP) * DT * 12;    // idle speeds gained per second
        lastRpm = r;
        if (ignition && !holdRpm && r < spec.idle * 2.2 && thrLP < 0.03 && catchT <= 0 && !(gear > 0 && locked))
            idleTrim = clampd(idleTrim + clampd(err, -0.3, 0.4) * DT * (spec.diesel ? 0.35 : 0.014), 0.0005, spec.diesel ? 0.45 : 0.08);
        if (spec.diesel) { thr = clampd(std::max(thrLP, clampd(idleTrim + 0.30 * err, 0, 0.5)), 0, 1); idleAir = 0; }
        else             { thr = clampd(thrLP, 0, 1); idleAir = clampd(idleTrim + 0.012 * err - 0.002 * rateLP, 0, 0.12); }
        idleSpark = r < spec.idle * 1.5 && thr < 0.05 ? clampd(1 + 2.5 * err, 0.45, 1.25) : 1;
        if (!ignition) thr = idleAir = 0;

        // Rev limiter: cuts the spark until the revs have dropped a little. Holding the brake
        // and the gas in first gear uses it as launch control, at a lower speed.
        const double lim = launchHold ? spec.idle + 0.42 * (red - spec.idle) : red;
        if (limiting) { limitHold -= DT; if (limitHold <= 0 && r < lim * 0.978) limiting = false; }
        else if (r > lim && !holdRpm) { limiting = true; limitHold = 0.012; }

        if (fillT > 0) { fillT -= DT; sinceLift = 0; thr = std::max(thr, fillTo); }
        else if (want > 0.4) { sinceLift = 0; } else sinceLift += DT;
        if (MK.lift > 0 && ignition && !spec.diesel && r > spec.idle * 1.4) thr = std::max(thr, 0.50 * std::exp(-sinceLift / 0.26));
        // Overrun: most injected engines stop fuelling when you lift off, and ease it back in near idle.
        overrun = (MK.lift <= 0 || sinceLift > 0.30) && want < 0.02 && thrLP < 0.08 && !spec.diesel && r > spec.idle * (overrun ? 1.5 : 2.0);
        fuelCut = clampd(fuelCut + DT * (overrun ? 7.0 : (want > 0.02 ? -40.0 : -4.0)), 0, 1);
        if (catchT > 0) catchT -= DT;                                   // still cranking, not caught yet
        spark = ignition && !cutSpark && (!limiting || softNow()) && !gameCut && catchT <= 0;

        if (starter > 0) { starter -= DT; if (r > spec.idle * 0.7) starter = 0; }
        else if (ignition && !holdRpm && r < spec.idle * 0.35) starter = 2.0;          // about to stall: crank it again

        // Forced induction
        if (spec.blown == Blown::Turbo) {
            double drive = clampd(exFlow / exFlowRef, 0, 1.6);
            const double came = smooth01((r / red - MK.kick + 0.07) / 0.14); double target = std::min(1.0, std::pow(drive, 0.8) * (0.25 + 0.75 * thr) * (MK.kickOn > 0 ? 0.18 + 0.82 * came : 1));
            double tau = std::max(0.02, (target > turbo ? 0.55 - 0.25 * came * MK.kickOn : (spec.bov == Valve::Flutter && MK.fv >= 4 ? 0.62 * MK.len : 0.85)) * spec.spool * MK.spool); spoolUp += (std::max(0.0, target - turbo) / tau - spoolUp) * DT * 12;
            turbo += (target - turbo) * DT / tau;
            boost = spec.boostBar * 1e5 * turbo * turbo;
            if (lastThr - thrLP > (holdRpm ? 0.15 : 0.35) && (spec.bov != Valve::Flutter || MK.fv < 4) && boost > 0.22e5 && (!valve8() && (bovT <= (spec.bov == Valve::BlowOff && MK.bv > 0 ? 0.4 * bovLen : 0) || bovGate < 0.3)) && spec.bov != Valve::None) {
                bovT = spec.bov == Valve::BlowOff ? 0.55 : 1.0;
                bovAmp = clampd(boost / (spec.boostBar * 1e5), 0, 1); if (spec.bov == Valve::Flutter) bovT = bovLen = MK.fv == 2 ? MK.len * (0.35 + 0.75 * bovAmp) : 0.95; bovPhase = 0; chopK = 0; chopJ = 1; ++blowoffs;
                if (spec.bov == Valve::BlowOff) { bovT = bovLen = MK.bv == 6 ? MK.blen * (0.55 + 0.95 * bovAmp) : MK.bv == 3 ? MK.blen * (0.35 + 0.55 * bovAmp) : 0.55; bovGate = 1; }
            }
            if (valve8()) {
                if (lastThr - thrLP > (holdRpm ? 0.15 : 0.35) && boost > 0.22e5 && (blow8.left <= 0 || blow8.age > 0.4)) { const double full = clampd(boost / (spec.boostBar * 1e5), 0, 1); blow8.open(full, clampd(0.5 + 0.5 * spec.boostBar, 0.6, 2), spec.bov == Valve::Flutter); ++blowoffs; }
                if (thrLP > 0.3 && thrLP > lastThr) blow8.amp -= blow8.amp * DT / 0.04;      // open throttle: the air has somewhere to go again
                if (spec.bov == Valve::BlowOff && blow8.left > 0 && blow8.age < 0.03) turbo -= turbo * DT / 0.135;
            } else if (spec.bov == Valve::BlowOff && bovT > bovLen - 0.03) turbo -= turbo * DT / 0.135;
            lastThr += (thrLP - lastThr) * DT * 9;
        } else if (spec.blown == Blown::Roots) {
            if (MK.blower8 > 0 && !muteExtras) { const double to = smooth01((pPlenum / PATM - 0.62) / 0.26); blow8.shut += (to - blow8.shut) * DT / (to > blow8.shut ? 0.07 : 0.05); } else blow8.shut = 1;
            boost = spec.boostBar * 1e5 * smooth01(thr * 1.3) * (spec.rotor == 2 ? clampd(r * r / (red * red) * 1.7, 0, 1) : clampd(r / red * 1.8, 0, 1)) * blow8.shut;
        }
        double load = clampd(exFlow / exFlowRef, 0, 1);
        heat += (load - heat) * DT * 1.2;
    }
    bool valve8() const { return (spec.bov == Valve::Flutter && MK.fv == 8) || (spec.bov == Valve::BlowOff && MK.bv == 8); }
    bool spark = false;
    double airA = 1; double kOpen = 0, kClose = 0;                                       // throttle plate speed

    // ---- combustion ------------------------------------------------------------
    // Called once per cycle: decides how much heat this charge will release and when.
    void armCombustion(Cylinder& c) {
        const double n = clampd(rpm() / spec.redline, 0, 1);
        const double fresh = clampd(c.mf / std::max(c.m, 1e-9), 0, 1), residual = 1 - fresh;
        const double fuelMix = 2.55e6;                                   // J per kg of mixture
        double eff = 1, late = 0;
        c.burning = false;
        if ((MK.starve > 0 || dry > 0) && ignition && catchT <= 0 && faults.uni() < clampd(MK.starve * thirst * (0.15 + 0.85 * thr) + dry, 0, 0.95)) return;

        if (spec.diesel) {
            if (!ignition || (limiting && !softNow()) || catchT > 0) return;
            double full = c.mf * 1.75e6;
            c.Q = full * std::min(1.0, thr) * (1 + spec.burnVar * rng.gauss()) * (c.trim + 0.05 * MK.life * c.odd) * strong(c) * std::max(0.15, 1 - 0.75 * MK.beat * c.tired);
            if (rpm() > spec.redline * 0.97) c.Q *= clampd((spec.redline * 1.03 - rpm()) / (spec.redline * 0.06), 0, 1);
            if (MK.diesel8 > 0) ignitionDelay(c, n, clampd(c.Q / std::max(full, 1e-9), 0.001, 1)); else { c.burnStart = -9 - 7 * n; c.burnDur = 62; }
            c.burning = c.Q > 0; c.xb = 0; wear.fire(static_cast<int>(&c - &cyls[0]), n, thr, false);
            c.mf *= 1 - 0.9 * clampd(c.Q / std::max(full, 1e-9), 0, 1);      // oxygen used up
            return;
        }
        // Exhaust gas left in the cylinder slows and sometimes kills the burn -> lumpy idle.
        double dil = clampd((residual - 0.16) / 0.40, 0, 1);
        // Combustion is steadier at full load than at idle.
        const double steady = 1 - 0.65 * clampd(pPlenum / PATM, 0, 1);
        c.mood = -0.35 * c.mood + rng.gauss(); eff = 1 + 0.075 * MK.life * settle() * c.mood - 0.45 * dil + (spec.burnVar * steady * 1.4 + 0.16 * dil) * rng.gauss();
        bool fire = spark && !(rng.uni() < (dil - 0.62) * 0.9) && !(rng.uni() < tcCut * 0.5) && !(sparkOut > 0 && faults.uni() < sparkOut) && !(MK.miss > 0 && rng.uni() < MK.miss * (0.6 + 1.8 * c.tired));
        if (ignition) wear.fire(static_cast<int>(&c - &cyls[0]), n, thr, !fire);

        const double firings = std::max(1.0, omega * (180 / PI) / cycle * static_cast<double>(cyls.size())), keen = spec.crackle * popSpeed();
        if (MK.pops8 > 0 && fire && (fuelCut > 0 || (holdRpm && sinceLift > 0.015 && sinceLift < 0.16))) {
            const bool coast = fuelCut > 0;
            if (rng.uni() < (coast ? 9 * fuelCut * (0.55 + 1.6 * banged) : 16.0) * keen / firings) { late = 38 + 38 * rng.uni(); eff *= 0.35 + 0.6 * rng.uni(); banged = 1; }
            else if (coast && rng.uni() < fuelCut) { banks[c.s.bank].fuel += c.mf * std::min(keen, 1.0) * 0.30; return; }
        }
        else if (MK.lift > 0 && fire && holdRpm && sinceLift > 0.015 && sinceLift < 0.16 && rng.uni() < spec.crackle * 0.55) { late = 40 + 22 * rng.uni(); }
        else if (fire && fuelCut > 0) {
            // On the overrun a crackle tune fires a few cylinders very late, straight into the exhaust.
            if (rng.uni() < spec.crackle * 0.45 * fuelCut) { late = 48 + 25 * rng.uni(); eff *= 0.95; }
            else if (rng.uni() < fuelCut) { banks[c.s.bank].fuel += c.mf * spec.crackle * 0.6; return; }
        }
        if (!fire) {
            if (catchT <= 0) banks[c.s.bank].fuel += c.mf * (0.25 + spec.crackle);        // unburnt mixture leaves
            return;
        }
        c.Q = c.mf * fuelMix * clampd(eff, 0.1, 1.25) * (c.trim + 0.05 * MK.life * c.odd) * strong(c) * std::max(0.15, 1 - 0.75 * MK.beat * c.tired) * idleSpark * limitHeat;
        if (softNow() && !holdRpm) c.Q *= clampd((spec.redline * 1.03 - rpm()) / (spec.redline * 0.06), 0, 1);
        double adv = 9 + 17 * n + 6 * (1 - clampd(pPlenum / PATM, 0, 1)) - 6 * dil;
        if (spec.boostBar > 0) adv -= 5 * boost / (spec.boostBar * 1e5);
        c.burnStart = -adv + late + 2.6 * MK.life * settle() * rng.gauss();
        c.burnDur = spec.burnDur * (1 + 0.55 * dil) * (1 + 0.08 * steady * rng.gauss());
        c.burning = true; c.xb = 0;
        c.mf *= 0.02;                                                    // burnt: no longer fresh mixture
    }

    double strong(const Cylinder& c) const { const size_t i = static_cast<size_t>(&c - &cyls[0]); return i < spec.strength.size() ? spec.strength[i] : 1; }

    void ignitionDelay(Cylinder& c, double n, double load) {
        const double inject = -13 - 17 * n, V = volume(inject + 3), squeeze = std::pow(c.V / V, GAM);
        const double bar = c.P * squeeze / 1e5, T = c.T * squeeze * V / c.V, degPerMs = std::max(1.0, rpm() * 6e-3);
        const double ms = clampd(3.45 * std::exp(2100 / T) * std::pow(bar, -1.02), 0.15, 2.5) * (1 + 0.10 * rng.gauss()), wait = std::min(ms * degPerMs, 30.0);
        c.burnStart = inject + wait; c.flash = 0.35 * degPerMs + 1.5; c.burnDur = 40 + 30 * load;
        c.premixed = std::min(0.8, 0.22 * std::tanh(0.028 * wait / 0.22) / load) * std::min(1.4, 0.4 + 0.6 * MK.diesel8);
    }

    double burnHeat(Cylinder& c, double ph) {                            // ph: -360..360 around TDC
        if (!c.burning || ph < c.burnStart) return 0;
        double u = (ph - c.burnStart) / c.burnDur, x;
        if (u >= 1) { x = 1; c.burning = false; }
        else {
            x = 1 - std::exp(-6 * u * u * u);
            if (spec.diesel) {                                           // premixed "clack", then the slow burn
                double p = clampd(u / 0.085, 0, 1);
                double share = 0.34 - 0.20 * thr;
                x = share * p * p * (3 - 2 * p) + (1 - share) * (1 - std::exp(-4.6 * u));
                if (MK.diesel8 > 0) { p = clampd((ph - c.burnStart) / c.flash, 0, 1); x = c.premixed * p * p * (3 - 2 * p) + (1 - c.premixed) * (1 - std::exp(-4.6 * u * std::sqrt(u))); }
            }
        }
        double dq = c.Q * std::max(0.0, x - c.xb);
        c.xb = std::max(c.xb, x);
        return dq;
    }

    // Shared by all engine types: compression/expansion, heat release, wall losses, crank torque.
    void compress(Cylinder& c, double Vn, double ph, double dTheta, double under, double& torque, double& knock) {
        const double P0 = c.P, r = (Vn - c.V) / Vn;
        c.P *= 1 - GAM * r + 0.5 * GAM * (GAM - 1) * r * r;
        double dq = burnHeat(c, ph);
        c.T = c.P * Vn / (c.m * RGAS);
        const double hA = 1500 * pistonA * (0.25 + c.P * 4e-7) * (0.4 + omega * 2.2e-3);
        dq -= hA * (c.T - 460) * DT * 2.2;
        c.P += (GAM - 1) * dq / Vn;
        if (c.P < 3000) c.P = 3000;
        if (dTheta > 1e-7) torque += (0.5 * (P0 + c.P) - under) * (Vn - c.V) / dTheta;
        knock += c.P - P0;
        c.V = Vn;
    }

    void exhaustFlow(Cylinder& c, double A) {
        Header& h = headers[c.header];
        if (A <= 1e-9) { c.Ux = 0; return; }
        double Up;
        const double Pp = PATM + 2 * h.pipe.outB + h.pipe.Z * (h.Ulast - c.Ux);
        const double md = valveFlow(c.P, c.T, c.V, Pp, 850, h.pipe.Z, A, Up);
        moveMass(c, md, 850, 0);
        Up *= (1 + 0.04 * MK.jet * spec.exNoise * rng.bi());               // turbulent jet at the valve
        c.Ux = Up; h.U += Up;
        exFlow += std::max(0.0, md) * DT * 6;
    }

    // Move mass across a cylinder boundary (md > 0 leaves). fresh: share of incoming gas that can burn.
    void moveMass(Cylinder& c, double md, double Tin, double fresh) {
        const double dm = md * DT;
        if (dm >= 0) {
            double f = std::min(0.5, dm / c.m);
            c.P -= GAM * RGAS * c.T * dm / c.V;
            // Two-stroke ports aim the fresh charge away from the exhaust, so mostly burnt gas leaves first.
            const double lost = spec.kind == Kind::TwoStroke ? 0.3 : 1.0;
            c.m *= 1 - f; c.mf = std::min(c.mf * (1 - f * lost), c.m * 0.97);
        } else {
            c.P -= GAM * RGAS * Tin * dm / c.V;
            c.m -= dm; c.mf -= dm * fresh;
        }
        c.P = std::max(c.P, 3000.0);
        c.T = c.P * c.V / (c.m * RGAS);
    }

    // ---- four-stroke piston and rotary -------------------------------------------
    void stepFourStroke(Cylinder& c, double dTheta, double& torque, double& knock, double& runnerFlow) {
        double sh = thetaDeg - c.s.fireDeg;
        if (sh < 0) sh += cycle;
        const double a = sh * norm;                                      // 0..720, 0 = firing TDC
        const double ph = a > 360 ? a - 720 : a;
        if (c.lastPh < -75 && ph >= -75) armCombustion(c);
        valveTicks(c, a);
        c.lastPh = ph;

        compress(c, volume(a), ph, dTheta, PATM, torque, knock);
        exhaustFlow(c, Aex * opening(a, spec.evo, spec.evc));

        c.runner.arrive(1.0);
        double Up = 0;
        const double Aiv = Ain * opening(a, spec.ivo, spec.ivc);
        if (Aiv > 1e-9) {
            const double Pp = PATM + 2 * c.runner.outB;
            const double md = valveFlow(c.P, c.T, c.V, Pp, 315, c.runner.Z, Aiv, Up);
            intakeMass(c, md);
        }
        finishRunner(c, Up, runnerFlow);
    }

    void intakeMass(Cylinder& c, double md) {
        if (md >= 0) { c.back += md * DT * (1 - c.mf / c.m); moveMass(c, md, 315, 1); }
        else {
            double burnt = std::min(c.back, -md * DT);                    // re-breathes its own exhaust first
            c.back -= burnt;
            moveMass(c, md, 315 + 250 * burnt / std::max(1e-12, -md * DT), 1 - burnt / std::max(1e-12, -md * DT));
        }
    }
    void finishRunner(Cylinder& c, double Up, double& runnerFlow) {
        const double plen = pPlenum - PATM;
        const double inF = c.runner.outB + c.runner.Z * Up;
        const double inB = plen - c.runner.outF;
        runnerFlow += (c.runner.outF - inB) * c.runner.Y;
        c.runner.send(inF, inB);
    }

    // ---- two-stroke: ports plus crankcase pumping ----------------------------------
    void stepTwoStroke(Cylinder& c, double dTheta, double& torque, double& knock, double& runnerFlow) {
        double a = thetaDeg - c.s.fireDeg;
        if (a < 0) a += 360;
        const double ph = a > 180 ? a - 360 : a;
        if (c.lastPh < -75 && ph >= -75) armCombustion(c);
        c.lastPh = ph;

        const double Vn = volume(a);
        const double Vcc = 2.5 * Vd - (Vn - Vc), VccOld = 2.5 * Vd - (c.V - Vc);
        c.Pcc *= std::pow(VccOld / Vcc, 1.35);
        compress(c, Vn, ph, dTheta, c.Pcc, torque, knock);
        exhaustFlow(c, Aex * 2.3 * opening(a, spec.evo, 360 - spec.evo));

        // transfer ports: crankcase -> cylinder
        const double At = Ain * 1.9 * opening(a, spec.ivo, 360 - spec.ivo);
        if (At > 1e-9) {
            double U;
            const double md = valveFlow(c.P, c.T, c.V, c.Pcc, 330, GAM * c.Pcc * DT / Vcc, At, U);
            intakeMass(c, md);
            c.Pcc += GAM * RGAS * 330 * md * DT / Vcc;
        }
        // reed valve: intake -> crankcase, one way only
        c.runner.arrive(1.0);
        double Up = 0;
        const double Pp = PATM + 2 * c.runner.outB;
        if (Pp > c.Pcc) {
            const double md = valveFlow(c.Pcc, 330, Vcc, Pp, 305, c.runner.Z, Ain * 1.1, Up);
            c.Pcc -= GAM * RGAS * 305 * md * DT / Vcc;
        }
        finishRunner(c, Up, runnerFlow);
    }

    // ---- intake manifold, throttle and air inlet -------------------------------------
    void stepIntake(double runnerFlow, double& in) {
        duct.arrive(1.0);
        // The duct's engine end is at the throttle, its far end is the open inlet.
        const double open = spec.diesel ? 1.0 : std::min(1.0, 0.0004 + idleAir + std::pow(thr, 1.7));
        double Ud = 0;
        const double md = valveFlow(pPlenum, 320, Vpl, PATM + boost + 2 * duct.outB, 310, duct.Z, Athr * open, Ud);
        const double Pup = md >= 0 ? pPlenum : PATM + boost + 2 * duct.outB;
        pPlenum += 1.4 * DT / Vpl * (runnerFlow * pPlenum - md / std::max(1e-3, Pup) * RGAS * 312 * Pup);
        if (omega < 5) pPlenum += (PATM - pPlenum) * DT * 3;
        pPlenum = clampd(pPlenum, 0.12 * PATM, 6 * PATM);
        throttleFlow += 0.02 * (-md - throttleFlow);

        gulp += (std::fabs(Ud) - gulp) * 0.02; gulpAv += (std::fabs(Ud) - gulpAv) * 0.0002;
        const double hiss = inNoise.lp(rng.bi()) * std::fabs(Ud) * duct.Z * 0.05 * MK.hiss;
        const double back = -ductTip.lp(duct.outF) * 0.96;
        in = duct.outF + back + hiss;
        duct.send(duct.outB + duct.Z * Ud, back);
    }

    // ---- exhaust system ----------------------------------------------------------------
    void stepExhaust(double& exL, double& exR) {
        exL = exR = 0; leakOut = 0;
        exFlow -= exFlow * DT * 6;
        for (auto& b : banks) {                                            // headers meet at the collector
            Pipe& p0 = b.pipes[0];
            double num = p0.Y * p0.outB, den = p0.Y;
            for (int h : b.heads) { num += headers[h].pipe.Y * headers[h].pipe.outF; den += headers[h].pipe.Y; }
            b.pj = (2 * num + afterfire(b)) / den;
            if (MK.leak > 0) { b.leakP = std::max(0.0, b.pj); const double q = b.leakP * (0.75 + 0.9 * b.leakN.lp(rng.bi())); leakOut += b.leakTop.lp(b.leakHp.hp(q)); }
        }
        const size_t np = banks[0].pipes.size();
        for (auto& b : banks) for (int h : b.heads) {
            Header& H = headers[h];
            H.pipe.send(H.pipe.outB + H.pipe.Z * H.U, b.pj - H.pipe.outF);
            H.Ulast = H.U;
        }
        for (auto& b : banks) b.fIn = b.pj - b.pipes[0].outB;

        for (size_t k = 0; k < np; ++k) {
            if (k + 1 < np) {
                double avg = 0;
                for (auto& b : banks) {
                    Pipe &p = b.pipes[k], &q = b.pipes[k + 1];
                    b.pj = 2 * (p.Y * p.outF + q.Y * q.outB) / (p.Y + q.Y);
                    avg += b.pj;
                }
                avg /= static_cast<double>(banks.size());
                const double mix = static_cast<int>(k) == spec.crossAfter ? spec.crossMix : 0;
                for (auto& b : banks) {
                    Pipe &p = b.pipes[k], &q = b.pipes[k + 1];
                    double pj = b.pj + mix * (avg - b.pj);
                    if (MK.drone8 > 0 && static_cast<int>(k) + 1 == can) {
                        pj -= b.sideU / (p.Y + q.Y); b.sideU += (pj - b.sideP - 0.15 * p.Z * b.sideU) * sideL * MK.drone8; b.sideP += b.sideU * sideC / MK.drone8;
                    }
                    const double nextIn = pj - q.outB;
                    p.send(b.fIn, pj - p.outF);
                    b.fIn = nextIn;
                }
            } else {
                for (auto& b : banks) {                                    // the tailpipe tip
                    Pipe& p = b.pipes[k];
                    const double back = -b.tip.lp(p.outF) * 0.88;
                    double rad = p.outF + back;
                    const double flow = std::fabs(p.outF - back), ld = std::max(clampd(exFlow / exFlowRef, 0, 1.3), 0.42 * clampd(rpm() / spec.redline, 0, 1));
                    if (MK.puls > 0) {
                        const double jet = std::max(0.0, flow - b.quiet), sharp = jet * jet / (b.jetAv + 1e-12); b.quiet += (flow - b.quiet) * (flow < b.quiet ? 0.004 : 0.00006); b.jetAv += (jet * jet - b.jetAv) * 0.0004;
                        b.burst += (std::min(sharp, 9.0) - b.burst) * (sharp > b.burst ? 0.05 : 0.012); b.puls = (1 - MK.puls) + MK.puls * (0.10 + 0.90 * b.burst);
                    } else b.puls = 1;
                    double nz = b.n1.lp(rng.bi()); nz -= b.n2.lp(nz);
                    rad += nz * (MK.puls > 0 ? flowAv(b, flow) * b.puls : flow) * 0.022 * spec.exNoise * MK.hiss;
                    { const double w = rng.bi(), k = MK.puls > 0 ? std::min(0.5, (0.030 + 0.065 * std::min(1.0, ld)) * (0.6 + 0.4 * std::min(3.0, b.puls))) : 0.04 + 0.11 * std::min(1.0, ld); b.hiss1 += k * (w - b.hiss1); { const double c = MK.thin > 0 ? 0.13 : 0.05; b.hiss2 += c * (b.hiss1 - b.hiss2); } double hs = b.hiss1 - b.hiss2; if (MK.thin > 0) { b.hiss3 += 0.13 * (hs - b.hiss3); hs = 1.5 * (hs - b.hiss3); b.hiss4 += 0.10 * (hs - b.hiss4); hs = 1.2 * (hs - b.hiss4); }
                      rad += (spec.blown == Blown::Turbo ? 1 - 0.80 * MK.turb : 1) * (MK.puls > 0 ? b.puls * b.top.lp(hs) * 1.45 : hs) * MK.noise * spec.exNoise * (0.010 + 0.085 * ld * std::sqrt(ld)) * std::max(0.2, 1 + 22 * MK.gust * (MK.calm > 0 ? 0.35 : 1) * b.gust) * (0.35 * flowAv(b, flow) + 0.65 * flow); }
                    p.send(b.fIn, back);
                    b.airC += ((0.22 + 0.78 * std::min(1.0, ld * 1.4)) - b.airC) * 0.0008; b.air.a = airA * (MK.open > 0 ? b.airC : 1); rad = b.air.lp(rad);
                    exL += rad * b.panL; exR += rad * b.panR;
                }
            }
        }
    }

    double popSpeed() const { return smooth01((rpm() / spec.redline - 0.17) / 0.12); }        // too slow, and nothing pops
    double settle() const { return MK.calm > 0 ? 1 - 0.8 * smooth01((rpm() / spec.redline - 0.25) / 0.45) : 1; }
    double flowAv(Bank& b, double f) { b.fav += (f - b.fav) * 0.0006; return b.fav; }
    // Unburnt mixture lighting up in the hot exhaust: the pops and bangs.
    double afterfire(Bank& b) {
        b.fuel -= b.fuel * DT * 1.6; b.cluster -= b.cluster * DT / 0.06; if (MK.pops8 > 0) b.popRough += 0.12 * (rng.bi() - b.popRough);
        if (b.popEnv < 0.02) {
            const double unit = Vd * 1.2;
            const double f = b.fuel / unit;
            if (spec.crackle > 0 && f > 0.15 && heat > 0.12 && rng.uni() < (MK.pops8 > 0 ? DT * std::min(f, 4.0) * 3.0 * (1 + 3 * banged) * (0.2 + std::min(1.5, spec.crackle)) * std::min(1.0, 2.0 / banks.size()) * popSpeed() : DT * std::min(f, 6.0) * (MK.pops > 0 ? 5.0 * (1 + 5 * b.cluster) : 7.0) * (0.15 + spec.crackle))) {
                banged = 1;
                if (MK.pops > 0) { { const double raw = std::min(f, 4.0) * (0.10 + 1.15 * rng.uni() * rng.uni()) * unit * 55000 / 45; b.popAmp = 1.15 * raw / (0.55 + raw); } b.cluster = 1; }
                else b.popAmp = std::min(f, 4.0) * (0.25 + rng.uni()) * unit * 55000;
                b.popEnv = b.popTail = 1; b.popRise = 0; ++pops; b.popTau = MK.pops > 0 ? 0.0007 + 0.0030 * std::min(1.0, b.popAmp) * (0.6 + 0.8 * rng.uni()) : 0.0010 + 0.0022 * rng.uni(); if (MK.pops8 > 0) b.popTau = 0.0010 + 0.0030 * rng.uni();
                b.fuel *= MK.pops > 0 ? 1 - 0.55 * std::min(1.0, b.popAmp) : 0.35;
            }
        }
        if (b.popTail <= 1e-4) return 0;
        b.popEnv  -= b.popEnv * DT / b.popTau;
        b.popTail -= b.popTail * DT / (b.popTau * 4);
        b.popRise += (1 - b.popRise) * DT / 0.00012;
        // The burning pocket swells, then shrinks again as it cools: a crack, not a thud.
        // Limited so it never exceeds a strong blowdown pulse.
        const double swell = (b.popEnv - 0.25 * b.popTail) * b.popRise;
        if (MK.pops <= 0) return clampd(b.popAmp * 1.25 * swell, -0.25, 0.60) * (1 + 0.5 * rng.bi());
        if (MK.pops8 > 0) return MK.pops * b.popAmp * 1.25 * swell * (1 + 2.2 * b.popRough);
        return MK.pops * b.popAmp * 1.25 * swell * (1 + 0.35 * b.popEnv * rng.bi());
    }

    // ---- a loose flap ---------------------------------------------------------------------
    // Gas pressure pushes the flap open, the pressure drops, the flap slaps shut, and again.
    // Nothing times it: the pitch comes from its tension, which is never steady.
    double flapSound() {
        const double n = clampd(rpm() / spec.redline, 0, 1);
        tank += DT * (thr > 0.05 ? (0.25 - tank) / 3.0 : (1 - tank) / 1.2);               // a long one runs out of pressure
        if (leak > 0) leak -= DT; else if (thr < 0.05 && rng.uni() < DT * 0.35) leak = 0.05 + 0.15 * rng.uni();
        const double gas = holdRpm ? 0.35 + 0.65 * thr : thr;   // a held engine never closes the gas, so idle must still open the flap
        const double to = std::sqrt(gas) * (1.3 + 1.7 * tank) * (spark ? 1 : 0.3) + (leak > 0 ? 1.25 : 0);
        push += (to - push) * DT / (to > push ? 0.02 : 0.25);

        const double tune = (50 + 45 * n) * (0.45 + 0.35 * std::min(push, 3.0)) * std::exp(30 * sway.lp(rng.bi()));      // Hz
        const double w = 2 * PI * tune, open = 0.1 * std::tanh(25 * std::max(0.0, flapX)), flow = open * std::sqrt(gut);
        gut = std::max(0.0, gut + DT * (90 * (push - gut) - 3500 * flow));
        const bool shut = flapX < 0;
        flapV += DT * (w * w * (gut - grip - flapX * (shut ? 4 : 1)) - w * (shut ? 1.6 : 0.25) * flapV);
        flapX += DT * flapV;
        if (!shut && flapX < 0) grip = 1 + 0.22 * rng.uni() * (rng.uni() < 0.12 * (1.6 - tank) ? 2 : 1);                  // sticks a little differently each time

        const double jet = flow * (1 + 0.10 * wet.lp(rng.bi()));                           // the air is turbulent
        const double y = soft.lp((jet - flowWas) * SR / 2000); flowWas = jet;
        return y + 0.7 * cheeks.run(y);
    }

    // ---- crankshaft, clutch, gearbox, car -----------------------------------------------
    double ratio(int g) const {
        if (g <= 0) return 0;
        if (!spec.customRatios.empty() && g <= static_cast<int>(spec.customRatios.size()))
            return gTop * spec.customRatios[g - 1] / spec.customRatios.back();
        if (spec.gears == 1) return gTop;
        double u = static_cast<double>(spec.gears - g) / (spec.gears - 1);
        return gTop * std::pow(spec.spread, std::pow(u, 1.12));
    }
    void stepCrank(double gasTorque) {
        const double n = omega * 60 / (2 * PI) / spec.redline;
        const double vol = spec.litres * 1e-3 * (spec.kind == Kind::Rotary ? 2 : 1);
        const double fmep = (0.55 + 0.45 * n + 0.75 * n * n) * 1e5 * spec.friction;
        const double strokes = spec.kind == Kind::TwoStroke ? 2 * PI : 4 * PI;
        double T = gasTorque;
        double drag = fmep * vol / strokes;
        if (spec.blown == Blown::Roots) drag += 0.10 * boost * vol / strokes * 4;
        T -= omega > 0.5 ? drag : drag * omega * 2;

        if (starter > 0) {
            const double cranking = 27.0;                                   // rad/s, about 260 rpm
            T += std::max(0.0, cranking * 1.25 - omega) * peakTorque * 0.09;
        }
        const double cyc = std::max(5.0, omega / (4 * PI));
        tMean += (T - tMean) * DT * cyc * 1.5;
        wobW += (T - tMean) / spec.inertia * DT; wobW -= wobW * DT * cyc * 3; wobW = clampd(wobW, -0.06 * omega, 0.06 * omega);
        torqueLP += (T - torqueLP) * DT * 14;
        showT += (T - showT) * DT * 5;

        double load = 0;
        if (spec.propeller) {
            const double wr = spec.redline * 0.97 * 2 * PI / 60;
            load = peakTorque * 0.92 * (omega / wr) * (omega / wr);
        } else {
            load = clutchTorque();
            stepCar(load * ratio(gear) * 0.94);
        }
        if (!holdRpm) omega = std::max(0.0, omega + (T - load) / spec.inertia * DT);
    }

    // The clutch is a friction plate in series with a springy driveline. It locks once both
    // sides turn together, and slips when asked for more torque than it is clamped for.
    double clutchTorque() {
        if (gear == 0) { twist = shaftT = 0; locked = false; return 0; }
        const double idleW = spec.idle * 2 * PI / 60, redW = spec.redline * 2 * PI / 60;
        const double wg = wheel * ratio(gear), d = omega - wg;
        double engage = bite * (1 - smooth01(clutchPedal * 1.15));
        if (locked && !shifting && (wg < idleW * 0.90 || (pedal < 0.03 && wg < idleW * 1.12))) locked = false;
        if (!locked) {                                                    // pulling away: hold the revs up and let it slip
            const double lift = std::pow(pedal, 1.3);
            const double bitePoint = idleW * 1.42 * (1 - lift) + (idleW + 0.34 * (redW - idleW)) * lift;
            engage *= launchHold ? 0 : smooth01((omega - 0.82 * bitePoint) / (0.55 * bitePoint));
            if (std::fabs(d) < 0.012 * redW && wg > idleW * 1.15 && bite > 0.9 && clutchPedal < 0.1) locked = true;
        }
        const double cap = peakTorque * 2.3 * engage * std::sqrt(engage);
        if (cap < 1e-6) { twist = shaftT = 0; return 0; }
        const double wn = 2 * PI * (3.6 + 0.9 * gear), K = spec.inertia * wn * wn, C = 2 * 0.24 * spec.inertia * wn;
        twist += d * DT;
        double Ts = K * twist + C * d;
        if (std::fabs(Ts) > cap) { Ts = Ts > 0 ? cap : -cap; twist = (Ts - C * d) / K; }
        shaftT = Ts;
        return Ts;
    }

    // Driven wheels and car are separate, joined by tyre grip, so the wheels can spin or lock.
    void stepCar(double drive) {
        const double m = spec.mass, mw = m * 0.05;
        slip = (wheel - vel) / std::max(1.5, std::max(wheel, vel));
        tyreF = m * 9.81 * spec.grip * std::sin(1.5 * std::atan(8.5 * slip));
        const double stop = brake * std::min(9.0, spec.grip * 10.5) * m;
        const double top = spec.vmax / 3.6, dragK = peakTorque * 0.85 * gTop / (top * top);
        const double before = vel;
        wheel += DT / mw * (drive - tyreF - 0.35 * stop * clampd(wheel * 8, 0, 1));
        vel   += DT / m * (tyreF - 0.65 * stop * clampd(vel * 8, 0, 1) - 0.12 * m * clampd(vel * 4, 0, 1) - dragK * vel * vel);
        if (wheel < 0) wheel = 0;
        if (vel < 0) vel = 0;
        accel += ((vel - before) / DT - accel) * DT * 12;                  // smoothed for the g-meter
    }

    // ---- valve train, block, starter, gears -----------------------------------------------
    void valveTicks(Cylinder& c, double a) {
        const double prev = c.lastPh < 0 ? c.lastPh + 720 : c.lastPh;
        if (spec.kind != Kind::FourStroke) return;
        const double n = 0.25 + rpm() / spec.redline;
        if (prev < spec.ivc && a >= spec.ivc) tick += n * n * (0.7 + 0.5 * rng.uni());
        if (prev < spec.evc && a >= spec.evc && prev > 90) tick += n * n * (0.5 + 0.5 * rng.uni());
    }
    void stepMechanical(double knock, double& mech) {
        const double k = knockHp.hp(knock) * 2.2e-4;
        clunk -= clunk * DT * 420;
        const double ex = k + tickLp.lp(tick * (0.6 + rng.bi())) * 2.0 + clunk * (0.7 + 0.6 * rng.bi());
        tick -= tick * DT * 2600;
        double y = res[0].run(ex) * 1.2 + res[1].run(ex) + res[2].run(ex) * 0.8;
        mech = mechLp.lp(y) * gMech * spec.mechLevel;
        if (muteExtras) return;

        if (!spec.flap) { if (!crank8.ready) crank8.init(spec); mech += 1.8 * crank8.run(starter > 0, omega, thetaDeg); }
        if (spec.dryClutch > 0) mech += clutchRattle();
        if (spec.gearWhine > 0 && gear > 0 && !spec.propeller) {            // straight-cut gears
            phGear += wheel * gTop * (1.6 + 0.12 * gear) * 7.0 * DT;
            if (phGear > 2 * PI) phGear -= 2 * PI * std::floor(phGear / (2 * PI));
            const double l = 0.3 + clampd(std::fabs(shaftT) / peakTorque, 0, 1);
            mech += (std::sin(phGear) + 0.4 * std::sin(2 * phGear)) * spec.gearWhine * l * 0.05 * clampd(vel / 25, 0, 1);
        }
    }
    // From Firing Order 1.4.0, by rftek. Loose plates clink in their basket until torque presses them against it.
    // Above idle they are flung outwards and go quiet. The page sets the revs itself, so the gas stands in for the torque.
    double clutchRattle() {
        const double idleW = spec.idle * 2 * PI / 60, loose = shifter.gear > 0 ? 1 - clampd(4 * want, 0, 1) : 1;
        const double slow = 1 - smooth01((omega / idleW - 1.3) / 2.7);
        if (plates.uni() < DT * omega * 0.9 * (1 + 0.8 * std::cos(thetaDeg * PI / 180))) clink += 0.2 + 0.8 * plates.uni();
        clink -= clink * DT * 6000;
        const double y = basket[0].run(clink) + 0.7 * basket[1].run(clink) + 0.4 * basket[2].run(clink);
        return y * spec.dryClutch * loose * slow * 0.55 * gMech;
    }
    double roadSound() {
        if (muteExtras || spec.propeller) return 0;
        const double n = rng.bi(), sp = vel / 40;
        double y = roadLp.lp(n) * 3.0 * std::min(1.5, sp) + windHp.hp(windLp.lp(n)) * 0.95 * sp * sp;
        // Tyres past their grip: scrub plus a wavering squeal.
        const double over = clampd((std::fabs(slip) - 0.16) * 4, 0, 1) * clampd(std::fabs(wheel - vel) / 2.0, 0, 1);
        sqEnv += (over - sqEnv) * DT * (over > sqEnv ? 25 : 12);
        if (sqEnv > 0.002) y += sqEnv * ((sq1.run(n) * 17.0 + sq2.run(n) * 9.0) * spec.squeal + scrubLp.lp(n) * 1.3);
        return y;
    }

    // ---- turbo, blow-off valve, supercharger, propeller ----------------------------------------
    double surP = 0, surF = 0, surTurb = 0, surRev = 0, surLoud = 0, tractLp = 0; int surges = 0; bool surBack = false; Delay tract; OnePole surLp, surLp4, surThump, surLp2; double surSoft = 0; double tractLen = 0; Rng srng;
    static double compressorMap(double x) { const double z = x / 0.25 - 1; return 0.30 + 0.18 * (1 + 1.5 * z - 0.5 * z * z * z); }
    double surgeSound() {
        if (tractLen == 0) { srng.s ^= 0x5bd1e995u * (2 * MK.seed + 1); tract.init(1200); }
        tractLen = clampd(250 / MK.pitch, 60, 1100);
        const double N = std::max(turbo, 0.03), W = (MK.fv == 6 ? 114 : 128) * MK.rate, B = 1.9;
        surTurb += 0.004 * (srng.bi() - surTurb);                                     // the blades never stall twice the same way
        const double open = 0.035 + 1.15 * thrLP * clampd(rpm() / spec.redline * 1.6, 0.25, 1);
        const double out = open * std::sqrt(std::max(surP, 0.0));
        const double was = surF;
        surF += W * B * (N * N * (compressorMap(clampd(surF / N, -0.8, 1.4)) + 0.9 * surTurb) - surP) * DT;
        surP = std::max(0.0, surP + W / B * (surF - out) * DT);
        const double jerk = (surF - was) / DT / W, rev = std::max(0.0, -surF) / 0.25;
        if (!surBack && surF < -0.03 * N) { surBack = true; if (N > 0.25) ++surges; } else if (surBack && surF > 0.05 * N) surBack = false;
        if (MK.fv == 4) {                                                             // round 4: heard through a pipe
            surRev += (rev - surRev) * DT * 900;
            if ((++sgN & 15) == 0) { const double f = MK.pitch * (260 + 1150 * surRev); sg1.bandpass(f, 1.7, SR); sg2.bandpass(std::min(14000.0, f * 2.4), 1.2, SR); }
            const double w = srng.bi(), rush = std::pow(surRev, 1.1) * (sg1.run(w) * 5.0 + sg2.run(w) * (0.4 + 1.2 * surRev));
            const double arrive = tract.read(tractLen); tractLp += 0.17 * (arrive - tractLp); tract.write(0.55 * jerk + rush - 0.80 * tractLp);
            if (surLp4.a == 1) surLp4.set(3000); return MK.flut * 5.2 * surLp4.lp(0.80 * arrive + 0.30 * rush);
        }
        if (MK.fv == 5) {                                                             // round 5: heard from outside
            surRev += (rev - surRev) * DT * (rev > surRev ? 420 : 130);
            const double in = clampd(surF / std::max(N, 0.05), 0, 0.8) * clampd(1 - thrLP * 2.5, 0, 1);
            if ((++sgN & 15) == 0) { const double f = MK.pitch * (1150 + 2100 * std::min(1.2, surRev)); sg1.bandpass(f, 0.75, SR); sg2.bandpass(std::min(15000.0, f * 2.1), 0.8, SR); }
            const double w = srng.bi(), puff = std::pow(surRev, 0.85) + 0.10 * in * N;
            surThump.a = surThump.a == 1 ? lpCoef(150) : surThump.a; const double thump = surThump.lp(jerk) * 0.16;
            return MK.flut * 1.8 * (puff * (sg1.run(w) * 7.5 + sg2.run(w) * 3.4) + thump);
        }
        surRev += (rev - surRev) * DT * 300; const double push = std::pow(surRev, 0.85) + 0.05 * N;
        surSoft += (push - surSoft) * DT * (push > surSoft ? 62 : 58);
        if ((++sgN & 15) == 0) { const double f = MK.pitch * (560 + 420 * std::min(1.2, surSoft)); sg1.bandpass(f, 0.62, SR); sg2.bandpass(std::min(9000.0, f * 3.1), 0.55, SR); }
        const double w = srng.bi(), shut = clampd(1.15 - thrLP * 2.5, 0, 1);
        if (surLp.a == 1) { surLp.set(2300); surLp2.set(3000); }
        return MK.flut * 2.7 * shut * surSoft * (0.35 + 0.65 * N) * surLp2.lp(surLp.lp(sg1.run(w) * 11.5 + sg2.run(w) * 3.0));
    }
    // the flutters before the surge simulation: 0 = the simulator's own, 1 and 2 = rounds 1 and 2
    double oldFlutter(double nz) {
        if (MK.fv == 0) {
            const double t = 0.95 - bovT; bovPhase += (27 - 15 * t) * DT; bovPhase -= std::floor(bovPhase);
            const double chop = std::exp(-bovPhase * 5.5) * (1 - std::exp(-bovPhase * 60));
            return nz * bovAmp * chop * std::exp(-t * 2.6) * 1.5 + std::sin(2 * PI * phTurbo * 0.5) * chop * bovAmp * std::exp(-t * 3) * 0.10;
        }
        const double t = bovLen - bovT, u = t / bovLen;
        if (MK.fv == 1) {
            bovPhase += (21 - 11 * t) * chopJ * DT; if (bovPhase >= 1) { bovPhase -= 1; ++chopK; chopJ = 0.85 + 0.3 * rng.uni(); }
            const double hit = std::exp(-bovPhase * 6.0) * (1 - std::exp(-bovPhase * 90));
            if ((++sgN & 15) == 0) { const double f = std::max(200.0, 1500 - 90 * chopK) * (0.55 + 0.45 * std::exp(-bovPhase * 5)); sg1.bandpass(f, 3.0, SR); sg2.bandpass(f * 2.1, 2.5, SR); }
            const double w = rng.bi();
            surge = MK.flut * bovAmp * std::exp(-t * 2.2) * hit * ((sg1.run(w) * 9 + sg2.run(w) * 4) + 0.9 * std::sin(2 * PI * 190 * bovPhase / (21 - 11 * t)) * std::exp(-bovPhase * 4));
            return 0;
        }
        const double hz = MK.rate * (24 - 11 * u);
        bovPhase += hz * chopJ * DT; if (bovPhase >= 1) { bovPhase -= 1; ++chopK; chopJ = 0.88 + 0.24 * rng.uni(); chopA = 0.75 + 0.5 * rng.uni(); }
        const double sec = bovPhase / hz, hit = (1 - std::exp(-sec * 1500)) * std::exp(-sec * 48);
        if ((++sgN & 15) == 0) { const double f = MK.pitch * (1250 - 420 * u) * (0.6 + 0.55 * std::exp(-sec * 45)); sg1.bandpass(f, 1.8, SR); sg2.bandpass(std::min(12000.0, f * 2.7), 1.3, SR); }
        const double w = rng.bi();
        surge = MK.flut * std::pow(bovAmp, 0.7) * std::pow(std::max(0.0, 1 - u), 0.8) * chopA * hit * ((sg1.run(w) * 9 + sg2.run(w) * 4.5) * 3.2 + 1.5 * std::sin(2 * PI * 170 * MK.pitch * sec) * std::exp(-sec * 30));
        return 0;
    }
    double blowerSound() {
        surge = 0; if (muteExtras || spec.blown == Blown::None) return 0;
        wob += 0.0006 * (rng.bi() - wob);
        double y = 0, y8 = 0; const bool own = spec.blown == Blown::Turbo ? MK.whistle8 > 0 : MK.blower8 > 0;
        if (own) y8 = blow8.run(spec, rpm() / spec.redline, omega, thr, turbo, boost, clampd(exFlow / exFlowRef, 0, 1.2), banks[0].pj, clampd(gulp / (gulpAv + 1e-9), 0, 2.5));
        else if (!blow8.ready) blow8.init(spec);
        if (own && spec.blown == Blown::Roots) return y8;
        if (spec.blown == Blown::Turbo) {
            const double rps = (250 + 2150 * turbo) / std::sqrt(spec.spool);      // turbo shaft speed
            const double sway = spec.bov == Valve::Flutter && MK.fv >= 4 && thrLP < 0.5 ? clampd(surF / std::max(turbo, 0.05) - 0.3, -0.6, 0.6) : 0; phTurbo += rps * (1 + 0.05 * wob - 0.05 * sway) * DT; phTurbo -= std::floor(phTurbo);
            dive += (thrLP - dive) * DT * 14; phBlade += rps * 3.35 * (0.72 + 0.28 * dive) * (1 + 0.02 * wob) * DT; phBlade -= std::floor(phBlade);
            const double lvl = std::pow(turbo, 1.6) * (0.35 + 0.65 * thr) * (1 + 1.1 * sway);
            y += (std::sin(2 * PI * phTurbo) * 0.55 + 0.30 * std::sin(4 * PI * phTurbo)) * lvl * 0.075 * spec.whistle;
            y += MK.tone * std::sin(2 * PI * phBlade) * turbo * turbo * turbo * dive * 0.10 * spec.whistle;
            y += whLp.lp(rng.bi()) * MK.hiss * lvl * turbo * 0.045 * spec.whistle;            // compressor rush
            if ((sgN2++ & 31) == 0) sp1.bandpass(700 + 2600 * turbo, 1.0, SR);
            y += MK.rush * sp1.run(rng.bi()) * (0.9 * turbo * thr + 1.1 * std::min(1.0, spoolUp) * turbo) * 1.3;
            if (own) y = y8;
            if (valve8()) surge = (spec.bov == Valve::Flutter ? 2.1 * MK.flut : 2.9 * MK.breath) * blow8.valve();
            else if (spec.bov == Valve::Flutter && MK.fv >= 4) surge = surgeSound();
            else if (bovT > 0) {
                bovT -= DT;
                double nz = bovLp.lp(rng.bi()); nz = bovHp.hp(nz);
                if (spec.bov == Valve::BlowOff && MK.bv == 0) { const double t = 0.55 - bovT; y += nz * bovAmp * std::exp(-t * 8.5) * (1 - std::exp(-t * 220)) * 0.95; }
                else if (spec.bov == Valve::Flutter) y += oldFlutter(nz);
                else if (spec.bov == Valve::BlowOff) {
                    const double t = std::max(0.0, bovLen - bovT), u = clampd(t / bovLen, 0, 1);
                    if ((++sgN & 15) == 0) { const double f = MK.bpitch * (3300 - 1900 * u); br1.bandpass(f, 1.1, SR); br2.bandpass(std::min(14000.0, f * 2.2), 1.0, SR); }
                    const double w = rng.bi(), body = (1 - std::exp(-t * 260)) * std::pow(1 - u, 1.6);
                    bovGate += ((MK.bv == 6 && thrLP > 0.2 && thrLP > lastThr + 0.03 ? 0.0 : bovGate) - bovGate) * DT * 45; surge = bovGate * MK.breath * std::pow(bovAmp, 0.7) * body * (br1.run(w) * 7.5 + br2.run(w) * 3.2) * (1 + 0.25 * std::sin(2 * PI * 31 * t) * u);
                }
            }
        } else {
            // Meshing rotors: pitch locked to the crank, loudness follows boost.
            phBlower += omega / (2 * PI) * 2.15 * 6 * (1 + 0.004 * wob) * DT; phBlower -= std::floor(phBlower);
            const double p = 2 * PI * phBlower;
            const double lvl = (MK.blowLift > 0 ? 0.42 + 0.58 * (blowLP += (boost / (spec.boostBar * 1e5) - blowLP) * DT / 0.12) : 0.10 + 0.9 * boost / (spec.boostBar * 1e5)) * clampd(rpm() / spec.redline * 1.5, 0, 1);
            if (MK.rich > 0) {
                for (int h = 0; h < 7; ++h) { hw[h] += 0.0004 * (rng.bi() - hw[h]); static const double amp[7] = {1, 0.62, 0.5, 0.26, 0.22, 0.12, 0.09};
                    y += std::sin((h + 1) * p + h * 0.9 + 9 * hw[h]) * amp[h] * (1 + 14 * hw[h]); }
                y *= 1 + 0.22 * std::sin(p / 6) + 0.12 * std::sin(p / 3 + 1);             // the lobes are not identical
            } else y += std::sin(p) + 0.55 * std::sin(2 * p + 0.7) + 0.32 * std::sin(3 * p + 1.9) + 0.15 * std::sin(4 * p);
            const double tug = clampd(gulp / (gulpAv + 1e-9), 0, 2.5);
            if (MK.soft > 0) y *= 0.45 + 0.55 * std::min(2.2, tug);
            y = (y + MK.blowNoise * (MK.soft > 0 ? tug : 1) * whLp.lp(rng.bi()) * lvl) * lvl * 0.13 * spec.whistle;
        }
        return y;
    }
    double propSound() {
        if (muteExtras) return 0;
        const double n = rpm() / spec.redline;
        phProp += omega / (2 * PI) * spec.propGear * spec.propBlades * DT;
        if (phProp >= 1) { phProp -= std::floor(phProp); wob = 0.18 * rng.bi(); }
        const double w = 0.11 - 0.05 * clampd(n, 0, 1);                              // sharper near sonic tips
        const double x = (phProp - 0.5) / w, bump = -x * std::exp(-0.5 * x * x);
        const double swish = propHp.hp(propLp.lp(rng.bi())) * (0.35 + 1.4 * std::exp(-0.5 * x * x));
        return (bump * (1 + wob) + swish * 1.6) * std::pow(clampd(n, 0, 1.1), 2.1) * spec.propLevel * 1.3;
    }
};

// =============================================================================
//  5. THE ENGINES       (add your own at the end of the list)
// =============================================================================

// Evenly or unevenly spaced firing: angles in crank degrees, one bank index per cylinder.
static std::vector<CylSpec> layout(const std::vector<double>& deg, const std::vector<int>& bank,
                                   const std::vector<double>& headerLen) {
    std::vector<CylSpec> v;
    for (size_t i = 0; i < deg.size(); ++i)
        v.push_back({deg[i], bank[i % bank.size()], headerLen[i % headerLen.size()], -1});
    return v;
}
static std::vector<double> even(int n, double cycle = 720) {
    std::vector<double> d;
    for (int i = 0; i < n; ++i) d.push_back(i * cycle / n);
    return d;
}

static std::vector<EngineSpec> makeEngines() {
    std::vector<EngineSpec> list;
    auto add = [&](const std::string& name, const std::string& blurb, const std::function<void(EngineSpec&)>& f) {
        EngineSpec s; s.name = name; s.blurb = blurb; f(s); list.push_back(s);
    };

    add("Muscle V8", "6.2 L cross-plane, X-pipe, street mufflers", [](EngineSpec& s) {
        // Firing order 1-8-4-3-6-5-7-2: each bank fires unevenly, and that is the burble.
        s.cyl = layout(even(8), {0, 1, 1, 0, 1, 0, 0, 1}, {0.62, 0.78, 0.55, 0.85, 0.70, 0.60, 0.90, 0.66});
        s.litres = 6.2; s.boreStroke = 1.12; s.idle = 680; s.redline = 6600; s.inertia = 0.38;
        s.evo = 118; s.evc = 384; s.ivo = 338; s.ivc = 598; s.burnVar = 0.05;
        s.headerDia = 0.046;
        s.exhaust = {{1.3, 0.070, 8000, 0.97}, {0.9, 0.068, 7000, 0.97}, {0.50, 0.150, 2600, 0.93}, {0.75, 0.066, 7000, 0.97}};
        s.crossAfter = 0; s.crossMix = 0.45; s.crackle = 0.35; s.steep = 0.9;
        s.mass = 1700; s.vmax = 285; s.gears = 6; s.inLevel = 0.30;
        s.grip = 0.80;
    });

    add("Supercharged V8", "6.6 L drag car, open headers, Roots blower", [](EngineSpec& s) {
        s.cyl = layout(even(8), {0, 1, 1, 0, 1, 0, 0, 1}, {0.75, 0.80, 0.70, 0.85, 0.78, 0.72, 0.88, 0.76});
        s.litres = 6.6; s.boreStroke = 1.15; s.compression = 8.8; s.idle = 950; s.redline = 7200; s.inertia = 0.42;
        s.evo = 108; s.evc = 392; s.ivo = 328; s.ivc = 604; s.burnVar = 0.09;
        s.headerDia = 0.052;
        s.exhaust = {{0.45, 0.089, 12000, 0.99}, {0.35, 0.089, 12000, 0.99}};
        s.steep = 1.25; s.exNoise = 1.3; s.crackle = 0.55;
        s.blown = Blown::Roots; s.boostBar = 0.8; s.inLevel = 0.5; s.whistle = 1.3;
        s.mass = 1450; s.vmax = 300; s.gears = 4; s.spread = 2.9; s.shiftTime = 0.16;
        s.grip = 1.30;                             // drag slicks
    });

    add("Flat-plane V8", "4.5 L exotic, 9000 rpm scream", [](EngineSpec& s) {
        s.cyl = layout(even(8), {0, 1}, {0.620, 0.624, 0.628, 0.618, 0.622, 0.630, 0.625, 0.619});
        s.litres = 4.5; s.boreStroke = 1.16; s.compression = 12.3; s.idle = 950; s.redline = 9000; s.inertia = 0.17;
        s.breath = 1.2; s.evo = 122; s.evc = 380; s.ivo = 340; s.ivc = 600;
        s.headerDia = 0.044;
        s.exhaust = {{0.85, 0.064, 11000, 0.98}, {0.30, 0.115, 5500, 0.95}, {0.45, 0.058, 11000, 0.98}};
        s.crossAfter = 0; s.crossMix = 0.25; s.steep = 1.15; s.crackle = 0.45;
        s.runnerLen = 0.24; s.inLevel = 0.42; s.mass = 1450; s.vmax = 325; s.gears = 7; s.shiftTime = 0.08;
        s.grip = 0.95; s.pedalTime = 0.16;
    });

    add("Exotic V10", "5.2 L, even-firing, two five-cylinder banks", [](EngineSpec& s) {
        s.cyl = layout(even(10), {0, 1}, {0.600, 0.606, 0.612, 0.597, 0.609, 0.603, 0.598, 0.614, 0.607, 0.601});
        s.litres = 5.2; s.boreStroke = 0.91; s.compression = 12.5; s.idle = 900; s.redline = 8700; s.inertia = 0.19;
        s.breath = 1.2; s.evo = 122; s.evc = 380; s.ivo = 342; s.ivc = 600;
        s.headerDia = 0.042;
        s.exhaust = {{1.0, 0.066, 10000, 0.98}, {0.35, 0.125, 4500, 0.94}, {0.5, 0.060, 10000, 0.98}};
        s.crossAfter = 0; s.crossMix = 0.35; s.steep = 1.1; s.crackle = 0.6;
        s.inLevel = 0.42; s.mass = 1500; s.vmax = 325; s.gears = 7; s.shiftTime = 0.08;
        s.grip = 1.15; s.pedalTime = 0.16;           // all-wheel drive
    });

    add("Grand Tourer V12", "6.5 L, silky, six cylinders per side", [](EngineSpec& s) {
        s.cyl = layout(even(12), {0, 1}, {0.575, 0.580, 0.586, 0.572, 0.588, 0.581, 0.577, 0.585, 0.583, 0.574, 0.590, 0.579});
        s.litres = 6.5; s.boreStroke = 1.2; s.compression = 12; s.idle = 850; s.redline = 8500; s.inertia = 0.24;
        s.breath = 1.15; s.evo = 124; s.evc = 378; s.ivo = 344; s.ivc = 596;
        s.headerDia = 0.042;
        s.exhaust = {{1.1, 0.066, 10000, 0.98}, {0.40, 0.130, 4500, 0.94}, {0.55, 0.060, 10000, 0.98}};
        s.crossAfter = 0; s.crossMix = 0.2; s.steep = 1.1; s.crackle = 0.4;
        s.inLevel = 0.45; s.mass = 1600; s.vmax = 340; s.gears = 7; s.shiftTime = 0.10;
        s.grip = 0.95; s.pedalTime = 0.17;
    });

    add("Grand Prix V10", "3.0 L race engine, 18,500 rpm", [](EngineSpec& s) {
        s.cyl = layout(even(10), {0, 1}, {0.420, 0.421, 0.422, 0.419, 0.420, 0.422, 0.421, 0.419, 0.422, 0.420});
        s.litres = 3.0; s.boreStroke = 2.3; s.compression = 13; s.rodRatio = 2.6; s.idle = 4200; s.redline = 18500; s.inertia = 0.036;
        s.breath = 1.35; s.evo = 112; s.evc = 396; s.ivo = 324; s.ivc = 612; s.burnVar = 0.05; s.burnDur = 60; s.friction = 1.7;
        s.headerDia = 0.050;
        s.exhaust = {{0.22, 0.074, 18000, 0.99}, {0.18, 0.078, 18000, 0.99}};
        s.steep = 1.4; s.exNoise = 0.8; s.crackle = 0.5; s.runnerLen = 0.13; s.plenum = 9; s.ductLen = 0.25;
        s.inLevel = 0.40; s.mechLevel = 0.14; s.gearWhine = 0.9; s.mass = 620; s.vmax = 350; s.gears = 7; s.spread = 3.1; s.shiftTime = 0.045;
        s.block = {{1400, 2900, 5200}};
        s.grip = 1.60; s.pedalTime = 0.12;
    });

    add("Air-cooled Flat-six", "3.6 L sports car, raspy, fan and valve clatter", [](EngineSpec& s) {
        s.cyl = layout(even(6), {0, 1}, {0.40, 0.44, 0.52, 0.42, 0.47, 0.50});
        s.litres = 3.6; s.boreStroke = 1.31; s.compression = 11.3; s.idle = 850; s.redline = 7600; s.inertia = 0.15;
        s.evo = 122; s.evc = 380; s.ivo = 342; s.ivc = 596; s.burnVar = 0.045;
        s.headerDia = 0.044;
        s.exhaust = {{0.55, 0.060, 9000, 0.97}, {0.32, 0.130, 3600, 0.93}, {0.35, 0.062, 9000, 0.97}};
        s.crossAfter = 1; s.crossMix = 0.6; s.steep = 1.1; s.crackle = 0.4;
        s.inLevel = 0.45; s.mechLevel = 0.30; s.mass = 1370; s.vmax = 300; s.gears = 6; s.shiftTime = 0.18;
        s.block = {{1100, 2400, 4300}};
        s.grip = 1.00;                             // engine over the driven wheels
    });

    add("Turbo Straight-six", "3.0 L big single turbo, blow-off valve", [](EngineSpec& s) {
        s.cyl = layout(even(6), {0}, {0.45, 0.42, 0.50, 0.44, 0.52, 0.47});
        s.litres = 3.0; s.boreStroke = 1.0; s.compression = 8.8; s.idle = 820; s.redline = 7800; s.inertia = 0.2;
        s.headerDia = 0.044;
        s.exhaust = {{0.18, 0.055, 3500, 0.82}, {1.8, 0.089, 7000, 0.97}, {0.45, 0.170, 3000, 0.94}, {0.55, 0.089, 8000, 0.97}};
        s.steep = 1.0; s.crackle = 0.7; s.exNoise = 1.2;
        s.blown = Blown::Turbo; s.boostBar = 1.4; s.spool = 1.35; s.bov = Valve::BlowOff; s.whistle = 1.2;
        s.inLevel = 0.40; s.mass = 1550; s.vmax = 300; s.gears = 6;
        s.grip = 0.85;
    });

    add("Rally Five-cylinder", "2.2 L turbo, offbeat warble, flutter, bangs", [](EngineSpec& s) {
        s.cyl = layout(even(5), {0}, {0.40, 0.52, 0.46, 0.58, 0.43});
        s.litres = 2.2; s.boreStroke = 0.94; s.compression = 8.0; s.idle = 1050; s.redline = 8000; s.inertia = 0.11;
        s.evo = 116; s.evc = 386; s.ivo = 334; s.ivc = 600; s.burnVar = 0.07;
        s.headerDia = 0.044;
        s.exhaust = {{0.16, 0.055, 5000, 0.86}, {1.7, 0.080, 10000, 0.98}, {0.5, 0.076, 10000, 0.98}};
        s.steep = 1.25; s.crackle = 1.0; s.exNoise = 1.2;
        s.blown = Blown::Turbo; s.boostBar = 1.5; s.spool = 1.2; s.bov = Valve::Flutter; s.whistle = 1.2;
        s.inLevel = 0.45; s.gearWhine = 0.7; s.mass = 1150; s.vmax = 220; s.gears = 6; s.spread = 3.6; s.shiftTime = 0.12;
        s.grip = 0.95; s.squeal = 0.2; s.pedalTime = 0.14;
    });

    add("Hot Hatch Four", "2.0 L naturally aspirated, 8400 rpm", [](EngineSpec& s) {
        s.cyl = layout(even(4), {0}, {0.60, 0.64, 0.62, 0.66});
        s.litres = 2.0; s.boreStroke = 1.0; s.compression = 11.5; s.idle = 850; s.redline = 8400; s.inertia = 0.105;
        s.breath = 1.15; s.evo = 124; s.evc = 378; s.ivo = 344; s.ivc = 598;
        s.headerDia = 0.042;
        s.exhaust = {{1.9, 0.060, 8000, 0.97}, {0.45, 0.150, 3000, 0.93}, {0.40, 0.056, 8000, 0.97}};
        s.steep = 1.0; s.crackle = 0.3; s.inLevel = 0.60; s.mass = 1250; s.vmax = 235; s.gears = 6;
        s.grip = 0.65;                             // front-wheel drive
    });

    add("Boxer Four Turbo", "2.5 L, unequal headers, that off-beat rumble", [](EngineSpec& s) {
        // One side's pulses travel almost a metre further before they reach the collector.
        s.cyl = layout(even(4), {0}, {0.50, 0.58, 1.35, 1.48});
        s.litres = 2.5; s.boreStroke = 1.26; s.compression = 8.4; s.idle = 780; s.redline = 6900; s.inertia = 0.165;
        s.burnVar = 0.06; s.headerDia = 0.044;
        s.exhaust = {{0.22, 0.055, 3500, 0.88}, {1.9, 0.076, 6500, 0.97}, {0.45, 0.165, 2600, 0.94}, {0.45, 0.076, 7000, 0.97}};
        s.steep = 0.9; s.crackle = 0.6;
        s.blown = Blown::Turbo; s.boostBar = 1.0; s.spool = 0.9; s.bov = Valve::BlowOff;
        s.inLevel = 0.32; s.mass = 1450; s.vmax = 250; s.gears = 6;
        s.grip = 1.05;                             // all-wheel drive
    });

    add("Twin-rotor Rotary", "1.3 L peripheral port, brapping idle", [](EngineSpec& s) {
        s.kind = Kind::Rotary;
        // Two rotors, three faces each. All faces of a rotor share one exhaust port.
        for (int r = 0; r < 2; ++r) for (int f = 0; f < 3; ++f)
            s.cyl.push_back({r * 180.0 + f * 360.0, 0, r ? 0.62 : 0.56, r});
        std::sort(s.cyl.begin(), s.cyl.end(), [](const CylSpec& a, const CylSpec& b) { return a.header < b.header; });
        s.litres = 1.3; s.compression = 9.4; s.idle = 1150; s.redline = 9200; s.inertia = 0.082; s.breath = 1.1;
        s.evo = 112; s.evc = 380; s.ivo = 338; s.ivc = 592; s.burnVar = 0.08; s.burnDur = 66;
        s.headerDia = 0.050;
        s.exhaust = {{1.7, 0.070, 11000, 0.98}, {0.35, 0.120, 6000, 0.95}, {0.35, 0.070, 11000, 0.98}};
        s.steep = 1.4; s.crackle = 0.8; s.exNoise = 1.2; s.inLevel = 0.45; s.mechLevel = 0.08;
        s.mass = 1200; s.vmax = 260; s.gears = 5; s.spread = 3.6;
        s.grip = 0.85; s.pedalTime = 0.16;
    });

    add("Cruiser V-twin", "1.8 L, 45 degree, uneven potato-potato beat", [](EngineSpec& s) {
        // A shared crankpin gives firing gaps of 315 and 405 degrees.
        s.cyl = layout({0, 315}, {0, 0}, {0.45, 0.62});
        s.litres = 1.8; s.boreStroke = 0.9; s.compression = 9.6; s.idle = 780; s.redline = 5600; s.inertia = 0.18;
        s.evo = 116; s.evc = 388; s.ivo = 332; s.ivc = 604; s.burnVar = 0.09;
        s.headerDia = 0.046;
        s.exhaust = {{0.50, 0.050, 12000, 0.98}, {0.45, 0.070, 9000, 0.96}, {0.08, 0.054, 12000, 0.99}};
        s.steep = 1.4; s.exNoise = 1.5; s.crackle = 0.35; s.inLevel = 0.35; s.mechLevel = 0.22;
        s.runnerLen = 0.16; s.plenum = 0.7; s.mass = 400; s.vmax = 185; s.gears = 6; s.spread = 3.3;
        s.block = {{700, 1500, 3100}};
        s.grip = 0.85; s.squeal = 0.7;
    });

    add("Superbike Four", "1.0 L, 14,000 rpm, race can", [](EngineSpec& s) {
        s.cyl = layout(even(4), {0}, {0.480, 0.484, 0.478, 0.486});
        s.litres = 1.0; s.boreStroke = 1.55; s.compression = 13; s.rodRatio = 2.0; s.idle = 1300; s.redline = 14000; s.inertia = 0.023;
        s.breath = 1.3; s.evo = 118; s.evc = 386; s.ivo = 334; s.ivc = 606; s.friction = 1.4;
        s.headerDia = 0.036;
        s.exhaust = {{0.70, 0.052, 13000, 0.98}, {0.30, 0.085, 6500, 0.95}, {0.08, 0.052, 13000, 0.99}};
        s.steep = 1.25; s.crackle = 0.6; s.runnerLen = 0.15; s.plenum = 2.2; s.ductLen = 0.3;
        s.inLevel = 0.55; s.mass = 270; s.vmax = 299; s.gears = 6; s.spread = 2.6; s.shiftTime = 0.055;
        s.block = {{1300, 2700, 4800}};
        s.grip = 1.00; s.squeal = 0.7; s.pedalTime = 0.13;
    });

    add("Two-stroke Dirt Bike", "200 cc single with an expansion chamber", [](EngineSpec& s) {
        s.kind = Kind::TwoStroke;
        s.cyl = layout({0}, {0}, {0.18});
        s.litres = 0.20; s.friction = 1.5; s.boreStroke = 0.92; s.compression = 8.5; s.idle = 1700; s.redline = 9200; s.inertia = 0.011;
        s.breath = 1.6; s.evo = 86; s.ivo = 116; s.burnVar = 0.10; s.burnDur = 46;
        s.headerDia = 0.040;
        // header, diffuser, belly, baffle cone, stinger, silencer
        s.exhaust = {{0.20, 0.052, 12000, 0.99}, {0.16, 0.078, 12000, 0.99}, {0.22, 0.110, 12000, 0.99},
                     {0.10, 0.060, 12000, 0.99}, {0.22, 0.026, 12000, 0.98}, {0.24, 0.036, 6500, 0.95}};
        s.steep = 1.2; s.crackle = 0.25; s.runnerLen = 0.12; s.plenum = 0.6; s.ductLen = 0.25;
        s.inLevel = 0.40; s.mechLevel = 0.20; s.mass = 180; s.vmax = 125; s.gears = 5; s.spread = 2.7; s.shiftTime = 0.09;
        s.block = {{1300, 2800, 5000}};
        s.grip = 0.60; s.squeal = 0; s.pedalTime = 0.12;
    });

    add("Semi-truck Diesel", "13 L turbo six, clatter and whistle", [](EngineSpec& s) {
        s.diesel = true;
        s.cyl = layout(even(6), {0}, {0.40, 0.45, 0.50, 0.42, 0.48, 0.52});
        s.litres = 13; s.boreStroke = 0.81; s.compression = 16.5; s.idle = 600; s.redline = 2150; s.inertia = 3.4;
        s.evo = 126; s.evc = 372; s.ivo = 348; s.ivc = 580; s.burnVar = 0.05; s.friction = 1.3;
        s.headerDia = 0.055;
        s.exhaust = {{0.25, 0.080, 2600, 0.85}, {2.2, 0.127, 5000, 0.97}, {0.9, 0.260, 2200, 0.93}, {1.6, 0.127, 5000, 0.97}};
        s.steep = 0.8; s.blown = Blown::Turbo; s.boostBar = 1.9; s.spool = 1.9; s.whistle = 1.8; s.plenum = 12;
        s.inLevel = 0.30; s.mechLevel = 0.62; s.mass = 17000; s.vmax = 105; s.gears = 9; s.spread = 7.5; s.shiftTime = 0.45;
        s.block = {{620, 1450, 2700}};
        s.grip = 0.35; s.pedalTime = 0.30;
    });

    add("Radial Aircraft", "30 L nine-cylinder and a big propeller", [](EngineSpec& s) {
        // Fires every second cylinder around the circle: 1-3-5-7-9-2-4-6-8.
        s.cyl = layout(even(9), {0}, {0.35, 0.48, 0.62, 0.75, 0.90, 0.42, 0.55, 0.70, 0.82});
        s.litres = 30; s.boreStroke = 0.89; s.compression = 6.7; s.idle = 520; s.redline = 2400; s.inertia = 11;
        s.evo = 112; s.evc = 390; s.ivo = 338; s.ivc = 600; s.burnVar = 0.13;
        s.headerDia = 0.072;
        s.exhaust = {{0.60, 0.120, 9000, 0.98}, {0.40, 0.120, 9000, 0.98}};
        s.steep = 1.1; s.crackle = 0.3; s.exNoise = 0.7; s.airHz = 3200; s.plenum = 14; s.runnerLen = 0.6;
        s.inLevel = 0.2; s.mechLevel = 0.22; s.propeller = true; s.propGear = 0.5625; s.propBlades = 3; s.propLevel = 0.75;
        s.block = {{520, 1200, 2400}};
        s.pedalTime = 0.9;                            // a big lever, moved with care
    });

    add("Fighter-plane V12", "27 L supercharged, twelve open stub exhausts", [](EngineSpec& s) {
        // Every cylinder exhales through its own short stack: twelve separate "banks".
        s.cyl = layout(even(12), {0, 11, 4, 7, 2, 9, 5, 6, 1, 10, 3, 8}, {0.16});
        s.litres = 27; s.boreStroke = 0.9; s.compression = 6.0; s.idle = 600; s.redline = 3000; s.inertia = 8;
        s.evo = 114; s.evc = 384; s.ivo = 340; s.ivc = 598; s.burnVar = 0.10;
        s.headerDia = 0.062;
        s.exhaust = {{0.16, 0.066, 14000, 0.99}};
        s.steep = 1.3; s.crackle = 0.35; s.exNoise = 0.35; s.airHz = 1600; s.plenum = 14; s.runnerLen = 0.4;
        s.blown = Blown::Roots; s.rotor = 2; s.boostBar = 0.6; s.whistle = 0.35;
        s.inLevel = 0.25; s.mechLevel = 0.20; s.propeller = true; s.propGear = 0.477; s.propBlades = 4; s.propLevel = 0.5;
        s.block = {{600, 1300, 2600}};
        s.pedalTime = 0.8;
    });

    add("Fart Engine", "100 cc natural gas single, one loose valve, no muffler", [](EngineSpec& s) {
        s.kind = Kind::TwoStroke;
        s.cyl = layout({0}, {0}, {0.05});
        s.litres = 0.10; s.compression = 7; s.idle = 1500; s.redline = 8000; s.inertia = 0.006; s.friction = 1.5;
        s.breath = 1.6; s.evo = 86; s.ivo = 116; s.burnVar = 0.25; s.burnDur = 60; s.flap = true;
        s.headerDia = 0.040;
        s.exhaust = {{0.10, 0.034, 2600, 0.90}, {0.05, 0.045, 2600, 0.90}};
        s.crackle = 0.4;
        s.runnerLen = 0.12; s.plenum = 0.6; s.ductLen = 0.25; s.inLevel = 0; s.mechLevel = 0;
        s.mass = 80; s.vmax = 40; s.gears = 3; s.spread = 3.4; s.shiftTime = 0.15; s.grip = 0.70; s.squeal = 0; s.pedalTime = 0.10;
    });

    add("1.9 TDI", "1.9 L pump-injector diesel, clatter and early boost", [](EngineSpec& s) {
        s.diesel = true;
        s.cyl = layout(even(4), {0}, {0.24, 0.20, 0.21, 0.25});    // fires 1-3-4-2 into a short log manifold
        s.litres = 1.9; s.boreStroke = 0.83; s.compression = 19; s.idle = 900; s.redline = 4700; s.inertia = 0.15;
        s.breath = 0.85; s.evo = 128; s.evc = 372; s.ivo = 348; s.ivc = 578; s.burnVar = 0.05;
        s.headerDia = 0.036;
        s.exhaust = {{0.15, 0.045, 2800, 0.84}, {1.9, 0.055, 5500, 0.97}, {0.50, 0.160, 2400, 0.93}, {0.60, 0.054, 6000, 0.97}};
        s.steep = 0.8; s.blown = Blown::Turbo; s.boostBar = 1.2; s.spool = 0.75; s.whistle = 1.4;
        s.inLevel = 0.32; s.mechLevel = 0.50;
        s.mass = 1350; s.vmax = 255; s.gears = 6; s.spread = 5.6; s.shiftTime = 0.25;    // long gears: tops out near 200 km/h
        s.block = {{800, 1750, 3300}};
        s.grip = 0.65;                             // front-wheel drive
    });

    add("Big-block V8", "7.4 L", [](EngineSpec& s) {
        s.cyl = layout(even(8), {0, 1, 1, 0, 1, 0, 0, 1}, {0.80, 1.02, 0.72, 1.10, 0.90, 0.78, 1.16, 0.86});
        s.litres = 7.4; s.boreStroke = 1.06; s.compression = 9.8; s.idle = 620; s.redline = 5400; s.inertia = 0.48;
        s.evo = 112; s.evc = 392; s.ivo = 330; s.ivc = 606; s.burnVar = 0.08;
        s.headerDia = 0.052;
        s.exhaust = {{1.7, 0.076, 7000, 0.97}, {1.0, 0.076, 6000, 0.97}, {0.55, 0.130, 3200, 0.95}, {0.9, 0.076, 6000, 0.97}};
        s.crossAfter = 0; s.crossMix = 0.12; s.crackle = 0.45; s.steep = 1.0; s.mass = 1800; s.vmax = 230; s.gears = 4; s.inLevel = 0.30;
    });

    add("440 Big-block", "7.2 L", [](EngineSpec& s) {
        s.cyl = layout(even(8), {0, 1, 1, 0, 1, 0, 0, 1}, {0.80, 1.02, 0.72, 1.10, 0.90, 0.78, 1.16, 0.86});
        s.litres = 7.2; s.boreStroke = 1.15; s.compression = 9.8; s.idle = 650; s.redline = 5400; s.inertia = 0.48;
        s.evo = 110; s.evc = 394; s.ivo = 328; s.ivc = 608; s.burnVar = 0.09; s.headerDia = 0.050;
        s.exhaust = {{1.6, 0.068, 8000, 0.97}, {1.0, 0.066, 7000, 0.97}, {0.50, 0.115, 4200, 0.95}, {0.9, 0.064, 8000, 0.97}};
        s.crossAfter = 0; s.crossMix = 0.10; s.crackle = 0.35; s.steep = 1.15; s.exNoise = 1.2; s.mass = 1800; s.vmax = 230; s.gears = 4; s.inLevel = 0.40;
    });
    add("Supercharged HEMI", "6.2 L", [](EngineSpec& s) {
        s.cyl = layout(even(8), {0, 1, 1, 0, 1, 0, 0, 1}, {0.70, 0.84, 0.64, 0.92, 0.76, 0.68, 0.96, 0.74});
        s.litres = 6.2; s.boreStroke = 1.14; s.compression = 9.5; s.idle = 750; s.redline = 6500; s.inertia = 0.36;
        s.evo = 112; s.evc = 388; s.ivo = 334; s.ivc = 602; s.burnVar = 0.07; s.headerDia = 0.050;
        s.exhaust = {{1.5, 0.074, 9000, 0.98}, {0.9, 0.072, 9000, 0.98}, {0.40, 0.120, 5000, 0.95}, {0.7, 0.072, 9000, 0.98}};
        s.crossAfter = 0; s.crossMix = 0.35; s.crackle = 0.45; s.steep = 1.2; s.exNoise = 1.25; s.blown = Blown::Roots; s.rotor = 1; s.boostBar = 1.0; s.inLevel = 0.45; s.whistle = 1.1;
        s.mass = 1900; s.vmax = 320; s.gears = 6;
    });

    return list;
}

// =============================================================================
//  6. MICROPHONES, SPACE AND MASTERING
// =============================================================================

enum class Mic { Outside = 0, EngineBay = 1, Cabin = 2, Exhaust = 3 };     // Exhaust: Outside with intake and mechanical turned far down
static const char* micName(int m) { return m == 0 ? "Outside" : (m == 1 ? "Engine bay" : "Cabin"); }

class Studio {
public:
    std::atomic<int> mic{0};
    std::atomic<double> volume{0.8};
    double exEnergy = 0, nearEnergy = 0;         // what each part put into the Outside and Exhaust mix, for the tests

    Studio() {
        const double len[4] = {0.0297, 0.0371, 0.0411, 0.0437};
        for (int i = 0; i < 4; ++i) { fdn[i].init(len[i] * RATE); fl[i] = len[i] * RATE; fdLp[i].set(2600, RATE); }
        ground[0].init(400); ground[1].init(400);
        for (int c = 0; c < 2; ++c) {
            grow[c].bandpass(135, 0.7, RATE); growHi[c].bandpass(210, 0.8, RATE); dcOut[c].set(30, RATE); boom[c].bandpass(95, 0.9, RATE); wall[c].lowpass(620, 0.6, RATE); exLp[c].lowpass(1500, 0.6, RATE);
        }
        for (int c = 0; c < 3; ++c) { dustLp[c].set(1000, RATE); dustLow[c].bandpass(130, 0.6, RATE); }
        far[0].set(2600, RATE); far[1].set(2600, RATE); inLp.lowpass(1500, 0.6, RATE); meLp.lowpass(1400, 0.6, RATE);
        // half-band low-pass that takes the 96 kHz simulation down to 48 kHz
        double sum = 0;
        for (int i = 0; i < TAPS; ++i) {
            double x = i - (TAPS - 1) / 2.0;
            double h = x == 0 ? 0.46 : std::sin(PI * 0.46 * x) / (PI * x);
            h *= 0.42 - 0.5 * std::cos(2 * PI * i / (TAPS - 1)) + 0.08 * std::cos(4 * PI * i / (TAPS - 1));
            fir[i] = h; sum += h;
        }
        for (double& h : fir) h /= sum;
    }

    void render(Engine& e, float* out, int frames, double fade0 = 1, double fade1 = 1) {
        const int chosen = mic.load(), m = chosen == 3 ? 0 : chosen;
        const double vol = volume.load();
        for (int n = 0; n < frames; ++n) {
            for (int k = 0; k < 2; ++k) {
                double a, b, c, d; e.step(a, b, c, d);
                hist[0][pos] = a; hist[1][pos] = b; hist[2][pos] = c; hist[3][pos] = d; hist[4][pos] = e.road;
                pos = (pos + 1) % TAPS;
            }
            double s[5] = {0, 0, 0, 0, 0}; if (e.spec.blown == Blown::Turbo && tb[0].a == 1) for (auto& q : tb) q.set(2300, RATE);
            for (int i = 0; i < TAPS; ++i) {
                int j = pos + i; if (j >= TAPS) j -= TAPS;
                for (int q = 0; q < 5; ++q) s[q] += fir[i] * hist[q][j];
            }
            if (e.spec.blown == Blown::Turbo) for (int c = 0; c < 2; ++c) { const double y = tb[c + 2].lp(tb[c].lp(s[c])); s[c] += MK.turb * (y - s[c]); }
            if (MK.dust > 0) for (int c = 0; c < 3; ++c) { const double hum = dustLow[c].run(s[c]); s[c] += MK.dust * (dustLp[c].lp(s[c]) + 0.9 * hum - s[c]); }
            if (MK.gamepop > 0) { popHist += (e.gamePop - popHist) * 0.8; const double keep = 1 - 0.55 * std::min(1.0, MK.gamepop); for (int c = 0; c < 3; ++c) s[c] *= keep; s[0] += MK.gamepop * 1.0 * popHist; s[1] += MK.gamepop * 1.0 * popHist; }
            double L, R, wet; const double big = clampd((e.spec.litres / 8 - 0.55) / 0.4, 0, 1) * (e.spec.cyl.size() == 8 ? 1 : 0);
            if (m == 0) {
                nearShare += 0.0005 * ((chosen == 3 ? 0.15 : 1.0) - nearShare);      // ramped: switching does not click
                const double near = nearShare * (0.55 * s[2] + 0.8 * s[3]) + 0.35 * MK.mech * s[3];
                { for (int c = 0; c < 2; ++c) { const double lo = grow[c].run(s[c]), t2 = std::tanh(lo * 1.6); if (MK.clean > 0) {
                        growEnv[c] += (lo * lo - growEnv[c]) * 0.0004; const double ref = std::sqrt(growEnv[c]) + 1e-3, u = lo / ref, n = e.rpm() / e.spec.redline;
                        const double sh = std::tanh(0.55 * u), dirt = 1 - 0.85 * smooth01((n - 0.35) / 0.35);
                        MK.drv = 0.55; s[c] += MK.grow * big * (1.15 * lo + 0.75 * dirt * ref * growHi[c].run(sh * sh * 1.5 + sh));
                    } else { MK.drv += 0.0005 * (std::fabs(lo * 1.6) - MK.drv); s[c] += MK.grow * big * (1.3 * lo + 0.9 * growHi[c].run(t2 * t2 * 1.5 + t2)); } } }
                L = s[0] + near + 0.6 * s[4] + 0.42 * e.surgeLevel * e.surge + e.boxOut + 0.55 * (1 - nearShare) * MK.whine * e.whine * (e.spec.blown == Blown::Roots ? MK.blowGain : 1.0); R = s[1] + near + 0.6 * s[4] + 0.42 * e.surgeLevel * e.surge + e.boxOut + 0.55 * (1 - nearShare) * MK.whine * e.whine * (e.spec.blown == Blown::Roots ? MK.blowGain : 1.0); wet = 0.16;
                exEnergy += s[0] * s[0] + s[1] * s[1]; nearEnergy += 2 * near * near;
            }
            else if (m == 1) { double x = 1.5 * s[2] + 2.6 * s[3] + 0.3 * s[4]; L = 0.45 * exLp[0].run(s[0]) + x; R = 0.45 * exLp[1].run(s[1]) + x; wet = 0.10; }
            else {
                double x = 1.2 * inLp.run(s[2]) + 1.2 * meLp.run(s[3]) + 0.10 * s[2] + 0.8 * s[4];
                L = wall[0].run(s[0]) * 0.85 + 0.05 * s[0] + x; R = wall[1].run(s[1]) * 0.85 + 0.05 * s[1] + x;
                L += 0.9 * boom[0].run(L); R += 0.9 * boom[1].run(R); wet = 0.05;
            }
            // reflection off the ground, then a small diffuse space
            ground[0].write(L); ground[1].write(R);
            if (m == 0) { L += 0.30 * ground[0].read(173); R += 0.30 * ground[1].read(191); }
            if (MK.dist > 0) { L += MK.dist * (far[0].lp(L) - L); R += MK.dist * (far[1].lp(R) - R); wet += 0.10 * MK.dist; }
            double f[4], sum = 0;
            for (int i = 0; i < 4; ++i) { f[i] = fdLp[i].lp(fdn[i].read(fl[i])) * 0.80; sum += f[i]; }
            for (int i = 0; i < 4; ++i) fdn[i].write((i & 1 ? R : L) * 0.5 + f[i] - 0.5 * sum);
            L += wet * (f[0] + f[2] - f[3]) * 1.4; R += wet * (f[1] + f[3] - f[2]) * 1.4;
            L = dcOut[0].hp(L); R = dcOut[1].hp(R);

            // A recorder's level control: idle stays audible, full throttle does not clip.
            const double pk = 0.5 * (L * L + R * R);
            env += (pk > env ? 0.0009 : 0.00010) * (pk - env);
            const double lvl = std::sqrt(env) + 1e-4;
            const double g = std::pow(lvl / 0.9, -MK.agc) * 0.24;
            gain += 0.002 * (std::min(g, 1.6) - gain);
            const double fade = fade0 + (fade1 - fade0) * n / frames;
            L *= gain * vol * fade * 1.15; R *= gain * vol * fade * 1.15;
            out[2 * n]     = static_cast<float>(limit(L));
            out[2 * n + 1] = static_cast<float>(limit(R));
        }
    }

public:
    static constexpr int TAPS = 47;
    double fir[TAPS]{}, hist[5][TAPS]{};
    int pos = 0;
    Delay fdn[4], ground[2];
    double fl[4]{};
    OnePole fdLp[4], dcOut[2];
    OnePole far[2], tb[4], dustLp[3]; Biquad dustLow[3]; double popHist = 0; double growEnv[2]{}; Biquad grow[2], growHi[2], boom[2], wall[2], exLp[2], inLp, meLp;
    double env = 0.0, gain = 0.3, nearShare = 1;
    static double limit(double x) {                                           // clean to 0.6, then rounds off
        const double a = std::fabs(x);
        if (a <= 0.6) return x;
        const double y = 0.6 + 0.38 * std::tanh((a - 0.6) / 0.38);
        return x < 0 ? -y : y;
    }
};
