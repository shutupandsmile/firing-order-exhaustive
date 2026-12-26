// A simple car around the engine: weight, drag, grip, gear ratios, clutch, starter, rev limit, and scripted drives.
#pragma once
#include "shitbox.hpp"

enum Act { FREE, REV, BLIP, PULL, CRUISE, LIMITER, COAST, RECORD };

struct Pedals { std::atomic<double> gas{0}, hold{0}, brake{0}, hand{0}, revs{0}, load{0.25}; std::atomic<int> shift{0}, style{1}, autoShift{1}, neutral{0}, demo{0}, hardLimit{0}, ignition{1}, act{0}, feature{0}; int recordGears = 3; };

struct Car {
    std::vector<double> ratio; double fin = 3.5, radius = 0.33, mass = 1500, torque = 500;

    static Car of(const EngineSpec& s) {
        const std::string& n = s.name;
        if (n.rfind("Muscle V8", 0) == 0 || n == "440 Big-block" || n == "Big-block V8") return {{2.52, 1.88, 1.46, 1.00}, 3.55, .34, 1700, 560};
        if (n == "Supercharged HEMI") return {{4.71, 3.14, 2.10, 1.67, 1.29, 1.00, .84, .67}, 3.09, .36, 1940, 900};
        if (n == "Rally Five-cylinder") return {{3.50, 2.08, 1.37, 1.00, .80}, 4.10, .31, 1150, 430};
        if (n == "Turbo Straight-six") return {{3.36, 2.09, 1.47, 1.10, .87, .72}, 3.60, .33, 1550, 560};
        if (n == "Exotic V10") return {{3.23, 2.19, 1.61, 1.23, .97, .80}, 3.42, .35, 1480, 500};
        Car c; c.mass = s.mass; c.fin = 3.7;
        if (s.gears < 2 || s.propeller) return c;                                          // no gearbox: revs only
        const double turns = s.redline * 2 * PI / 60 * c.radius, last = turns / (s.vmax / 3.6) / c.fin, first = last / 0.24;
        for (int g = 0; g < s.gears; ++g) c.ratio.push_back(first * std::pow(last / first, std::pow(double(g) / (s.gears - 1), 0.8)));
        c.torque = c.mass * 5.5 * c.radius / (first * c.fin) / 0.86; return c;
    }
};

struct Driver {
    enum State { OFF, CRANK, RUN };
    Car car; State state = RUN; int gear = 1; double rr = 0.1, gas = 0, v = 0, pull = 0, spin = 0; bool cut = false; Road road; Shitbox box;

    // stock: the engine before it was changed on the page; its car stays the same, only stronger or weaker.
    void reset(Engine& e, const EngineSpec& stock) {
        own = car = Car::of(stock); car.ratio.reserve(10); car.torque *= e.spec.litres / stock.litres * (1 + 0.8 * e.spec.boostBar) / (1 + 0.8 * stock.boostBar);
        red = e.spec.redline; idle = e.spec.idle / red; rr = idle; gas = v = spin = shiftT = 0; gear = to = 1; bite = 9; cut = false; clock = 0; state = RUN;
        up = clampd(0.36 / e.spec.inertia, 0.6, 2.2); down = clampd(e.spec.inertia * 2.2, 0.45, 1.3); e.shifter.gear = 1;
        beats = e.spec.cyl.size() / 2.0; const double each = e.spec.litres / e.spec.cyl.size(); crankRpm = clampd(235 - 60 * each, 140, 250);
    }
    void carry(const Driver& o, bool sameCar) {
        state = o.state; road = o.road; box = o.box; if (state == OFF) rr = 0; if (state == CRANK) crankT = 0.5;
        if (sameCar) { v = o.v; gear = to = std::min(o.gear, std::max(1, static_cast<int>(car.ratio.size()))); gas = o.gas; rr = o.rr; act = o.act; at = o.at; stage = o.stage; since = o.since; clock = o.clock; spin = o.spin; }
    }
    void setGearing(const Gearing& g) {
        shiftUp = g.up; shiftDown = g.down; strong = g.pull; if (own.ratio.empty()) return;
        if (g.gears) car.ratio.assign(g.ratio, g.ratio + g.gears); else car.ratio.assign(own.ratio.begin(), own.ratio.end());
        car.fin = g.fin > 0 ? g.fin : own.fin; const int top = static_cast<int>(car.ratio.size()); gear = std::min(gear, top); to = std::min(to, top);
    }
    void coldStart() { state = OFF; rr = 0; }

    void run(Engine& e, Pedals& p, double dt) {
        pull = std::max(p.gas.load(), p.hold.load()); double brake = p.brake; bool neutral = p.neutral || car.ratio.empty(); int ask = p.shift.exchange(0); bool autoShift = p.autoShift, on = p.ignition;
        clock += dt; assist = 1;
        if (p.demo) { autoShift = true; ask = 0; script(neutral, brake); } else clock = 0;
        if (p.act != act) { act = p.act; at = 0; stage = 0; since = 0; begin(); }
        if (act) { at += dt; ask = 0; if (act != RECORD) p.ignition = on = true; if (!perform(p, brake, neutral, autoShift, on)) act = p.act = 0; }
        const double held = p.demo || act ? 0 : p.revs.load(); if (held > 0) pull = std::max(p.gas.load(), p.load.load());
        const bool hand = p.hand > 0 && !p.demo && !act; if (hand) brake = std::max(brake, 0.6);      // rear wheels only
        const int style = p.style; const bool hard = p.hardLimit;
        if (const int f = p.feature.exchange(0)) road.add(f, v);
        ax += ((v - lastV) / dt - ax) * std::min(1.0, dt * 18); lastV = v; road.step(v, clampd(ax, -12, 12), dt);
        const double push = state != RUN ? 0 : neutral ? 0.45 * (gas - 0.05) : shiftT > 0 ? 0 : cut ? -0.4 : gas - 0.35 * (1 - gas) * rr;
        box.speed = v; box.update(e, road, {rr, idle, gas, push, ax, state == RUN, state == CRANK}, dt); e.dry = box.dry;
        if (on && state == OFF) { state = CRANK; crankT = 0.55 + 0.45 * r.uni() + (e.spec.diesel ? 0.35 : 0) + 0.8 * MK.badstart * (0.5 + r.uni()); tries = MK.badstart > 0 ? static_cast<int>(1 + 1.6 * r.uni() * MK.badstart) : 0; restT = coughT = 0; nextTry = 0.35 + 0.4 * r.uni(); box.started(); }
        if (!on && state != OFF) { runOn = state == RUN && MK.badstart > 0 && !e.spec.diesel ? 0.5 + 0.9 * MK.badstart * (0.4 + 0.6 * r.uni()) : 0; state = OFF; }
        if (state != RUN) { const bool lit = notRunning(e, dt, neutral, brake); e.shifter.gear = neutral ? 0 : gear; e.setThrottle(state == CRANK ? 0.1 * pull : 0); e.follow(rr * e.spec.redline, lit, state == CRANK && restT <= 0, false); return; }
        if (flare > 0) { flare -= dt; rr += (1.75 * idle - rr) * dt / 0.10; neutral = true; }
        if (stumble > 0) { stumble -= dt; e.dry = std::min(0.95, e.dry + 0.35 * std::min(1.0, stumble)); }
        if (held > 0 && flare <= 0 && shiftT <= 0) holdRevs(e, dt, brake, neutral, ask, style, held / red); else if (hand && !neutral && shiftT <= 0) handbrake(e, dt, brake, ask, autoShift, style); else if (neutral) idleRevs(e, dt, brake); else inGear(e, dt, brake, ask, autoShift, style, hard);
        if (brake > 0.3 && v < 0.3) v = 0;      // brakes hold the car on any slope
        if (cut) { cutT -= dt; if (cutT <= 0) { cut = false; onT = 0.030 + 0.02 * r.uni(); } }
        else { onT -= dt; if (hard && pull > 0.3 && rr > 0.985 && onT <= 0) { cut = true; cutT = 0.035 + 0.022 * r.uni(); } }
        lazy += (r.bi() - lazy) * dt * 2.2; rr = std::min(1.02, std::max((box.dry + e.sparkOut > 0.02 || stumble > 0 ? 0.62 : 1.0) * idle, rr + lazy * 0.05 * dt));
        e.shifter.gear = neutral ? 0 : shiftT > 0 ? to : gear;
        const double ease = hard ? 1 : 0.55 + 0.45 * smooth01((1.0 - rr) / 0.055);
        e.setThrottle(clampd(gas * ease * box.gasMul + box.tug, 0, 1)); e.follow(rr * e.spec.redline, true, false, cut);
    }

private:
    Car own; int to = 1, act = 0, stage = 0; double idle = 0.1, red = 6000, shiftT = 0, shiftLen = 0.3, bite = 9, cutT = 0, onT = 0, lazy = 0, clock = 0, up = 1.2, down = 0.7; Rng r;
    double strong = 1, at = 0, since = 0, crankT = 0, crankRpm = 215, beats = 4, turned = 0, flare = 0, assist = 1, shiftUp = .93, shiftDown = .33, wobbleUp = 0, lashT = 0, lastPull = 0;
    double ax = 0, lastV = 0, runOn = 0, restT = 0, coughT = 0, nextTry = 0, stumble = 0, looseT = 0, spinT = 0; int tries = 0; bool launch = false;
    double revsAt(int g) const { return (v + spin) * car.ratio[g - 1] * car.fin / car.radius * 60 / (2 * PI) / red; }
    double rolling(int g) const { return revsAt(g) * v / std::max(0.01, v + spin); }      // the revs without the wheelspin: what a gear change has to go by
    double gravity() const { return road.on() ? road.plan.gravity : 9.81; }
    double speedAt(int g, double revs) const { return revs * red * 2 * PI / 60 * car.radius / car.fin / car.ratio[g - 1]; }
    void place(int g, double speed) { gear = to = g; v = lastV = speed; spin = ax = 0; shiftT = 0; bite = 9; }

    // Demo: pull through the gears, lift, short stabs, coast down, stop. In neutral: revs of different sizes.
    void script(bool neutral, double& brake) {
        struct Step { double at, gas, brake; };
        static const Step road[] = {{0, 0, 0}, {0.8, 1, 0}, {8.2, 0, 0}, {9.8, 1, 0}, {11.4, 0, 0}, {11.8, 1, 0}, {13.2, 0, 0}, {14.4, .5, 0}, {16.0, 1, 0}, {17.6, 0, 0}, {19.0, 0, 1}, {24.0, 0, 0}};
        static const Step revs[] = {{0, 0, 0}, {1.0, .45, 0}, {1.45, 0, 0}, {2.8, 1, 0}, {3.2, 0, 0}, {4.6, 1, 0}, {4.85, 0, 0}, {5.2, 1, 0}, {5.45, 0, 0}, {6.4, 1, 0}, {8.0, 0, 0}, {10.0, 0, 0}};
        const Step* s = neutral ? revs : road; const double end = neutral ? 10.0 : 24.0; if (clock > end) clock = 0;
        for (int i = 0; i < 12; ++i) if (clock >= s[i].at) { pull = s[i].gas; brake = s[i].brake; }
    }

    void begin() {
        const int top = static_cast<int>(car.ratio.size()); if (act == RECORD) road.restart(); if (!top) return;
        if (act == PULL || act == RECORD) place(1, 0);
        if (act == CRUISE) { int g = std::min(4, top); while (g < top && 25 > speedAt(g, .9)) ++g; place(g, std::min(25.0, speedAt(g, .9))); }
        if (act == COAST) { int g = std::min(3, top); while (g < top && 30.6 > speedAt(g, .97)) ++g; place(g, std::min(30.6, speedAt(g, .97))); }
    }
    // One scripted run; false when it is over.
    bool perform(Pedals& p, double& brake, bool& neutral, bool& autoShift, bool& on) {
        const int top = static_cast<int>(car.ratio.size()); brake = 0; pull = 0;
        if (act == REV || act == BLIP) { neutral = true; pull = at < (act == REV ? 1.2 : 0.35); return at < 3; }
        if (act == LIMITER) { neutral = true; pull = 1; return at < 4; }
        if (act == RECORD && stage >= 4) brake = 0.6;
        if (act == RECORD) return record(p, neutral, autoShift, on, top);
        if (!top) { neutral = true; pull = act != COAST && at < 2.5; return at < 5; }
        neutral = false;
        if (act == PULL) { autoShift = true; pull = 1; return at < 40 && !(gear == top && (rr > shiftUp - .01 || at > 30)); }
        autoShift = false;
        if (act == CRUISE) { pull = clampd(0.35 + (std::min(25.0, speedAt(gear, .9)) - v) * 0.5, 0, 1); return at < 20; }
        return at < 15 && revsAt(gear) > 1.2 * idle;
    }
    // The same for every setup: start, idle, full gas up to the chosen gear, let go, engine braking, idle, stop.
    bool record(Pedals& p, bool& neutral, bool& autoShift, bool& on, int top) {
        since += pullDt; const int last = std::max(1, std::min(p.recordGears, top)); const auto next = [&] { ++stage; since = 0; };
        on = stage > 0 && stage < 5; neutral = true; autoShift = false;
        if (stage == 0 && since > 0.4) next();
        else if (stage == 1) { if (state != RUN) since = 0; if (since > 2.6) next(); }
        else if (stage == 2) { pull = clampd(since / 0.15, 0, 1); if (top) { neutral = false; autoShift = gear < last; if (since > 30 || (gear == last && shiftT <= 0 && rr > shiftUp - .01)) next(); } else if (since > 3) next(); }
        else if (stage == 3) { neutral = !top; assist = 1.9; if (since > 14 || (top ? revsAt(gear) < 1.25 * idle : since > 2.5)) next(); }
        else if (stage == 4 && since > 2.2 && (v < 0.1 || since > 8)) next();
        if (stage == 5 && (runOn > 0 || rr > 0.01)) since = 0;
        return stage < 5 || since < 1.4;
    }
    static constexpr double pullDt = 64 / double(RATE);

    // Switched off or being cranked: the engine slows into its own compression, or the starter drags it round. True while something burns.
    bool notRunning(Engine& e, double dt, bool neutral, double brake) {
        turned += rr * red / 60 * beats * dt; const double ripple = std::cos(2 * PI * turned); gas = 0; cut = false; flare = spin = 0; bool lit = false;
        const bool driven = state == OFF && !neutral && revsAt(gear) > 0.7 * idle;
        v = std::max(0.0, v - dt * ((.42 * v * v + 180 * (v > .1) + (driven ? rr * 1900 * car.ratio[gear - 1] * car.mass / 1700 : 0)) / car.mass + (road.plan.gravity * road.slope + 9.81 * road.drag()) * (v > .1) + 7 * brake * std::min(1.0, 1.2 * road.grip())));
        if (driven) rr += (revsAt(gear) - rr) * dt / .03;
        else if (state == OFF && runOn > 0) {              // hot spots keep lighting the fuel after the key is out
            runOn -= dt; lit = true; e.dry = 0.30; rr += (idle * (0.52 + 0.16 * ripple + 0.12 * r.bi()) - rr) * dt / 0.11; if (runOn <= 0) e.bang(0.5 + 0.4 * r.uni()); }
        else if (state == OFF) rr = std::max(0.0, rr - dt * (rr * 2.0 + idle * (0.9 + 0.7 * ripple)));
        else if (restT > 0) { restT -= dt; rr = std::max(0.0, rr - dt * (rr * 6 + idle)); }                       // let go of the key, try again
        else {
            crankT -= dt; nextTry -= dt; if (coughT > 0) { coughT -= dt; lit = true; e.dry = 0.45; if (coughT <= 0 && r.uni() < 0.4 * MK.badstart) { restT = 0.35 + 0.5 * r.uni(); crankT += 0.5; } }
            else if (tries > 0 && nextTry <= 0) { --tries; coughT = 0.16 + 0.22 * r.uni(); nextTry = 0.6 + 0.6 * r.uni(); crankT = std::max(crankT, 0.7); }
            const double turn = coughT > 0 ? 0.75 * idle * red : crankRpm * (1 - 0.12 * std::min(2.0, MK.badstart)); rr += (turn * (1 + 0.24 * ripple) / red - rr) * dt / .035;
            if (crankT <= 0 && coughT <= 0) { state = RUN; flare = 0.32; stumble = 0.9 * std::min(1.5, MK.badstart); gear = to = v < 2 ? 1 : gear; }
        }
        return lit;
    }

    void idleRevs(Engine& e, double dt, double brake) {
        gear = to = 1; launch = false; shiftT = spin = 0; v = std::max(0.0, v - (3 + 7 * brake * std::min(1.0, 1.2 * road.grip())) * dt); freeRevs(e, dt);
    }
    // The handbrake locks the rear wheels with the clutch down, so the engine revs freely. Letting go drops the clutch.
    void handbrake(Engine& e, double dt, double brake, int ask, bool autoShift, int style) {
        v = std::max(0.0, v - dt * (0.4 + gravity() * road.slope + 7 * brake * std::min(1.0, 1.2 * road.grip()))); spin = 0; freeRevs(e, dt); launch = true;
        while (autoShift && gear > 1 && revsAt(gear) < shiftDown) to = --gear;
        const int next = gear + ask; if (ask && next >= 1 && next <= static_cast<int>(car.ratio.size()) && revsAt(next) < 1) change(e, next, style, 0.2);
    }
    void freeRevs(Engine& e, double dt) {
        const double low = idle * box.idleMul * (1 - 0.30 * std::min(1.0, box.dry + 0.8 * e.sparkOut + 0.4 * (stumble > 0))) + 0.10 * box.tug; pull *= box.gasMul * box.power;
        gas += (pull - gas) * dt / 0.05; lastPull = 0; lashT = 0;
        if (cut) rr -= dt * 1.2; else if (pull > 0.02) rr += dt * up * pull * std::max(0.0, 1.05 - rr * 0.55) * smooth01((1.03 - rr) / 0.05);
        if (pull <= 0.02 && flare <= 0) rr -= (rr - low) * dt / (rr > low ? down : 0.25);
    }

    // Like a test bench: the revs stay where they are put, whatever the gas does. The gas then only sets how hard the engine works.
    void holdRevs(Engine& e, double dt, double brake, bool neutral, int ask, int style, double want) {
        const double low = idle * box.idleMul; rr += (low + (clampd(want, low, 0.97) - low) * (1 - brake) + 0.012 * box.tug - rr) * dt / 0.35;
        gas += (pull * box.gasMul - gas) * dt / 0.04; spin = 0; bite += dt;
        if (neutral) { v = std::max(0.0, v - 3 * dt); return; }
        v = speedAt(gear, rr); slack(e, gas - (1 - gas) * rr * 0.35, dt); const int next = gear + ask;
        if (ask && next >= 1 && next <= static_cast<int>(car.ratio.size())) change(e, next, style, 0.3 + 0.7 * pull);
    }

    void inGear(Engine& e, double dt, double brake, int ask, bool autoShift, int style, bool hard) {
        const int top = static_cast<int>(car.ratio.size()); double g = pull;
        if (launch && shiftT <= 0) { launch = false; bite = 0; spin = pull > 0.1 ? std::max(0.0, 0.7 * (speedAt(gear, rr) - v)) : 0; }
        if (shiftT > 0) {
            shiftT -= dt; g = to < gear ? 0.55 * (shiftT < shiftLen * 0.6) : style == 2 ? pull : 0;
            const double aim = revsAt(to); rr += (aim + (style ? 0.035 : 0) - rr) * dt / (shiftLen * (style == 2 ? 0.30 : style ? 0.38 : 0.30));
            if (shiftT <= 0) { gear = to; bite = 0; }
            v = std::max(0.0, v - (0.4 + 0.0006 * v * v + 7 * brake * std::min(1.0, 1.2 * road.grip())) * dt); spin = std::max(0.0, spin - dt * (4 + 14 * rr)); lastPull = 0;
        } else {
            double tq = car.torque * (1.05 - 1.1 * (rr - .62) * (rr - .62) * (rr > .62 ? 1.6 : 1)); if (e.spec.blown == Blown::Turbo) tq *= 0.45 + 0.55 * e.turbo;
            if (cut) tq = -0.35 * car.torque; else if (!hard) tq *= smooth01((1.0 - rr) / 0.055);
            if (MK.starve > 0) tq *= 1 - 0.8 * clampd(MK.starve * e.thirst, 0, 1);
            tq *= box.power * box.gasMul * (1 + 0.8 * box.tug);
            // What the tyres cannot hold spins them: on snow, in mud, and in the air. Pull above 1 only goes as far as they hold.
            // With the driven wheels off the ground the engine only has the wheels to turn: it races to the limiter, and the gearbox waits for the landing.
            looseT = road.on() && road.load[0] < .05 ? looseT + dt : 0; const bool loose = looseT > .04;
            const double k = car.ratio[gear - 1], force = gas * tq * k * car.fin / car.radius * 0.86, held = car.mass * gravity() * 0.85 * std::min(1.0, 1.15 * road.grip()) * (road.on() ? clampd(road.load[0], 0, 1.4) : 1), heavy = (120 + 60 * k * k) * (loose ? .25 : 1), want = strong == 1 || force <= 0 ? force : std::max(std::min(force * strong, .98 * held), force * std::min(1.0, strong));
            const double F = spin > 0.02 ? std::min(held, want + heavy * spin / dt) : std::min(want, held);
            // On loose ground a spinning wheel digs in, which holds it back more the faster it spins.
            const double dig = 0.3 * (1 - std::min(1.0, 1.15 * road.grip()));
            spin = clampd(spin + dt * (want - F * (1 + dig * spin)) / heavy - (spin > 0.02 && gas < 0.05 ? dt * (4 + 14 * rr) * (loose ? 3 : 1) : 0), 0, 60); spinT = spin > 1.5 && !loose ? spinT + dt : 0;
            const double hold = road.on() ? clampd(road.load[0], 0, 1) : 1, slow = hold * (1 - gas) * rr * 1300 * assist * k * car.mass / 1700;
            // At walking pace a hill takes at most part of the pull, so a car that stopped on it always gets away again.
            const double inert = car.mass * (1 + .025 * k * k); double climb = gravity() * road.slope * hold; if (F > 0) climb = std::min(climb, F / inert * (.6 + .4 * v * v / 12));
            v = std::max(0.0, v + dt * ((F - .42 * v * v - 180 * (v > .1) - slow) / inert - (climb + 9.81 * road.drag() * hold * std::min(1.0, v)) - 7 * brake * std::min(1.0, 1.2 * road.grip()) * hold));
            slack(e, gas * tq / car.torque - (1 - gas) * rr * 0.35, dt);
            bite += dt; const double tw = revsAt(gear); const bool slipping = gear == 1 && tw < 0.42; const double calm = idle * box.idleMul, aim = std::max(tw, slipping && pull > 0 ? calm + std::max(0.0, 0.42 - calm) * pull : calm);
            const double shake = (style ? .012 : .004) * std::exp(-bite / .16) * std::sin(2 * PI * 8.5 * bite) * (gear < 4 ? 1.4 - .2 * gear : .6);
            rr += (aim + shake + 0.03 * box.tug - rr) * dt / (bite < .12 ? .03 : slipping ? .12 : .012);
            if (cut) rr -= 0.10 * dt;
            const bool idleUp = autoShift && !loose && pull > 0.1 && rr > shiftUp + wobbleUp && (spin <= 1.5 || (spinT > .8 && gear < top && rolling(gear + 1) > shiftDown + .02)), idleDown = autoShift && !loose && gear > 1 && bite > 0.5 && (spin > 1.5 ? std::min(rr, rolling(gear) + .08) : rr) < (brake > 0 ? std::max(shiftDown, std::min(0.52, shiftUp - .2)) : shiftDown) && revsAt(gear - 1) < shiftUp - .06;
            if ((ask > 0 || idleUp) && gear < top) change(e, gear + 1, style, 0.3 + 0.7 * pull);
            else if ((ask < 0 || idleDown) && gear > 1 && revsAt(gear - 1) < 1.0) change(e, gear - 1, style, 0.35);
        }
        gas += (g - gas) * dt / (g < gas && !style ? .012 : .04);
    }
    // The pull on the gears changes direction: they cross the slack and hit the other side.
    void slack(Engine& e, double now, double dt) {
        if (v > 1 && bite > 0.2 && now * lastPull < 0) lashT = 0.22;
        if (now != 0) lastPull = now;
        if (lashT > 0) { lashT -= dt; if (std::fabs(now) > 0.12) { lashT = 0; e.slack.hit((0.35 + 0.65 * clampd(std::fabs(now) / 0.5, 0, 1)) * clampd(1.35 - 0.12 * gear, 0.5, 1.3)); } }
    }
    void change(Engine& e, int next, int style, double load) { to = next; e.changeGear(style, to, load, shiftLen); shiftT = shiftLen; wobbleUp = 0.012 * r.bi(); }
};
