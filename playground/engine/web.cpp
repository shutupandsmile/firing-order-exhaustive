// The engine as one WebAssembly module. engine-worker.js calls the exported functions; everything runs on that one worker.
// The page is the source of truth: it sends every switch and slider, this program only plays them.
#include <array>
#include <atomic>
#include <cstring>
#include <memory>
#include <sstream>
#include "play.hpp"
#include "export.hpp"
#define EXPORT(name) extern "C" __attribute__((export_name(#name)))

constexpr int GROUND = 240, MOST = 4096;     // ground heights sent to the page, frames per fill() at most

// Everything that plays now. A new engine is only built once the old one has faded out, so the pause falls in silence.
struct Player {
    std::unique_ptr<Rig> rig; Live live; Pedals pedals; Choice current; int mic = 3; bool fresh = false, swap = false; double volume = .7, fade = 0, meter = 0; unsigned seed = 1;

    void set(const std::string& body) {
        Message m(body, current); Pedals& p = pedals; double x = 0; const auto has = [&](const char* k) { const auto i = m.all.find(k); if (i == m.all.end()) return false; x = i->second; return true; };
        if (has("seed")) seed = static_cast<unsigned>(clampd(x, 0, 4e9));
        if (has("gas")) p.gas = clampd(x, 0, 1); if (has("hold")) p.hold = clampd(x, 0, 1); if (has("brake")) p.brake = clampd(x, 0, 1); if (has("hand")) p.hand = x > 0; if (has("revs")) p.revs = std::max(0.0, x); if (has("load")) p.load = clampd(x, 0, 1); if (has("shift")) p.shift = x > 0 ? 1 : -1;
        if (has("style")) p.style = static_cast<int>(clampd(x, 0, 2)); if (has("auto")) p.autoShift = x > 0; if (has("neutral")) p.neutral = x > 0; if (has("demo")) p.demo = x > 0; if (has("hard")) p.hardLimit = x > 0;
        if (has("mic")) { mic = static_cast<int>(clampd(x, 0, 3)); fresh = true; } if (has("volume")) volume = clampd(x, 0, 1); if (has("ignition")) { p.act = 0; p.ignition = x > 0; }
        if (has("act")) p.act = static_cast<int>(clampd(x, 0, COAST)); if (has("feature")) p.feature = static_cast<int>(clampd(x, 1, 2));
        if (m.complete) { const Tuning running = MK; m.live.tuning = m.tune(seed); MK = running; live = m.live; fresh = true; }
        if (!m.want.engine.empty() && (m.restart || !(m.want == current))) { current = m.want; swap = true; }
    }
    void slice(float* out) {
        if (swap && (fade <= 0 || !rig)) {
            const std::unique_ptr<Rig> old = std::move(rig); rig = buildRig(current, ++seed); fade = 0; fresh = true; swap = false;
            if (old) { rig->driver.carry(old->driver, rig->choice.engine == old->choice.engine); }
        }
        if (!rig) { std::fill(out, out + SLICE * 2, 0.0f); return; }
        if (fresh) { const double drv = MK.drv; MK = live.tuning; MK.drv = drv; rig->apply(live, mic); fresh = false; }
        const double next = clampd(fade + (swap ? -1 : 1) * 0.04, 0, 1);
        rig->studio.volume = volume; rig->slice(pedals, out, fade, next); fade = next;
        for (int i = 0; i < SLICE * 2; ++i) { if (!std::isfinite(out[i])) out[i] = 0; meter += (out[i] * out[i] - meter) * 0.0004; }
    }
    std::string state() const {
        if (!rig) return "{}";
        const Driver& d = rig->driver; const Road& q = d.road; const int first = static_cast<int>(std::floor(q.x * 4)) - 72; char b[600];
        std::snprintf(b, sizeof b, "{\"rpm\":%.0f,\"red\":%.0f,\"kmh\":%.1f,\"gear\":%d,\"boost\":%.2f,\"level\":%.4f,\"state\":%d,\"act\":%d,\"warm\":%.2f,\"clog\":%.2f,\"spin\":%.0f,\"air\":%d,\"x\":%.3f,\"z\":%.3f,\"p\":%.4f,\"w\":[%.3f,%.3f],\"e\":[%.2f,%.2f,%.2f],\"i\":%d,\"h\":[",
            d.rr * rig->spec.redline, rig->spec.redline, d.v * 3.6, pedals.neutral || d.car.ratio.empty() ? 0 : d.gear, rig->engine->turbo, std::sqrt(meter), d.state, int(pedals.act), MK.cold > 0 ? d.box.warm : 1, d.box.clog, d.spin * 3.6, int(q.on() && q.air > .12), q.x, q.z, q.pitch, q.wz[0], q.wz[1], d.box.heave, d.box.roll, d.box.pipe, first);
        std::string s = b; for (int i = 0; i < GROUND; ++i) { if (i) s += ','; s += std::to_string(static_cast<int>(clampd(q.height((first + i) * .25) * 100, -30000, 30000))); } return s + "]}";
    }
};

static std::string engineList() {
    std::string j = "["; char b[700];
    const auto add = [&](const std::string& id, const std::string& name, const char* group, const char* note, const EngineSpec& e) {
        const Car c = Car::of(e); const int turbo = e.blown != Blown::Turbo ? 0 : e.bov == Valve::BlowOff ? 1 : e.bov == Valve::Flutter ? 2 : 3;
        std::snprintf(b, sizeof b, "%s{\"id\":\"%s\",\"name\":\"%s\",\"group\":\"%s\",\"note\":\"%s\",\"turbo\":%d,\"roots\":%d,\"cyl\":%d,\"litres\":%.3f,\"boost\":%.2f,\"idle\":%.0f,\"redline\":%.0f,\"compression\":%.1f,\"diesel\":%d,\"torque\":%.0f,\"fin\":%.3f,\"radius\":%.3f,\"ratios\":[",
            j.back() == '[' ? "" : ",", id.c_str(), name.c_str(), group, note, turbo, int(e.blown == Blown::Roots), int(e.cyl.size()), e.litres, e.boostBar, e.idle, e.redline, e.compression, int(e.diesel), c.torque, c.fin, c.radius);
        j += b; for (size_t g = 0; g < c.ratio.size(); ++g) { std::snprintf(b, sizeof b, "%s%.4f", g ? "," : "", c.ratio[g]); j += b; } j += "]}";
    };
    int i = 0; for (const auto& s : stockEngines()) { add(std::to_string(i), s.name, "sim", "", s); if (!i++) add("agg", "Muscle V8 (aggressive)", "sim", "", s); }
    for (const auto& f : smallEngines()) add(f.id, f.spec.name, "small", "", f.spec);
    for (const auto& f : packEngines()) add(f.id, f.spec.name, "pack", f.note, f.spec);
    return j + "]";
}

static Player player; static std::string in, out; static float sound[MOST * 2];
EXPORT(input) char* input(int size) { in.assign(size, ' '); return in.data(); }
EXPORT(set) void set() { player.set(in); }
EXPORT(fill) float* fill(int frames) { for (int i = 0; i + SLICE <= std::min(frames, MOST); i += SLICE) player.slice(sound + i * 2); return sound; }
EXPORT(state) const char* state() { out = player.state(); return out.data(); }
EXPORT(engines) const char* engines() { out = engineList(); return out.data(); }
EXPORT(record) const char* record() { out = recordDrive(Message(in, {})); return out.data(); }
EXPORT(size) int size() { return static_cast<int>(out.size()); }
