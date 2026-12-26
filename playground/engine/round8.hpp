// Round 8: ideas from other people's versions of Firing Order. Included by play.hpp after ShiftBox.
// Turbo and supercharger tables, valve and whistle: "Manifold" fork. Starter: upstream Firing Order.
// Driveline slack: deoviron3d fork. All MIT, see LICENSE-FiringOrder.txt.

struct Turn {                                                  // the sound of one turn of a wheel, as a table
    static constexpr int N = 4096; std::vector<float> at = std::vector<float>(N + 1, 0.0f);
    void add(int order, double much, double phase) { for (int i = 0; i <= N; ++i) at[i] += static_cast<float>(much * std::sin(2 * PI * std::fmod(static_cast<double>(order) * i / N, 1.0) + phase)); }
    double operator()(double u) const { const double x = u * N; const int i = std::max(0, std::min(N - 1, static_cast<int>(x))); return at[i] + (at[i + 1] - at[i]) * (x - i); }
};

struct Sweep {                                                 // a band of noise whose middle can move without a click
    double lo = 0, band = 0;
    double run(double x, double hz, double damp) { const double f = 2 * std::sin(PI * std::min(hz, SR / 7) / SR); lo += f * band; band += f * (x - lo - damp * band) + 1e-24; return band * damp; }
};

struct RotorKind { double ratio; int pockets; std::array<double, 9> tone; double uneven; int teeth; double mesh; std::array<double, 3> pair; };
static const RotorKind& rotorKind(int kind) {
    static const RotorKind lobes{2.06, 6, {{1, .50, .32, .20, .06, 0, 0, 0, 0}}, .14, 30, .07, {{.45, .12, .20}}};
    static const RotorKind screw{2.36, 5, {{1, .30, .75, .65, .30, .28, .12, .09, .08}}, .12, 35, .06, {{0, 0, 0}}};
    return kind == 1 ? screw : lobes;
}

struct Blower8 {
    Turn sing, saw, song; Sweep hiss, plume; OnePole jetHp; Pipe snout; Rng r;
    double jetLp = 0, ph[2]{}, phR = 0, gust = 0, drift = 0, wob = 0, tipMach = 1, topSpin = 2000, dia = 0.06, shaft = 0, laden = 0, steady = 0, load = 0, shut = 1;
    double left = 0, life = 1, age = 0, amp = 0, big = 1, phase = 0, puff = 0; bool deep = false, ready = false; int wheels = 1;

    void init(const EngineSpec& s) {
        ready = true; r.s ^= 0x2545f491u * (MK.seed + 11); wheels = s.blown == Blown::Turbo && s.turbos > 1 ? 2 : 1;
        const int blades = s.blown == Blown::Turbo ? 6 : 12;
        sing.add(1, 1, 0); sing.add(2, .30, 1.1); sing.add(3, .12, 2.3); sing.add(blades, .55, .4); sing.add(blades - 1, .10, 1.9); sing.add(blades + 1, .10, .7); sing.add(blades - 2, .16, 2.6); sing.add(2 * blades, .12, 1.3);
        // Blade tips near the speed of sound each drag a shock along, no two alike: the note breaks up into a buzz.
        for (int k = 1; k <= 2 * blades; ++k) saw.add(k, (k == 1 ? .9 : .20 + .45 * r.uni()) / std::pow(k, .35), 6.28 * r.uni());
        const RotorKind& q = rotorKind(s.rotor);
        for (int k = 0; k < 9; ++k) if (q.tone[k] > 0) { const int order = q.pockets * (k + 1); song.add(order, q.tone[k], 6.28 * r.uni());
            for (int j = 1; j <= q.pockets / 2; ++j) for (int side : {-j, j}) song.add(order + side, q.tone[k] * q.uneven * (.6 + .8 * r.uni()) / j, 6.28 * r.uni()); }
        for (int k = 0; k < 3; ++k) if (q.pair[k] > 0) song.add(q.pockets * (k + 1) + q.pockets / 2, q.pair[k], 6.28 * r.uni());
        song.add(q.teeth, q.mesh, 0); song.add(q.teeth - 1, .25 * q.mesh, 1); song.add(q.teeth + 1, .25 * q.mesh, 2); song.add(2 * q.teeth, .3 * q.mesh, .5);
        // The wheel is as wide as the engine's power needs, and its rim as fast as its boost needs.
        const double hp = 9 * s.litres * (s.kind == Kind::Rotary ? 2 : 1) * (1 + s.boostBar) * s.redline / 1000 * (s.diesel ? 1.5 : 1);
        dia = clampd(.051 * std::sqrt(hp / 220 / wheels) * s.wheelSize, .025, .20);
        const double rim = std::sqrt(2 * 1005 * 298 * .5 * (std::pow(1 + std::max(.15, s.boostBar), .2857) - 1) / (.72 * .65));
        tipMach = rim / 346; topSpin = rim / (PI * dia); snout.init(0.55, 0.004, 345, 1.19, 4500, 0.9, 0); jetHp.set(900);
    }

    void follow(double turbo, double flow) {                   // the wheel keeps spinning long after the boost is gone
        shaft = std::max(turbo, shaft - shaft * std::max(shaft, .25) * DT / (2.4 * dia / .051)); const double full = std::min(1.2, flow); laden += (full - laden) * DT / (full > laden ? .15 : 2.5);
    }

    void open(double strength, double gust8, bool flutters) {
        deep = flutters; big = clampd(gust8, .5, 4); amp = strength; phase = age = 0; life = left = (deep ? 1.6 * MK.len : 1.25 * MK.blen) * std::sqrt(big) * (.55 + .45 * strength);
    }
    double vent() const {
        if (left <= 0) return 0;
        const double full = (deep ? .30 * MK.len : .22 * MK.blen) * std::sqrt(big), slow = deep ? MK.len : MK.blen;
        const double hunts = deep ? 1 - (.65 + .22 * smooth01(age / .35)) * (.5 - .5 * std::cos(2 * PI * phase)) : 1;
        return amp * hunts * std::exp((-.6 * age - (deep ? 1.6 : 2.5) * std::max(0.0, age - full)) / std::max(.2, slow)) * (1 - std::exp(-age * 300)) * std::min(1.0, left / .15);
    }
    double valve() {                                           // air tearing out through a gap a few millimetres wide
        if (left <= 0) return 0;
        left -= DT; age += DT; const double n = r.bi(), tune = deep ? MK.pitch : MK.bpitch;
        if (deep) { phase += std::max(5.0, 17 - 4 * age) * MK.rate * DT; phase -= std::floor(phase); }
        const double p = vent(), first = std::exp(-age * 16);
        jetLp += clampd((.30 + .30 * p) * tune, .05, .9) * (n - jetLp);
        return (jetHp.hp(jetLp) * (.35 + .45 * first) + 1.5 * plume.run(n, (1300 + 3300 * p) * tune, .45)) * p * std::pow(big, .6);
    }

    double whistle(double spin, double top, double flow, double thr, double extra, double push, double rushes) {
        const double shocks = smooth01((tipMach * spin - 1.2) / .3), lvl = std::pow(std::max(0.0, spin), 1.2) * (.7 + .3 * thr) * (.6 + .4 * std::min(1.0, 1.3 * flow)) / std::sqrt(double(wheels));
        double y = 0; drift += .00002 * (r.bi() - drift);
        for (int k = 0; k < wheels; ++k) {
            ph[k] += spin * top * (1 + (.0015 + .8 * drift) * k + .05 * wob * (1 - k) + push) * DT; ph[k] -= std::floor(ph[k]);
            y += (sing(ph[k]) * (1 - shocks) + saw(ph[k]) * shocks) * lvl * (1 + (k ? -2.5 : 2.5) * gust);
        }
        return y * MK.tone8 + hiss.run(r.bi(), 500 + 2.6 * spin * top, .6) * std::pow(std::max(0.0, spin), 1.8) * (.4 + .6 * thr) * (.5 + .8 * flow + 1.2 * extra) * rushes;
    }

    double run(const EngineSpec& s, double revs, double omega, double thr, double turbo, double boost, double flow, double pulse, double tug) {
        if (!ready) init(s);
        wob += .0006 * (r.bi() - wob); gust += .0012 * (r.bi() - gust); double y;
        if (s.blown == Blown::Turbo) {
            follow(turbo, flow); steady += (pulse - steady) * DT * 20;
            y = whistle(shaft * (.72 + .28 * laden), topSpin, flow, thr, std::max(0.0, turbo - flow), clampd((pulse - steady) / 3e4, -1, 1) * .004, .55 * MK.hiss8) * .15;
        } else if (s.rotor == 2) {                             // a turbo's wheel, but driven by the crank
            y = whistle(revs, topSpin, revs * thr, thr, 0, 0, .55 * MK.hiss8) * .15;
        } else {
            // The whine is tied to the crank and follows the boost; lift, and the bypass lets the air run in a circle instead.
            phR += omega / (2 * PI) * rotorKind(s.rotor).ratio * (1 + .004 * wob) * DT; phR -= std::floor(phR);
            const double now = boost / std::max(.2e5, s.boostBar * 1e5); load += (now - load) * DT / .10;
            y = song(phR) * MK.whine8 * (.20 + .80 * std::pow(clampd(load, 0, 3), .8)) * std::pow(clampd(revs, 0, 1.2), .8) * (1 + 1.2 * gust) * (MK.soft > 0 ? .45 + .55 * std::min(2.2, tug) : 1) * .29;
            y += hiss.run(r.bi(), 900 + 2600 * revs, .9) * (.5 * load * revs + 2.2 * (1 - shut) * shut * revs) * .20 * MK.hiss8;
        }
        // It leaves through the pipe to the air filter, which favours some notes: the whine changes colour as it climbs.
        snout.arrive(1.0); const double back = -.45 * snout.outF; snout.send(y + .45 * snout.outB, back);
        return s.whistle * (.75 * y + .50 * snout.outF);
    }
};

// The motor that turns the engine over: its pinion grinds on the flywheel teeth and strains into every compression.
struct StarterMotor {
    Biquad cog[3]; OnePole low; Rng r; bool ready = false; double turn = 1, lug = .6, teeth = 130, tone = .4, grind = 0, pullAvg = 8, tooth = 0, thud = 0, ph = 0;
    void init(const EngineSpec& s) {
        ready = true; r.s ^= 0x6c8e9cf5u * (MK.seed + 5); const double each = s.litres / static_cast<double>(s.cyl.size());
        if (s.diesel && s.litres > 6) { turn = .72; lug = .3; } else if (s.mass < 450) turn = 1.2;
        turn *= clampd(1 - .022 * (s.compression - 10) - .25 * (each - .55), .6, 1.15); teeth = clampd(110 + 9.5 * s.litres, 110, 176); tone = clampd(2.4 / (each * s.compression), .2, .9);
        const double p = clampd(std::pow(3 / s.litres, .30) * std::sqrt(s.block[0] / 850), .60, 1.75);
        cog[0].bandpass(620 * p, .9, SR); cog[1].bandpass(1350 * p, .8, SR); cog[2].bandpass(2800 * p, .8, SR); low.set(2200 * p);
    }
    double run(bool on, double omega, double thetaDeg) {
        if (on && grind < 1e-3) { thud = 1; pullAvg = 45 * turn; }
        grind += ((on ? 1 : 0) - grind) * DT * (on ? 40 : 25); if (grind < 1e-3) return 0;
        const double pull = std::max(0.0, 33.75 * turn - omega); pullAvg += (pull - pullAvg) * DT * 5;
        const double strain = clampd(1 - lug + lug * pull / (pullAvg + .3), .3, 1.6) * (1 + .22 * std::cos(thetaDeg * PI / 180));
        ph += omega * teeth / (2 * PI) * DT; if (ph >= 1) { ph -= 1; tooth = .45 + .8 * r.uni(); } tooth -= tooth * DT * 1100; thud -= thud * DT * 45;
        const double x = low.lp((tooth * (tone + r.bi()) + .55 * r.bi()) * strain + .15 * thud * r.bi());
        return grind * (cog[0].run(x) + cog[1].run(x) * .9 + cog[2].run(x) * .7);
    }
};

// Slack between engine and wheels: when the pull changes direction the gears cross it and hit the other side, twice.
struct Slack {
    struct Hit { double at = -1, force = 0; }; Hit hits[4]; int next = 0; Mode m[6]; Rng r; bool ready = false;
    void hit(double force) {
        if (!ready) { ready = true; static const double F[6] = {52, 86, 138, 214, 365, 690}, T[6] = {.16, .13, .10, .07, .05, .03}, G[6] = {1, 1, .8, .7, .45, .3}; r.s ^= 0x51ed270bu * (MK.seed + 7); for (int i = 0; i < 6; ++i) m[i].set(F[i] * (1 + .06 * r.bi()), T[i], G[i]); }
        hits[next] = {1e-6, force}; hits[(next + 1) % 4] = {.014 + .014 * r.uni(), force * (.35 + .3 * r.uni())}; next = (next + 2) % 4;
    }
    double run() {
        double x = 0, y = 0; if (!ready) return 0;
        for (auto& h : hits) { if (h.at <= -1) continue; h.at -= DT; if (h.at > 0) continue; const double u = -h.at / .0035; if (u >= 1) { h.at = -1; continue; } x += h.force * (1 - std::cos(2 * PI * u)) * DT / .0035; }
        for (auto& q : m) y += q.run(x); return y;
    }
};
