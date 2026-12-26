// Small, rough engines from Firing Order and its forks (all MIT licensed). `by` names who made each one.
// Four of them drive a small car here instead of what they came from; that changes only weight, gears and top speed.
#pragma once
#include "play.hpp"

struct SmallEngine { const char *id, *by; EngineSpec spec; };

static const std::vector<SmallEngine>& smallEngines() {
    static const std::vector<SmallEngine> list = [] {
        std::vector<SmallEngine> l;
        const auto add = [&](const char* id, const char* by, const char* name, const char* blurb, auto fill) { EngineSpec s; s.name = name; s.blurb = blurb; fill(s); l.push_back({id, by, s}); };

        add("aircooled", "Roman Pushkin", "Air-cooled Flat-four", "1.6 L, putters and clatters", [](EngineSpec& s) {
            // Two cylinders reach the muffler through the heat exchangers, the other two directly.
            s.cyl = layout(even(4), {0}, {0.85, 0.25, 0.88, 0.23});
            s.litres = 1.584; s.boreStroke = 1.24; s.compression = 7.5; s.rodRatio = 1.99; s.idle = 850; s.redline = 4800; s.inertia = 0.13;
            s.breath = 0.70; s.evo = 135.5; s.evc = 364; s.ivo = 352.5; s.ivc = 577; s.burnDur = 62; s.burnVar = 0.25; s.friction = 1.8;
            s.headerDia = 0.034; s.exhaust = {{0.50, 0.130, 2600, 0.93}, {0.22, 0.040, 8000, 0.97}};
            s.steep = 0.9; s.crackle = 0.12; s.runnerLen = 0.28; s.plenum = 0.6; s.ductLen = 0.25; s.inLevel = 0.30; s.mechLevel = 0.32; s.gearWhine = 0.3;
            s.mass = 1350; s.vmax = 132; s.gears = 4; s.spread = 4.63; s.shiftTime = 0.40; s.block = {{950, 2100, 3900}}; s.grip = 0.65;
        });
        add("fartcan", "mamanakis", "Fart Can Four", "1.6 L economy car, no cat, coffee can muffler", [](EngineSpec& s) {
            s.cyl = layout(even(4), {0}, {0.45, 0.52, 0.48, 0.55});
            s.litres = 1.6; s.boreStroke = 0.83; s.compression = 9.6; s.idle = 760; s.redline = 7200; s.inertia = 0.085;
            s.evo = 122; s.evc = 380; s.ivo = 342; s.ivc = 598; s.burnVar = 0.06; s.headerDia = 0.038;
            s.exhaust = {{2.2, 0.058, 12000, 0.985}, {0.42, 0.135, 9500, 0.98}, {0.18, 0.102, 14000, 0.99}};
            s.steep = 1.45; s.exNoise = 1.35; s.crackle = 0.75; s.inLevel = 0.55;
            s.mass = 1080; s.vmax = 195; s.gears = 5; s.spread = 3.5; s.shiftTime = 0.25; s.grip = 0.60;
        });
        add("flathead", "au12", "Antique Flathead Four", "2.9 L, 20 horsepower, two gears", [](EngineSpec& s) {
            s.cyl = layout(even(4), {0}, {0.30, 0.24, 0.26, 0.20});
            s.litres = 2.9; s.boreStroke = 0.94; s.compression = 4.0; s.idle = 420; s.redline = 1900; s.inertia = 1.2; s.breath = 0.55;
            s.evo = 134; s.evc = 366; s.ivo = 356; s.ivc = 564; s.burnVar = 0.14; s.friction = 0.8; s.headerDia = 0.036;
            s.exhaust = {{0.40, 0.040, 7000, 0.97}, {1.2, 0.040, 7000, 0.97}, {0.42, 0.120, 3600, 0.94}, {0.25, 0.030, 9000, 0.98}};
            s.steep = 0.8; s.crackle = 0.25; s.inLevel = 0.25; s.mechLevel = 0.45;
            s.mass = 750; s.vmax = 72; s.gears = 2; s.customRatios = {2.75, 1}; s.shiftTime = 0.5; s.grip = 0.45; s.squeal = 0; s.pedalTime = 0.4; s.block = {{560, 1300, 2600}};
        });
        add("tractor", "au12", "Two-popper Tractor", "2.9 L twin, pop-pop and a long rest", [](EngineSpec& s) {
            // Both cylinders fire within half a turn, then nothing for one and a half.
            s.cyl = layout({0, 180}, {0}, {0.30, 0.42});
            s.litres = 2.87; s.boreStroke = 0.82; s.compression = 5.5; s.idle = 420; s.redline = 1350; s.inertia = 3.4; s.breath = 0.8;
            s.evo = 128; s.evc = 372; s.ivo = 350; s.ivc = 572; s.burnVar = 0.12; s.friction = 0.9; s.headerDia = 0.050;
            s.exhaust = {{0.25, 0.060, 8000, 0.98}, {0.50, 0.100, 4500, 0.95}, {0.45, 0.058, 9000, 0.98}};
            s.steep = 1.0; s.exNoise = 1.3; s.crackle = 0.1; s.plenum = 2; s.inLevel = 0.25; s.mechLevel = 0.30;
            s.mass = 1400; s.vmax = 45; s.gears = 4; s.spread = 3.6; s.shiftTime = 0.6; s.grip = 0.6; s.squeal = 0; s.pedalTime = 0.6; s.block = {{480, 1100, 2300}};
        });
        add("smoker", "deoviron3d", "Two-stroke Triple", "750 cc, blue smoke included", [](EngineSpec& s) {
            s.kind = Kind::TwoStroke; s.cyl = layout({0, 120, 240}, {0, 1, 2}, {0.16, 0.18, 0.17});
            s.litres = 0.75; s.boreStroke = 1.16; s.compression = 7.5; s.idle = 1200; s.redline = 7500; s.inertia = 0.045;
            s.breath = 1.5; s.evo = 84; s.ivo = 112; s.burnVar = 0.065; s.burnDur = 48; s.friction = 1.6; s.headerDia = 0.042;
            s.exhaust = {{0.22, 0.050, 12000, 0.99}, {0.18, 0.075, 12000, 0.99}, {0.20, 0.105, 12000, 0.99}, {0.10, 0.060, 12000, 0.99}, {0.20, 0.028, 12000, 0.98}, {0.20, 0.040, 7500, 0.96}};
            s.steep = 1.3; s.crackle = 0.3; s.runnerLen = 0.13; s.plenum = 0.8; s.ductLen = 0.28; s.inLevel = 0.49; s.mechLevel = 0.30; s.airHz = 7500; s.exNoise = 1.83;
            s.mass = 850; s.vmax = 135; s.gears = 4; s.spread = 3.6; s.shiftTime = 0.35; s.block = {{1200, 2600, 4800}}; s.grip = 0.65;
        });
        add("flattwin", "deoviron3d", "Air-cooled Flat Twin", "1.2 L, two cylinders and a lot of shaking", [](EngineSpec& s) {
            s.cyl = layout({0, 360}, {0, 1}, {0.45, 0.50});
            s.litres = 1.17; s.boreStroke = 1.38; s.compression = 12; s.idle = 1100; s.redline = 7500; s.inertia = 0.09; s.breath = 1.1;
            s.evo = 120; s.evc = 384; s.ivo = 338; s.ivc = 602; s.burnVar = 0.05; s.headerDia = 0.045;
            s.exhaust = {{0.70, 0.055, 9000, 0.97}, {0.30, 0.110, 4000, 0.94}, {0.35, 0.050, 9000, 0.97}};
            s.steep = 1.2; s.crackle = 0.45; s.inLevel = 0.60; s.mechLevel = 0.42; s.airHz = 6608; s.exNoise = 1.77; s.ductLen = 0.30;
            s.mass = 650; s.vmax = 125; s.gears = 4; s.spread = 3.6; s.shiftTime = 0.35; s.block = {{900, 2000, 4000}}; s.grip = 0.6; s.squeal = 0.7;
        });
        add("oldbike", "deoviron3d", "Old Air-cooled Four", "750 cc out of a 1969 motorbike", [](EngineSpec& s) {
            s.cyl = layout(even(4), {0}, {0.55, 0.58, 0.58, 0.55});
            s.litres = 0.75; s.boreStroke = 0.97; s.compression = 9.0; s.idle = 1000; s.redline = 8500; s.inertia = 0.035; s.breath = 1.05;
            s.evo = 124; s.evc = 378; s.ivo = 344; s.ivc = 596; s.burnVar = 0.06; s.friction = 1.3; s.headerDia = 0.034;
            s.exhaust = {{0.75, 0.045, 11000, 0.98}, {0.30, 0.070, 6000, 0.96}, {0.08, 0.045, 11000, 0.99}};
            s.steep = 1.2; s.crackle = 0.3; s.runnerLen = 0.14; s.plenum = 1.2; s.ductLen = 0.26; s.inLevel = 0.59; s.mechLevel = 0.35; s.airHz = 7411; s.exNoise = 1.85;
            s.mass = 600; s.vmax = 140; s.gears = 5; s.spread = 3.6; s.shiftTime = 0.25; s.block = {{1100, 2400, 4500}}; s.grip = 0.65; s.squeal = 0.6;
        });
        add("monster", "rftek", "Dry-clutch V-twin", "904 cc motorbike, the clutch rattles at idle", [](EngineSpec& s) {
            // 90 degrees, one shared crankpin: firing gaps of 270 and 450 degrees.
            s.cyl = layout({0, 270}, {0, 1}, {0.55, 0.72});
            s.litres = 0.904; s.boreStroke = 1.353; s.compression = 9.2; s.idle = 1200; s.redline = 9000; s.inertia = 0.055;
            s.breath = 1.8; s.friction = 0.6; s.evo = 122; s.evc = 380; s.ivo = 340; s.ivc = 592; s.burnVar = 0.07; s.burnDur = 60; s.headerDia = 0.0375;
            s.exhaust = {{0.55, 0.0375, 11000, 0.98}, {0.42, 0.095, 6500, 0.95}, {0.08, 0.042, 12000, 0.99}};
            s.crossAfter = 0; s.crossMix = 0.40; s.steep = 1.25; s.exNoise = 1.2; s.crackle = 0.40;
            s.runnerLen = 0.18; s.plenum = 0.8; s.ductLen = 0.18; s.inLevel = 0.45; s.mechLevel = 0.28; s.dryClutch = 0.4;
            s.mass = 280; s.vmax = 208; s.gears = 6; s.spread = 2.9; s.shiftTime = 0.14; s.block = {{950, 2100, 4100}}; s.grip = 0.95; s.squeal = 0.7; s.pedalTime = 0.14;
        });
        add("duke", "Roque", "Offset-crank Twin", "799 cc motorbike, a V-twin beat from an inline twin", [](EngineSpec& s) {
            // Crankpins 75 degrees apart give firing gaps of 285 and 435 degrees.
            s.cyl = layout({0, 285}, {0, 0}, {0.42, 0.50});
            s.litres = 0.799; s.boreStroke = 1.34; s.compression = 12.7; s.rodRatio = 1.9; s.idle = 1400; s.redline = 10000; s.inertia = 0.045;
            s.breath = 1.2; s.evo = 118; s.evc = 386; s.ivo = 334; s.ivc = 606; s.friction = 1.3; s.burnVar = 0.035; s.headerDia = 0.041;
            s.exhaust = {{0.48, 0.046, 11500, 0.985}, {0.36, 0.088, 5000, 0.93}, {0.14, 0.050, 10500, 0.97}};
            s.steep = 1.18; s.exNoise = 0.92; s.crackle = 0.22; s.runnerLen = 0.17; s.plenum = 1.8; s.ductLen = 0.32; s.inLevel = 0.43; s.mechLevel = 0.17; s.gearWhine = 0.08;
            s.mass = 189; s.vmax = 230; s.gears = 6; s.spread = 2.7; s.shiftTime = 0.07; s.block = {{950, 2100, 4100}}; s.grip = 0.95; s.squeal = 0.7; s.pedalTime = 0.13;
        });
        return l;
    }();
    return list;
}
