// FUMES engines, remade with this simulator. No recordings and no game code: the cylinder count, firing order, revs and the
// uneven strength of each cylinder follow what the game's own engine setups describe; the exhausts are tuned by measurement.
// Included by engine/pack.hpp, which explains the fields.
#pragma once

static const std::vector<PackEngine>& packEngines() {
    static const std::vector<PackEngine> list = [] {
        std::vector<PackEngine> v;
        const auto add = [&](const char* id, const char* name, const char* cars, double idle, double redline, std::array<double, 5> voice, double level, Thump pop, std::vector<std::array<double, 2>> pistons, HumSpec hum, const std::function<void(EngineSpec&)>& f) {
            EngineSpec s; s.name = std::string("FUMES ") + name; s.idle = idle; s.redline = redline; s.gears = 5; s.vmax = redline < 3000 ? 110 : 170; s.mass = 1300; s.shiftTime = .3; s.burnVar = .09; s.exNoise = .6; s.crackle = .5; s.inLevel = .25; s.mechLevel = .25; s.block = {{700, 1500, 2900}};
            f(s); v.push_back({id, cars, voice, level, pop, pistons, hum, s});
        };
        // The hum under the engine: its loudness, for diesels also how loud the whir is and how deep the whine starts.
        const auto light = [](double level) { HumSpec h; h.level = level; return h; };
        const auto heavy = [](double level, double whir, double low) {
            HumSpec h; h.level = level; h.whine = 6; h.whir = whir; h.low = low;
            h.gears = {{27, -13, 0}, {55, -2.5, 0}, {62, -9, 6}, {83, -9, 0}, {110, -14, 0}, {191, -13, 8}, {215, -16, 8}, {396, -14, 12}, {659, -14, 14}, {1300, -14, 1.5}, {2800, -15, 1.2}, {5000, -17, 1.2}, {9000, -25, 1}}; return h;
        };
        // Old cars with worn, wide mufflers: soft pipes swallow the top end, like the game's muffled pops.
        const auto old = [](double pipe, double muffler) { return std::vector<PipeSpec>{{1.5, pipe, 3500, .95}, {.55, muffler, 2000, .92}, {.6, pipe * .95, 4000, .96}}; };
        add("fumes:Inline4", "Inline-four", "Sabbath", 700, 6000, {-10.2, -5.5, -7.3, -9.2, -14.0}, 7.8, {102, 50, .35, 1100, 0}, {{1, -.5}, {1, 1}, {1, .5}, {1, -.25}}, light(-31.8), [&](EngineSpec& s) { s.cyl = layout(even(4), {0}, {.75, .42, .55, .70}); s.strength = {1, 1, 1, .9}; s.litres = 1.6; s.compression = 9; s.inertia = .14; s.headerDia = .038; s.exhaust = old(.048, .14); });
        add("fumes:Inline3", "Inline-three", "Caro, Cub, Flakwagon, Keybell, Warthog", 2000, 6000, {-14.0, -3.9, -4.3, -10.2, -14.0}, 7.8, {102, 50, .35, 1100, 0}, {{.4, .25}, {1, 0}, {.5, 1}}, light(-30.2), [&](EngineSpec& s) { s.cyl = layout(even(3), {0}, {.50, .62, .40}); s.strength = {.5, 1, .6}; s.litres = .9; s.compression = 8.5; s.inertia = .09; s.headerDia = .036; s.exhaust = old(.042, .12); });
        add("fumes:Boxer4", "Boxer-four", "Cricket", 2000, 7000, {-7.1, -9.0, -4.6, -14.0, -14.0}, 7.9, {102, 50, .35, 1100, 0}, {{1, .2}, {1, .2}, {1, -.25}, {1, -.25}}, light(-30.0), [&](EngineSpec& s) { s.cyl = layout(even(4), {0}, {.50, .55, 1.15, 1.25}); s.litres = 1.3; s.compression = 9; s.inertia = .11; s.headerDia = .038; s.exhaust = old(.046, .14); });
        add("fumes:Crossplane4", "Crossplane four", "Griffin", 1000, 8000, {-14.0, -7.2, -4.5, -12.9, -14.0}, 9.4, {102, 50, .35, 1100, 0}, {{1, -.3}, {1, 0}, {1, -.1}, {1, -.1}}, light(-29.9), [&](EngineSpec& s) { s.cyl = layout({0, 270, 540, 630}, {0}, {.60, .52, .56, .57}); s.litres = 1.4; s.compression = 10.5; s.inertia = .10; s.headerDia = .038; s.exhaust = old(.048, .13); });
        add("fumes:Inline5", "Inline-five", "", 1000, 7000, {-3.6, 4.5, -3.8, -1.5, -14.0}, -0.0, {60, 50, .22, 700, .05}, {{1, 1}, {.75, 0}, {.75, 0}, {1, 1}, {.75, 0}}, light(-28.1), [&](EngineSpec& s) { s.cyl = layout(even(5), {0}, {.42, .58, .62, .44, .60}); s.strength = {1, .8, .8, 1, .8}; s.litres = 2.2; s.compression = 9.5; s.inertia = .15; s.headerDia = .040; s.exhaust = old(.054, .15); });
        add("fumes:V6", "V6", "Beta", 1000, 8000, {-7.6, -3.9, -9.0, -6.0, -14.0}, 6.1, {102, 50, .35, 1100, 0}, {{1, .25}, {1, -.5}, {.5, .25}, {.75, -.5}, {.5, .25}, {.75, -.5}}, light(-27.8), [&](EngineSpec& s) { s.cyl = layout(even(6), {0, 1}, {.52, .72, .50, .75, .54, .70}); s.strength = {1, 1, .6, .8, .6, .8}; s.litres = 2.8; s.compression = 9.5; s.inertia = .16; s.headerDia = .040; s.exhaust = old(.052, .14); s.crossAfter = 0; s.crossMix = .3; });
        add("fumes:V8Classic", "V8 Classic", "Tartarus, Warhorse", 1000, 5000, {-9.6, -5.7, -7.0, -14.0, -14.0}, 9.5, {71, 38, .5, 2400, 0}, {{1, 1}, {1, -.5}, {1, 0}, {1, -.5}, {1, 0}, {1, -.5}, {1, 1}, {1, -.5}}, light(-30.0), [&](EngineSpec& s) { s.cyl = layout(even(8), {0, 1, 1, 0, 1, 0, 0, 1}, {.60, .98, .75, 1.02, .78, .95, .58, 1.05}); s.litres = 5.7; s.boreStroke = 1.12; s.compression = 8.8; s.inertia = .40; s.evo = 114; s.evc = 390; s.ivo = 332; s.ivc = 604; s.headerDia = .048; s.exhaust = old(.066, .16); s.crossAfter = 0; s.crossMix = .12; });
        add("fumes:V8Sport", "V8 Sport", "Polon", 2000, 8500, {-8.5, -10.3, -5.3, -14.0, -14.0}, 8.8, {102, 50, .35, 1100, 0}, {{.25, -.5}, {1, .5}, {1, -.5}, {1, .5}, {1, .5}, {.8, 0}, {.5, 0}, {1, .5}}, light(-31.3), [&](EngineSpec& s) { s.cyl = layout(even(8), {0, 1, 1, 0, 1, 0, 0, 1}, {.80, .45, .78, .47, .44, .62, .66, .46}); s.strength = {.5, 1, 1, 1, 1, .85, .65, 1}; s.litres = 4.0; s.boreStroke = 1.2; s.compression = 11; s.inertia = .19; s.headerDia = .042; s.exhaust = old(.060, .14); s.crossAfter = 0; s.crossMix = .25; });
        const auto diesel = [&](EngineSpec& s, double pipe) { s.diesel = true; s.compression = 18; s.boreStroke = .85; s.evo = 126; s.evc = 372; s.ivo = 348; s.ivc = 580; s.crackle = 0; s.mechLevel = .55; s.gearWhine = .3; s.headerDia = .042; s.exhaust = old(pipe, .20); s.block = {{620, 1400, 2700}}; };
        add("fumes:Diesel3", "Diesel three", "Jook", 900, 2500, {-14.0, 7.3, 0.0, 0.8, -14.0}, -1.5, {128, 95, .8, 1500, .1}, {{1, 0}, {.5, -.25}, {.75, .5}}, heavy(-29.6, 4, 1), [&](EngineSpec& s) { s.cyl = layout(even(3), {0}, {.50, .60, .42}); s.strength = {1, .6, .8}; s.litres = 2.4; s.inertia = .5; diesel(s, .058); });
        add("fumes:Diesel4", "Diesel four", "Unitrack", 800, 2500, {-14.0, 1.9, -2.9, -5.8, -14.0}, 2.7, {128, 95, .8, 1500, .1}, {{1, .25}, {.5, 0}, {.75, .5}, {.5, 0}}, heavy(-29.3, 4, 1), [&](EngineSpec& s) { s.cyl = layout(even(4), {0}, {.46, .54, .42, .55}); s.strength = {1, .6, .8, .6}; s.litres = 3.6; s.inertia = .7; diesel(s, .066); });
        add("fumes:Diesel60", "Diesel V6", "Lavetan, Scrapper, Transporter, bosses", 900, 2500, {-10.7, 5.2, 2.7, 0.6, -14.0}, -2.5, {128, 95, .8, 1500, .1}, {{1, .25}, {.75, 1}, {.75, 0}, {.75, .5}, {.75, 0}, {.75, .25}}, heavy(-29.8, 8, .5), [&](EngineSpec& s) { s.cyl = layout(even(6), {0, 1}, {.50, .44, .56, .48, .57, .52}); s.strength = {1, .8, .8, .8, .8, .8}; s.litres = 8; s.inertia = 1.6; diesel(s, .090); s.crossAfter = 0; s.crossMix = .3; s.mass = 4000; });
        return v;
    }();
    return list;
}
