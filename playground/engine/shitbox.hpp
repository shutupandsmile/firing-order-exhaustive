// Round 9: a car that is falling apart. Follows the engine on its loose mounts, the pipe on its hangers, the fuel in
// the tank and so on, and turns that into lost sparks, lost fuel, a tugged throttle and things banging together.
#pragma once
#include "road.hpp"

struct Shitbox {
    double heave = 0, vHeave = 0, roll = 0, vRoll = 0, pipe = 0, vPipe = 0;          // 1 = against its stop
    double tug = 0, dry = 0, gasMul = 1, idleMul = 1, power = 1, warm = 1, clog = 0;

    struct Now { double revs, idle, gas, pull, ax; bool runs, cranks; };

    void update(Engine& e, const Road& road, const Now& n, double dt) {
        shake(e, road, n, dt); tank(road, n, dt); wiring(e, road, dt); cold(n, dt); wet(e, road, n, dt); knocks(e, road, n, dt);
        dry = clampd(dryTank + dryCold + dryClog, 0, .95); power = (1 - .75 * dryTank) * (1 - .45 * clog * MK.wet / (.5 + .5 * MK.wet)) * (1 - .8 * e.sparkOut);
        if (n.gas < .02) sag = 0;
    }
    void started() { warm = 0; }

private:
    Rng r; double ph = 0, tugAv = 0, quiet[3]{}, slosh = 0, vSlosh = 0, dryTank = 0, dryCold = 0, dryClog = 0, dead = 0, coldWas = 0, lastGas = 0, sag = 0, hunt = 0, squeal = 0, squealTo = 0, squealT = 0, energy = 0;

    // The engine on worn rubber: it bounces with the road, leans with the torque, and hits the frame when it runs out of room.
    void shake(Engine& e, const Road& road, const Now& n, double dt) {
        const double a = MK.mounts; for (double& q : quiet) q -= dt;
        if (a > 0) {
            const double w = 2 * PI * 8.0, W = w * w, damp = 2 * (.16 / (.6 + .4 * a)) * w; ph += n.revs * red(e) / 120 * dt; ph -= std::floor(ph);
            const double beat = (n.runs || n.cranks ? .10 + .05 * r.bi() : 0) * std::sin(2 * PI * ph) + (n.runs ? .05 * std::sin(4 * PI * ph) : 0);
            const double wantRoll = .62 * a * clampd(n.pull, -1, 1.2);
            vHeave += dt * (-150 * a * (road.az + 4.5 * road.buzz) - W * heave - damp * vHeave + W * a * beat); vRoll += dt * (.55 * W * (wantRoll - roll) - .75 * damp * vRoll + .7 * W * a * beat);
            bounce(e, heave, vHeave, dt, w, LooseBits::MOUNT, a, 0, 1, 1); bounce(e, roll, vRoll, dt, w, LooseBits::MOUNT, .8 * a, 1, 1, 1);
        } else { heave -= heave * dt * 10; roll -= roll * dt * 10; vHeave = vRoll = 0; }
        // The throttle cable does not move with the engine, so every lurch pulls on it.
        const double lean = .7 * heave + .6 * roll; tugAv += (lean - tugAv) * dt * 2.5; tug = .17 * a * (lean - tugAv);
        const double b = MK.floor;
        if (b > 0) { const double w = 2 * PI * 4.6; vPipe += dt * (-85 * b * (road.az + 5 * road.buzz) - w * w * pipe - .16 * w * vPipe + .55 * w * vRoll * b); bounce(e, pipe, vPipe, dt, w, LooseBits::PIPE, 1.1 * b, 2, 1, 1.7); }
        else { pipe -= pipe * dt * 10; vPipe = 0; }
    }
    void bounce(Engine& e, double& at, double& v, double dt, double w, int part, double loud, int which, double top, double bottom) {
        const double over = at > top ? at - top : at < -bottom ? at + bottom : 0;
        if (over != 0) {
            const double speed = std::min(3.0, std::fabs(v) / w); if (quiet[which] <= 0 && over * v > 0 && speed > .15) { e.loose.hit(part, loud * .55 * speed); if (speed > .5) e.loose.hit(part, loud * .22 * speed, .022 + .02 * r.uni()); quiet[which] = .07; }
            v -= dt * (22 * w * w * over + 2.2 * w * v);
        }
        at = clampd(at + dt * v, -bottom - .8, top + .8);
    }
    static double red(const Engine& e) { return e.spec.redline; }

    // Nearly empty: the fuel runs away from the pick-up when the car accelerates, brakes, climbs or lands.
    void tank(const Road& road, const Now& n, double dt) {
        const double w = 2 * PI * .75; vSlosh += dt * (w * w * (1.5 * n.ax / 9.81 + 1.8 * road.slope - slosh) - .22 * w * vSlosh + .10 * road.az * r.uni()); slosh = clampd(slosh + dt * vSlosh, -2, 2);
        const double bare = MK.slosh > 0 ? smooth01((std::fabs(slosh) - (1.28 - .36 * MK.slosh)) / .35) : 0; dryTank += (.9 * bare * (.35 + .65 * n.gas) - dryTank) * dt / (bare > dryTank ? .16 : .30);
    }
    // A loose wire: a hard knock cuts the spark, and the fuel that was not burnt goes off when it comes back.
    void wiring(Engine& e, const Road& road, double dt) {
        if (e.spec.diesel || MK.wires <= 0) { e.sparkOut = 0; dead = 0; return; }
        const double knock = std::max(std::fabs(road.jolt) - 5, std::max(std::fabs(heave), std::fabs(roll)) > 1 ? 3.0 : 0.0);
        if (dead <= 0 && (r.uni() < dt * MK.wires * (.12 + .55 * std::max(0.0, knock)))) { dead = .05 + .22 * r.uni() * MK.wires; e.sparkOut = 1; }
        if (dead > 0) { dead -= dt; if (dead <= 0) { e.sparkOut = 0; e.bang((.45 + .5 * r.uni()) * std::min(1.3, .4 + .6 * MK.wires)); } else if (r.uni() < dt * 25) e.sparkOut = e.sparkOut > .5 ? .25 : 1; }
    }
    void cold(const Now& n, double dt) {
        if (MK.cold > 0 && coldWas <= 0) warm = 0;
        coldWas = MK.cold; if (n.runs) warm = std::min(1.0, warm + dt / 32 * (.6 + 1.2 * n.revs));
        const double c = MK.cold > 0 ? (1 - warm) * std::min(1.6, MK.cold) : 0; hunt += dt * (.55 + .2 * r.bi()); hunt -= std::floor(hunt);
        const double rise = (n.gas - lastGas) / dt; lastGas = n.gas; if (rise > 1.5) sag = std::min(1.0, sag + dt * 9); sag -= sag * dt / .38;
        idleMul = 1 + c * (.26 + .11 * std::sin(2 * PI * hunt)); gasMul = 1 - .75 * std::min(1.0, c) * sag; dryCold = c * (.16 + .30 * sag) * (1 - .55 * n.gas);
    }
    // Rain and mud on the belt, snow and dust in the air filter.
    void wet(Engine& e, const Road& road, const Now& n, double dt) {
        const Weather& w = weather(road.on() ? road.plan.weather : 0); const double a = MK.wet;
        clog += ((a > 0 ? w.clog * (road.on() ? 1 : 0) : 0) - clog) * dt / (a > 0 && w.clog > clog ? 9 : 4);
        dryClog = .30 * std::min(1.5, a) * clog * smooth01((n.revs - .35) / .4) * n.gas;
        squealT -= dt; if (squealT <= 0) { squealT = .15 + .9 * r.uni(); squealTo = r.uni() < .30 + .55 * sag + (n.cranks ? .6 : 0) ? .35 + .6 * r.uni() : 0; }
        squeal += (squealTo - squeal) * dt * 14; e.wear.wet = n.runs || n.cranks ? a * w.wet * squeal * clampd((.75 - n.revs) * 3, 0, 1) : 0;
    }
    void knocks(Engine& e, const Road& road, const Now& n, double dt) {
        LooseBits& l = e.loose; const double shock = std::max(0.0, std::fabs(road.jolt) - 2.2);
        if (MK.thump > 0) { if (road.slam > .25) l.hit(LooseBits::WHEEL, MK.thump * std::min(1.7, .45 * road.slam)); if (road.wheelHit > 0) l.hit(LooseBits::WHEEL, MK.thump * .22 * road.wheelHit); }
        energy = std::min(1.6, energy + dt * .9 * shock); energy -= energy * dt / .26;
        if (MK.junk > 0) { const double lively = energy + .10 * std::max(0.0, std::fabs(heave) - .45) + 1.4 * std::max(0.0, road.work - .05); if (r.uni() < dt * 48 * std::min(1.4, lively)) l.hit(LooseBits::JUNK + static_cast<int>(4.999 * r.uni()), MK.junk * (.12 + .8 * r.uni() * r.uni()) * std::min(1.2, .7 + lively)); }
        // Busy springs: worn joints patter and the loose panels chatter along, also on a road without any real bumps.
        if (MK.thump > 0 && r.uni() < dt * 26 * std::min(1.2, road.work * 1.6)) l.hit(LooseBits::WHEEL, MK.thump * (.05 + .28 * std::min(1.2, road.work) * r.uni()));
        if (MK.rattle > 0 && r.uni() < dt * 55 * std::min(1.0, road.work * 1.5)) { const double f = (.25 + 2.2 * std::min(1.0, road.work)) * r.uni(); e.wear.hit(static_cast<int>(2.999 * r.uni()), 0, .0004, f); }
        const double v = std::fabs(speed); const Ground& g = ground(road.plan.kind); const bool down = road.on() && road.air <= 0;
        l.roll = down ? MK.tyres * std::min(1.2, v / 28) * (.6 + .4 * road.load[0]) : 0; l.rough = road.on() ? clampd(.15 + 22 * g.bump * road.plan.rough, 0, 1) * weather(road.plan.weather).smooth : 0;
        l.stones = g.stones * (road.plan.weather == 3 ? .1 : 1); l.splash = down ? MK.tyres * weather(road.plan.weather).splash * std::min(1.0, v / 20) * (.4 + .5 * std::min(1.5, shock * .15)) : 0;
        (void)n;
    }
public:
    double speed = 0;
};
