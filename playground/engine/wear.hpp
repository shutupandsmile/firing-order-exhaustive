// Round 7: what years of dust and neglect add to an engine. Included by play.hpp after ShiftBox (uses Mode, Rng, Biquad).
struct Wear {
    struct Hit { double at = -1, len = 0, force = 0; int part = 0; };
    static constexpr int NH = 48, PLATES = 3;
    Hit hits[NH]; int next = 0; Rng r; Mode plate[PLATES][4], lifter[2][3]; double zone[PLATES]{}; int badLifter = 0; bool ready = false;
    double slowThr = 0, belt = 0, beltPh = 0, beltWob = 0, wet = 0;

    // One thump per piston, each with its own pitch and volume (see thump.hpp).
    struct Voice { double pos = -1, rate = 1, vol = 0; int take = 0; };
    std::vector<std::vector<float>> pop; Voice voices[24]; int nextVoice = 0; std::vector<std::array<double, 2>> pistons; double pitchMod = 1;

    void hit(int part, double at, double len, double force) { hits[next] = {at + 1e-6, len, force, part}; next = (next + 1) % NH; }

    void init(int cylinders) {
        ready = true; r.s ^= 0x9e3779b9u * (MK.seed + 3); badLifter = static_cast<int>(r.uni() * cylinders);
        static const double F[PLATES][4] = {{620, 1130, 1870, 2950}, {940, 1710, 2680, 4300}, {1480, 2350, 3900, 5600}};
        static const double at[PLATES] = {0.13, 0.33, 0.58};
        for (int p = 0; p < PLATES; ++p) { zone[p] = at[p] + 0.05 * r.bi(); for (int i = 0; i < 4; ++i) plate[p][i].set(F[p][i] * (1 + 0.08 * r.bi()), 0.050 - 0.008 * i, 1.0 - 0.18 * i); }
        for (int l = 0; l < 2; ++l) for (int i = 0; i < 3; ++i) lifter[l][i].set((l ? 1700 : 2900) * (1 + 0.62 * i) * (1 + 0.05 * r.bi()), 0.012 - 0.003 * i, 1.0 - 0.25 * i);
    }

    // A piston fires (or misses): the whole car gets a knock.
    void fire(int cyl, double revs, double load, bool missed) {
        if (MK.rattle > 0) for (int p = 0; p < PLATES; ++p) {
            const double d = (revs - zone[p]) / 0.055, shake = std::exp(-d * d) + 0.10 + (missed ? 0.7 : 0);
            if (r.uni() < 0.25 + 0.6 * shake) { const double f = shake * (0.3 + 0.9 * r.uni()) * (0.6 + 0.4 * load), t = 0.004 * r.uni(); hit(p, t, 0.0004, f); hit(p, t + 0.005 + 0.007 * r.uni(), 0.0003, 0.45 * f); }
        }
        if (MK.tick > 0) hit(cyl == badLifter ? PLATES + 1 : PLATES, 0.001 * r.uni(), 0.00025, cyl == badLifter ? 1.0 : 0.16 + 0.12 * r.uni());
        if (MK.gamepop > 0 && !pop.empty() && !missed) {
            const auto& q = pistons[cyl % pistons.size()];
            voices[nextVoice] = {0, std::max(0.3, 1 + q[1]) * (1 + 0.35 * pitchMod * revs) * (1 + 0.05 * r.bi()) * 44100 * DT, q[0] * (1 + 0.15 * r.bi()) * (0.35 + 0.65 * load), static_cast<int>(r.uni() * pop.size()) % static_cast<int>(pop.size())};
            nextVoice = (nextVoice + 1) % 24;
        }
    }

    double pops() {
        double y = 0;
        for (auto& v : voices) { if (v.pos < 0) continue; const size_t i = static_cast<size_t>(v.pos); const auto& p = pop[v.take]; if (i + 1 >= p.size()) { v.pos = -1; continue; }
            y += v.vol * (p[i] + (p[i + 1] - p[i]) * (v.pos - i)); v.pos += v.rate; }
        return y;
    }

    double run(double revs, double thr) {
        double x[PLATES + 2]{}, y = 0;
        for (auto& h : hits) { if (h.at <= -1) continue; h.at -= DT; if (h.at > 0) continue; const double u = -h.at / h.len; if (u >= 1) { h.at = -1; continue; }
            x[h.part] += h.force * (1 - std::cos(2 * PI * u)) * DT / h.len; }
        for (int p = 0; p < PLATES; ++p) for (auto& m : plate[p]) y += MK.rattle * 0.85 * m.run(x[p]);
        for (int l = 0; l < 2; ++l) for (auto& m : lifter[l]) y += MK.tick * 0.45 * m.run(x[PLATES + l]);
        // the belt slips when the throttle is stabbed at low revs
        slowThr += (thr - slowThr) * DT * 2.5;
        const double slip = std::max(MK.belt > 0 ? MK.belt * clampd((thr - slowThr - 0.35) * 2.5, 0, 1) * clampd((0.55 - revs) * 5, 0, 1) : 0, wet);
        belt += (slip - belt) * DT * (slip > belt ? 18 : 4); beltWob += 0.0008 * (r.bi() - beltWob);
        if (belt > 0.002) {
            beltPh += (1050 + 900 * revs) * (1 + 1.6 * beltWob) * DT; beltPh -= std::floor(beltPh); const double p = 2 * PI * beltPh;
            y += 0.55 * belt * (std::sin(p) + 0.6 * std::sin(2 * p + 1) + 0.4 * std::sin(3 * p + 2) + 0.5 * r.bi()) * (0.7 + 6 * std::fabs(beltWob));
        }
        return y;
    }
};
