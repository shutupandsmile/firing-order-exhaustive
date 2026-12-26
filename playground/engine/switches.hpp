// Turns the page's switches (sw.*) and sliders (am.*) into the values the simulator reads.
// Where a later round replaced an earlier version, the newest one that is on wins.
#pragma once
#include <map>
#include <string>

using Settings = std::map<std::string, double>;

static void applySwitches(const Settings& s) {
    const auto on = [&](const char* k) { const auto i = s.find(std::string("sw.") + k); return i != s.end() && i->second > 0; };
    const auto am = [&](const char* k) { const auto i = s.find(std::string("am.") + k); return i == s.end() ? 1.0 : i->second; };
    const bool pulse = on("pulse"), less = on("less");
    // round 1
    MK.pops8 = on("pops8"); MK.pops = on("pops") || on("pops8") ? am("pops") : 0;
    MK.grow = on("growl") ? am("growl") : 0;
    // round 2
    MK.life = on("uneven") ? am("uneven") : 0;
    MK.wobl = on("wobble") ? am("uneven") : 0;
    MK.open = on("throat"); MK.rich = on("blower");
    MK.whine = on("blower") ? am("whine") : 0;
    MK.agc = on("loud") ? 0.46 : 0.55;
    MK.noise = on("rasp") ? am("rasp") * (pulse ? 0.26 : less ? 0.15 : 1.0) : 0;
    // round 3
    MK.clean = on("clean"); MK.calm = on("calm"); MK.lift = on("lift"); MK.blowLift = on("blowlift");
    MK.thin = on("thin"); MK.kickOn = on("kick"); MK.kick = 0.42 * am("kick"); MK.spool = am("spool");
    // hiss, rounds 5 and 6
    MK.puls = pulse;
    MK.hiss = am("hiss") * (pulse ? 0.26 : less ? 0.30 : 1.0);
    MK.jet = am("hiss") * (pulse || less ? 0.4 : 1.0);
    MK.rush = on("rush") ? am("hiss") * (pulse ? 0.156 : less ? 0.18 : 1.0) : 0;
    // turbo valve
    MK.fv = on("flutter8") ? 8 : on("flutter6") ? 6 : on("flutter5") ? 5 : on("flutter4") ? 4 : on("flutter2") ? 2 : on("flutter1") ? 1 : 0;
    MK.bv = on("blowoff8") ? 8 : on("blowoff6") ? 6 : on("blowoff3") ? 3 : 0;
    MK.flut = am("flut"); MK.rate = am("rate"); MK.len = am("len"); MK.pitch = am("pitch");
    MK.breath = am("breath"); MK.blen = am("blen"); MK.bpitch = am("bpitch");
    // gearbox
    MK.sv = on("shifter5") ? 5 : on("shifter4") ? 4 : 0;
    MK.box = MK.sv == 5 ? am("box") : 0; MK.box4 = MK.sv == 4 ? am("box") : 0;
    MK.gw = on("gearwhine") ? am("gw") : 0; MK.fill = on("fill") ? am("fill") : 0;
    // round 6
    MK.soft = on("softblow"); MK.blowNoise = on("softblow") ? 0.9 : less ? 0.25 : 0.6; MK.blowGain = on("softblow") ? 1.9 : 4.2;
    MK.mech = on("mech") ? am("mech") : 0; MK.tone = on("tone") ? am("tone") : 0; MK.turb = on("turb");
    MK.dist = am("dist");
    // round 8
    MK.whistle8 = on("whistle8"); MK.blower8 = on("blower8"); MK.tone8 = am("tone"); MK.whine8 = am("whine"); MK.hiss8 = am("hiss");
    MK.drone8 = on("drone8") ? am("drone") : 0; MK.diesel8 = on("diesel8") ? am("knock") : 0; MK.lash = on("lash8") ? am("lash") : 0; MK.starve = on("starve8") ? am("starve") : 0;
    // round 7: wear, one slider over all of it
    const double wear = am("wear");
    MK.beat = on("beat") ? wear : 0; MK.miss = on("miss") ? 0.05 * wear * am("miss") : 0; MK.leak = on("leak") ? wear : 0;
    MK.rattle = on("rattle") ? wear * am("rattle") : 0; MK.tick = on("tick") ? wear * am("rattle") : 0; MK.belt = on("belt") ? wear * am("rattle") : 0;
    MK.dust = on("dust") ? std::min(1.0, am("dust")) : 0; MK.gamepop = on("gamepop") ? am("gamepop") : 0;
    // round 10: steady sounds from games
    MK.revwhine = on("revwhine") ? am("rw") : 0; MK.hum = on("hum") ? am("hum") : 0;
    // round 9: the shitbox. Damage makes all of it worse.
    const double hurt = on("hurt") ? am("hurt") : 0, worse = 1 + hurt; const auto fault = [&](const char* k) { return on(k) ? std::min(3.0, am(k) * worse) : 0.0; };
    MK.mounts = fault("mounts"); MK.floor = fault("floor"); MK.slosh = on("slosh") ? std::min(2.0, am("slosh")) : 0; MK.wires = fault("wires"); MK.junk = fault("junk"); MK.thump = fault("thump");
    MK.badstart = fault("badstart"); MK.cold = fault("cold"); MK.wet = fault("wet"); MK.tyres = on("tyres") ? am("tyres") : 0;
    if (on("junk")) MK.rattle = 0;                      // rattles come from bumps now, not from revs
    if (hurt > 0) { MK.miss = std::max(MK.miss, .07 * hurt); MK.leak = std::max(MK.leak, .8 * hurt); MK.beat = std::max(MK.beat, .8 * hurt); }
}
