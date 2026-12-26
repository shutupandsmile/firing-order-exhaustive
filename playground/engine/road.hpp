// A road to drive on and the springs between it and the car: two axles, tyres that can leave the ground, bump stops.
#pragma once
#include "build.hpp"

struct RoadPlan { int kind = 0, weather = 0; double rough = 1, hills = 1, jumps = 0, uneven = 0, skin = 1, gravity = 9.81; bool operator!=(const RoadPlan& o) const { return kind != o.kind || weather != o.weather || rough != o.rough || hills != o.hills || jumps != o.jumps || uneven != o.uneven || skin != o.skin || gravity != o.gravity; } };

static RoadPlan readRoad(const Settings& s) {
    return {static_cast<int>(pick(s, "r.kind", 0, 0, 7)), static_cast<int>(pick(s, "r.weather", 0, 0, 4)), pick(s, "r.rough", 1, 0, 2.5), pick(s, "r.hills", 1, 0, 2.5), pick(s, "r.jumps", 0, 0, 2), pick(s, "r.uneven", 0, 0, 2), pick(s, "r.skin", 1, 0, 2), pick(s, "r.gravity", 9.81, 1, 40)};
}

struct Ground { double hill, wave, bump, fine, wash, holes, rocks, dunes, grip, drag, stones, skin; };
static const Ground& ground(int kind) {              // bench, highway, cracked asphalt, gravel, washboard, dunes, rocky trail, jump track
    static const Ground G[8] = {
        {0, 0, 0, 0, 0, 0, 0, 0, 1.0, 0, 0, 0}, {1.6, .05, .004, .0008, 0, 0, 0, 0, 1.0, 0, 0, .3}, {1.6, .12, .020, .004, 0, .40, 0, 0, .90, .003, 0, .7},
        {2.2, .16, .032, .008, 0, .12, .10, 0, .65, .015, 1, 1}, {1.2, .08, .010, .003, .018, 0, 0, 0, .65, .012, .6, .8}, {0, .10, .015, .001, 0, 0, 0, 1, .50, .05, 0, .4},
        {3.0, .26, .055, .012, 0, .15, .60, 0, .70, .02, .8, 1.3}, {.5, .05, .014, .003, 0, 0, 0, 0, .75, .012, .4, .8}};
    return G[kind];
}
struct Weather { double grip, drag, smooth, wet, clog, splash; };
static const Weather& weather(int w) {               // dry, rain, mud, snow, dust storm
    static const Weather W[5] = {{1, 0, 1, 0, 0, 0}, {.72, .002, 1, 1, .1, .35}, {.50, .05, 1.1, .8, .7, .8}, {.36, .025, .55, .7, .8, .15}, {.90, .004, 1, 0, 1, 0}};
    return W[w];
}

class Road {
public:
    static constexpr double BASE = 2.6, WHEEL = .33;
    double x = 0, z = 0, vz = 0, pitch = 0, vp = 0, wz[2]{}, vw[2]{}, load[2]{1, 1};
    double az = 0, slam = 0, wheelHit = 0, air = 0, slope = 0;
    double buzz = 0, jolt = 0, work = 0; RoadPlan plan;  // buzz: tyre chatter that gets past the springs into the shell, m/s2; jolt: what loose things feel; work: how fast the springs move, m/s

    bool on() const { return plan.kind > 0; }
    void aim(const RoadPlan& p) {
        if (!(p != plan)) return;
        if (!on() && p.kind > 0) { old = p; plan = p; turn = -1e9; settle(); return; }
        old = plan; plan = p; turn = x + 3; }
    void restart() { x = 0; old = plan; turn = -1e9; extras.fill({}); settle(); }
    double grip() const { return on() ? ground(plan.kind).grip * weather(plan.weather).grip : 1; }
    double drag() const { return on() ? ground(plan.kind).drag + weather(plan.weather).drag : 0; }

    double height(double at) const {
        if (!on()) return 0;
        double h = profile(plan, at); if (at < turn + 3) h += (profile(old, at) - h) * (1 - smooth01((at - turn) / 3));
        for (const auto& e : extras) if (e.type) h += e.type == 1 ? hole(at - e.x, .95, .11) : ramp(at - e.x, 1.1);
        return h;
    }
    // 1 pothole, 2 jump: put on the road just ahead. A car that stands still gets a kick instead.
    void add(int type, double v) {
        if (!on() || v < 1.5) { vz -= type == 1 ? .8 : 1.6; vp += type == 1 ? .25 : .5; kicked = type; return; }
        extras[nextExtra] = {x + BASE / 2 + 2.5 + .35 * v, type}; nextExtra = (nextExtra + 1) % extras.size();
    }

    void step(double v, double ax, double dt) {
        x += v * dt; slam = wheelHit = 0; const double G = plan.gravity;
        const double spring = 34, damper = 3.4, tyre = 230, stop = 330, hub = .055; double lift = 0, turnBody = .32 * ax, busy = 0; bool flies = true;
        for (int i = 0; i < 2; ++i) {                      // 0 rear, 1 front; forces per tonne of car on that axle
            const double side = i ? BASE / 2 : -BASE / 2, at = x + side, floor = (height(at - .11) + height(at + .11) + height(at)) / 3;
            const double body = z + side * pitch, vBody = vz + side * vp, squeeze = wz[i] - body, rate = vw[i] - vBody;
            double f = spring * squeeze + damper * rate; const double over = std::max(0.0, squeeze - .11), under = std::max(0.0, -squeeze - .22);
            if (over > 0) { f += stop * over + 2 * std::max(0.0, rate); if (!hard[i]) slam = std::max(slam, std::min(4.0, std::fabs(rate))); }
            busy += .5 * std::fabs(rate); hard[i] = over > 0; if (under > 0) f -= stop * under - 1.5 * rate;
            const double press = std::max(0.0, tyre * (floor - wz[i] + G / tyre) - .9 * (vw[i] - v * (height(at + .15) - height(at - .15)) / .30));
            const double k = floor - wz[i] + G / tyre > 0 ? press : 0; load[i] = std::min(3.0, k / G); if (k > 0) flies = false;
            if (k / G - was[i] > 1.4) { wheelHit = std::max(wheelHit, std::min(3.0, k / G - was[i])); was[i] = k / G; } else was[i] += (k / G - was[i]) * dt * 25;
            vw[i] += dt * (k - G - f) / hub; vw[i] = clampd(vw[i], -14, 14); wz[i] += dt * vw[i]; lift += f * .5; turnBody += f * .5 * side / 1.55;
        }
        const double a = lift; vz = clampd(vz + dt * a, -16, 16); z += dt * vz; vp += dt * (turnBody - (flies ? 1.8 * vp + 1.6 * pitch : .6 * vp)); pitch = clampd(pitch + dt * vp, -.8, .8);
        az += (a - az) * std::min(1.0, dt * 260); if (kicked) { az -= kicked == 1 ? 14 : 26; kicked = 0; }
        const double press = (load[0] + load[1]) / 2; even += (press - even) * std::min(1.0, dt * 14);
        buzz += ((flies ? 0 : clampd(.45 * G * (press - even), -5, 5)) - buzz) * std::min(1.0, dt * 400); jolt = (flies && az < 0 ? 0 : az) + buzz; work += (busy - work) * std::min(1.0, dt * 12);
        air = flies ? air + dt : 0; slope += ((height(x + 1) - height(x - 1)) / 2 - slope) * std::min(1.0, dt * 14);
        if (!std::isfinite(z + pitch + wz[0] + wz[1])) settle();
    }

private:
    struct Extra { double x = 0; int type = 0; };
    RoadPlan old; double turn = -1e9, was[2]{1, 1}; bool hard[2]{}; std::array<Extra, 6> extras{}; size_t nextExtra = 0; int kicked = 0; double even = 1;

    void settle() { for (int i = 0; i < 2; ++i) { wz[i] = height(x + (i ? 1.3 : -1.3)); vw[i] = 0; was[i] = load[i] = 1; hard[i] = false; } z = (wz[0] + wz[1]) / 2; pitch = (wz[1] - wz[0]) / BASE; vz = vp = az = 0; }
    static double dice(int i, unsigned salt) { unsigned h = static_cast<unsigned>(i) * 374761393u + salt * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16; return h / 4294967296.0; }
    static double noise(double at, double wave, unsigned salt) { const double u = at / wave, f = std::floor(u), t = u - f; const int i = static_cast<int>(f); const double a = dice(i, salt), b = dice(i + 1, salt); return 2 * (a + (b - a) * t * t * (3 - 2 * t)) - 1; }
    static double hole(double d, double width, double deep) { return std::fabs(d) < width / 2 ? -deep * (.5 + .5 * std::cos(2 * PI * d / width)) : 0; }
    static double ramp(double d, double h) {               // a kicker to jump from, a drop, and a slope to land on
        if (d <= 0 || d >= 26) return 0;
        if (d < 9) return h * d * d / 81;
        if (d < 10.4) return h * (1 - .5 * smooth01((d - 9) / 1.4));
        return .5 * h * (1 - smooth01((d - 10.4) / 15.6)); }

    static double profile(const RoadPlan& p, double at) {
        const Ground& q = ground(p.kind); if (!p.kind) return 0;
        const double r = p.rough * weather(p.weather).smooth;
        double h = p.hills * (q.hill * noise(at, 60, 1) + q.dunes * (.85 * noise(at, 26, 2) + .35 * noise(at, 11, 3))) + r * (q.wave * noise(at, 11, 4) + q.bump * noise(at, 2.3, 5) + q.fine * noise(at, .7, 6));
        // Off-road ground: lumps and dips about as long as the car, some stretches rougher than others, so the axles never agree.
        if (p.uneven > 0) h += p.uneven * weather(p.weather).smooth * (.75 + .35 * noise(at, 23, 18)) * (.27 * noise(at, 5.2, 15) + .08 * noise(at, 2.7, 16) + .016 * noise(at, 1.1, 17));
        // The surface itself: ripples of 30 cm to a metre or so. Too small to lift the car, but the springs never rest.
        if (p.skin > 0) h += p.skin * q.skin * weather(p.weather).smooth * (.75 + .4 * noise(at, 9, 22)) * (.026 * noise(at, 1.25, 19) + .019 * noise(at, .62, 20) + .008 * noise(at, .3, 21));
        if (q.wash > 0) h += r * q.wash * std::sin(2 * PI * at / .85) * (.5 + .5 * noise(at, 18, 7));
        const int cell = static_cast<int>(std::floor(at / 9)); const double mid = cell * 9 + 3 + 3 * dice(cell, 9);
        if (dice(cell, 8) < q.holes) h += hole(at - mid, .6 + .6 * dice(cell, 10), .045 * r * (.7 + dice(cell, 11)));
        if (dice(cell, 12) < q.rocks) h -= hole(at - mid - 2.5, .35 + .35 * dice(cell, 13), .055 * r * (.6 + dice(cell, 14)));
        const double jump = p.kind == 7 ? std::max(.4, p.jumps > 0 ? p.jumps : 1) : p.jumps;
        if (jump > 0) { const double gap = 75, c = std::floor(at / gap); h += ramp(at - c * gap - 40, 1.1 * jump); }
        return h;
    }
};
