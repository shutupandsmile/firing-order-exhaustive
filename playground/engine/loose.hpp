// Round 9: what bangs and rattles on a car that is falling apart. Only the sounds; shitbox.hpp decides when they happen.
struct LooseBits {
    enum Part { MOUNT, PIPE, WHEEL, JUNK, STONE = JUNK + 5, PARTS };
    struct Hit { double at = -1, len = 0, force = 0; int part = 0; };
    static constexpr int NH = 64;
    Hit hits[NH]; int next = 0; Mode m[PARTS][5]; Rng r; bool ready = false;
    double roll = 0, rough = 0, stones = 0, splash = 0, now = 0, lp1 = 0, lp2 = 0, sp = 0, spEnv = 0, wander = 0;

    void init() {
        ready = true; r.s ^= 0x85ebca6bu * (MK.seed + 17);
        static const double F[PARTS][5] = {{58, 97, 171, 310, 540}, {143, 287, 512, 890, 1430}, {44, 71, 118, 205, 340},
            {420, 760, 1180, 1900, 2700}, {980, 1530, 2240, 3300, 4600}, {165, 290, 455, 820, 1300}, {610, 1390, 2100, 3700, 5200}, {260, 540, 900, 1650, 2400}, {1700, 2600, 3500, 4700, 6100}};
        static const double T[PARTS] = {.12, .15, .13, .06, .11, .09, .05, .07, .012};
        for (int p = 0; p < PARTS; ++p) for (int i = 0; i < 5; ++i) m[p][i].set(F[p][i] * (1 + .05 * r.bi()), T[p] * (1 - .16 * i), 1 - .15 * i);
    }
    void hit(int part, double force, double after = 0) {
        static const double L[PARTS] = {.0050, .0016, .0070, .0007, .0004, .0016, .0004, .0009, .0002};
        if (!ready) init(); hits[next] = {after + 1e-6, L[part] * (.8 + .4 * r.uni()), force, part}; next = (next + 1) % NH;
    }
    double run() {
        if (!ready) return 0;
        double x[PARTS]{}, y = 0;
        for (auto& h : hits) { if (h.at <= -1) continue; h.at -= DT; if (h.at > 0) continue; const double u = -h.at / h.len; if (u >= 1) { h.at = -1; continue; } x[h.part] += h.force * (1 - std::cos(2 * PI * u)) * DT / h.len; }
        static const double G[PARTS] = {2.6, 1.0, 3.2, .42, .30, .55, .30, .42, .30};
        for (int p = 0; p < PARTS; ++p) for (auto& q : m[p]) y += G[p] * q.run(x[p]);
        // tyres: a dull rumble that follows the ground, not a hiss
        now += (roll - now) * DT * 12; if (now > 1e-4 || spEnv > 1e-4) {
            const double n = r.bi(); wander += .0004 * (r.bi() - wander); lp1 += (.008 + .020 * rough) * (n - lp1); lp2 += (.012 + .030 * rough) * (lp1 - lp2); y += lp2 * now * (5.5 - 3.0 * rough) * (1 + 10 * wander);
            if (stones > 0 && r.uni() < DT * 26 * stones * now) hit(STONE, .10 + .5 * r.uni() * r.uni());
            spEnv += (splash - spEnv) * DT * (splash > spEnv ? 60 : 7); sp += .10 * (n - sp); y += sp * spEnv * .5;
        }
        return y;
    }
};
