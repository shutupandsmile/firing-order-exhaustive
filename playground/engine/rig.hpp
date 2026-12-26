// One car: an engine, its microphone and its driver, plus everything the page can change while it runs.
#pragma once
#include "drive.hpp"
#include "eq.hpp"
#include "pack.hpp"
#include "small.hpp"

constexpr int SLICE = 64;
using Tuning = decltype(MK);

// What a rig is built from: anything here that changes needs a new engine.
struct Choice { std::string engine; int valve = -1; Settings build; bool operator==(const Choice& o) const { return engine == o.engine && valve == o.valve && build == o.build; } };
// What can change under a running engine.
struct Live { Tuning tuning{}; Gearing gearing; Settings mix; RoadPlan road; std::array<double, Equalizer::BANDS> eq{}; };

struct Rig {
    Choice choice; EngineSpec spec; std::unique_ptr<Engine> engine; Studio studio; Driver driver; Equalizer voice, eq; Hum hum;

    void apply(const Live& l, int mic) {
        studio.mic = mic; applyMix(*engine, spec, l.mix, mic);
        driver.setGearing(l.gearing); driver.road.aim(l.road); for (int b = 0; b < Equalizer::BANDS; ++b) eq.want[b] = l.eq[b];
    }
    void slice(Pedals& p, float* out, double fade0, double fade1) {
        driver.run(*engine, p, SLICE / double(RATE)); studio.render(*engine, out, SLICE, fade0, fade1);
        // The fixed voice comes first and the hum after it; the page's equalizer works on everything together.
        voice.run(out, SLICE, false); const double red = engine->spec.redline, idle = engine->spec.idle, volume = studio.volume;
        const bool humming = hum.run(out, SLICE, (engine->rpm() - idle) / (red - idle), driver.gas, engine->shifter.gear, driver.state == Driver::RUN, volume * fade0, volume * fade1);
        eq.run(out, SLICE, true, humming || voice.level != 1);
    }
};

static const std::vector<EngineSpec>& stockEngines() { static const std::vector<EngineSpec> engines = makeEngines(); return engines; }

// valve: 0 none, 1 blow-off, 2 flutter, below 0 keeps the engine's own.
static std::unique_ptr<Rig> buildRig(const Choice& want, unsigned seed) {
    MK = Tuning{}; MK.seed = seed; const std::string& id = want.engine; auto rig = std::make_unique<Rig>(); rig->choice = want; EngineSpec s = stockEngines()[0]; const PackEngine* made = nullptr;
    if (id == "agg") { s.crossMix = .08; s.steep += .40; s.burnVar += .05; s.exNoise *= 1.7; s.crackle = .6; }
    else if (id.find(':') != std::string::npos) { for (const auto& f : packEngines()) if (id == f.id) { s = f.spec; std::copy(f.voice.begin(), f.voice.end(), rig->voice.want); rig->voice.level = std::pow(10, f.level / 20); rig->hum.spec = f.hum; made = &f; } }
    else if (std::isalpha(static_cast<unsigned char>(id[0]))) { for (const auto& f : smallEngines()) if (id == f.id) s = f.spec; }
    else { const int i = std::atoi(id.c_str()); if (i >= 0 && i < static_cast<int>(stockEngines().size())) s = stockEngines()[i]; }
    if (want.valve >= 0 && s.blown == Blown::Turbo) s.bov = want.valve == 1 ? Valve::BlowOff : want.valve == 2 ? Valve::Flutter : Valve::None;
    const size_t n = s.cyl.size(); Thump pop = s.diesel ? Thump{128, 90, .8, 1500, .1} : n >= 8 ? Thump{74, 40, .5, 2200, 0} : Thump{102, 50, .35, 1100, 0}; std::vector<std::array<double, 2>> pistons; for (size_t i = 0; i < n; ++i) pistons.push_back({i % 2 ? .8 : 1, .25 * std::sin(2.4 * i)});
    const EngineSpec stock = s; s = applyBuild(s, want.build); rig->spec = s; rig->engine = std::make_unique<Engine>(s, true);
    if (made) { pop = made->pop; pistons = made->pistons; } for (unsigned take = 0; take < 5; ++take) rig->engine->wear.pop.push_back(makeThump(pop, take)); rig->engine->wear.pistons = pistons;
    rig->studio.mic = 3; rig->studio.nearShare = 0.15; rig->driver.reset(*rig->engine, stock);
    rig->voice.settle(); rig->eq.settle();
    return rig;
}

// Reads the page's message: one "key=value" per line. Its settings always come complete, its pedals one at a time.
struct Message {
    Choice want; Live live; Settings all; bool complete = false, restart = false;

    explicit Message(const std::string& body, const Choice& current) : want(current) {
        std::istringstream in(body); std::string line, ratios; Settings build;
        while (std::getline(in, line)) {
            const size_t eq = line.find('='); if (eq == std::string::npos) continue;
            const std::string k = line.substr(0, eq), v = line.substr(eq + 1); double x = std::atof(v.c_str()); if (!std::isfinite(x)) x = 0;
            if (!k.rfind("sw.", 0) || !k.rfind("am.", 0)) { x = clampd(x, 0, 4); complete = true; }
            if (k == "engine") want.engine = v; else if (k == "ratios") ratios = v; else if (k == "valve") want.valve = static_cast<int>(clampd(x, -1, 2)); else if (k == "restart") restart = true;
            else if (!k.rfind("b.", 0)) build[k] = x; else all[k] = x;
        }
        if (!complete) return;
        want.build = build; live.gearing = readGearing(all, ratios); live.mix = all; live.road = readRoad(all); for (int b = 0; b < Equalizer::BANDS; ++b) live.eq[b] = pick(all, ("eq." + std::to_string(b)).c_str(), 0, -15, 15);
    }
    Tuning tune(unsigned seed) const { MK = Tuning{}; MK.seed = seed; applySwitches(all); return MK; }
};
