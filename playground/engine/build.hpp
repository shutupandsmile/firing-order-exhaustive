// What the page can change about an engine: its size, revs and blower (b.*, needs a new engine), its gearing and its mix (live).
#pragma once
#include "switches.hpp"

static double pick(const Settings& s, const char* k, double normal, double lo, double hi) { const auto i = s.find(k); return i == s.end() ? normal : clampd(i->second, lo, hi); }

static EngineSpec applyBuild(EngineSpec s, const Settings& b) {
    s.litres = clampd(s.litres * pick(b, "b.litres", 1, .5, 2), .05, 40);
    s.redline = clampd(s.redline * pick(b, "b.redline", 1, .6, 1.5), 1200, 20000);
    s.idle = clampd(s.idle * pick(b, "b.idle", 1, .5, 1.8), 250, std::min(s.redline * .6, 5000.0));
    s.compression = clampd(s.compression * pick(b, "b.compression", 1, .6, 1.4), 4, 22);
    s.burnVar = clampd(s.burnVar * pick(b, "b.uneven", 1, 0, 2.5), 0, .25);
    s.evo = clampd(s.evo + pick(b, "b.timing", 0, -40, 40), 80, 170);
    s.headerDia = clampd(s.headerDia * pick(b, "b.pipes", 1, .5, 2), .015, .15);
    s.runnerLen = clampd(s.runnerLen * pick(b, "b.runner", 1, .5, 2), .05, 1.5);
    const int air = static_cast<int>(pick(b, "b.air", 0, 0, 3)), size = static_cast<int>(pick(b, "b.size", 0, 0, 4)), rotor = static_cast<int>(pick(b, "b.rotor", -1, -1, 2)), valve = static_cast<int>(pick(b, "b.valve", -1, -1, 2));
    if (air == 1) { s.blown = Blown::None; s.boostBar = 0; s.bov = Valve::None; }
    if (air == 2 && s.blown != Blown::Turbo) { s.blown = Blown::Turbo; s.boostBar = 1.1; s.spool = 1; s.whistle = 1.2; s.bov = Valve::BlowOff; }
    if (air == 3 && s.blown != Blown::Roots) { s.blown = Blown::Roots; s.boostBar = .8; s.whistle = 1.3; s.bov = Valve::None; }
    if (s.blown == Blown::None) return s;
    s.boostBar = clampd(s.boostBar * pick(b, "b.boost", 1, .2, 2), .1, 3.5);
    if (s.blown == Blown::Roots) { if (rotor >= 0) s.rotor = rotor; return s; }
    if (valve >= 0) s.bov = valve == 1 ? Valve::BlowOff : valve == 2 ? Valve::Flutter : Valve::None;
    if (size == 1) { s.wheelSize = .72; s.spool *= .55; s.boostBar *= .85; }
    if (size == 3) { s.wheelSize = 1.45; s.spool *= 1.7; s.boostBar *= 1.15; }
    if (size == 4) { s.turbos = 2; s.spool *= .7; }
    return s;
}

struct Gearing { int gears = 0; double ratio[10]{}, fin = 0, up = .93, down = .33, pull = 1; };

static Gearing readGearing(const Settings& s, const std::string& list) {
    Gearing g; std::istringstream in(list); std::string one;
    while (g.gears < 10 && std::getline(in, one, ',')) { const double r = std::atof(one.c_str()); if (std::isfinite(r) && r > .02 && r < 60) g.ratio[g.gears++] = r; }
    g.fin = pick(s, "g.fin", 0, 0, 40); g.up = pick(s, "g.up", .93, .4, .985); g.down = std::min(g.up - .1, pick(s, "g.down", .33, .12, .8)); g.pull = pick(s, "g.pull", 1, .5, 10); return g;
}

// 0 to 100 % scales the engine's own value; above that it climbs to `top` times it, or by `least` for engines that have none.
static double slide(double own, double s, double top, double least, double cap) { return s <= 1 ? own * s : std::min(std::max(own, cap), own + (s - 1) * std::max(own * (top - 1), least)); }

static void applyMix(Engine& e, const EngineSpec& own, const Settings& m, int mic) {
    const double near2 = mic == 3 ? 2 : 1;
    e.spec.crackle = slide(own.crackle, pick(m, "mx.crackle", 1, 0, 2), 4, 1.5, 3.5);
    e.setRasp(std::max(.05, slide(own.steep, pick(m, "mx.edge", 1, 0, 2), 10, 0, 12)));
    e.spec.exLevel = slide(own.exLevel, pick(m, "mx.exhaust", 1, 0, 2), 2, 0, 4);
    e.spec.inLevel = slide(own.inLevel, pick(m, "mx.intake", 1, 0, 2), 5 * near2, 1.2 * near2, 4 * near2);
    e.spec.mechLevel = slide(own.mechLevel, pick(m, "mx.mech", 1, 0, 2), 6 * near2, .8 * near2, 4 * near2);
    const double blow = pick(m, "mx.blow", 1, 0, 2);
    e.spec.whistle = slide(own.whistle, blow, 4, 0, 6); e.surgeLevel = slide(1, blow, 2.5, 0, 2.5);
}
