# Firing Order: EXHAUSTive edition

A fork of [Firing Order](https://github.com/Meenic/firing-order) by Meenic with a playground that runs in your browser. Pick a car, click on its parts, and make it sound better, or much worse.

![The playground: a rally car on a rocky trail, with the settings for its engine](media/playground.png)

**[Play it in your browser](https://shutupandsmile.github.io/firing-order-exhaustive/)** (Edge, Chrome or Firefox, nothing to install)

To play offline, download the page from the [latest release](https://github.com/shutupandsmile/firing-order-exhaustive/releases/latest) and open it.

- Turbo flutter, blow-offs, crackle, superchargers and gearboxes you can tune, on any engine
- Loose engine mounts, bad wiring, cold starts, rattling junk and other ways to ruin a car
- Roads, weather, bumps and jumps that shake all of it
- Small, rough engines from other forks: an air-cooled flat-four, a two-popper tractor, a smoky two-stroke and [four more](playground/README.md#credits)
- 11 engines and 14 cars remade from FUMES, with their own gears and a Vanilla switch for the sounds the game has

How it works and how to build it: [playground/README.md](playground/README.md).

**Two branches:** `main` has everything. `core` is the same playground without anything from FUMES, for merging or for your own fork. The FUMES parts are all in [`playground/pack`](playground/pack).

This is a fan-made toy, not made or endorsed by the developers of FUMES. FUMES and its cars belong to its developers.

The original program is unchanged. Its own readme is in here:

<details>
<summary><b>Firing Order, the original readme</b></summary>

# Firing Order

Engines you can drive from your terminal. Every sound is simulated live in C++, with no audio samples and no third-party libraries.

![The dashboard while driving the Grand Prix V10](media/screenshot.png)

**Demo** (starts muted, so turn the sound on):

https://github.com/user-attachments/assets/eb2bb415-10ad-444c-85fb-15b460aa483c

## Download

Get your system's file from the [latest release](https://github.com/Meenic/firing-order/releases/latest) and unpack it.

- **Windows:** 64-bit Intel or AMD. If Windows says it protected your PC, choose "More info", then "Run anyway".
- **macOS:** 11 or later, Apple Silicon or Intel. The program isn't signed by Apple, so run `xattr -c firing-order` once before you start it.
- **Linux:** x86-64, Ubuntu 22.04 or Debian 12 and newer. It needs ALSA (`libasound.so.2`), which most desktops already have.

## Drive

1. Open a terminal in the program's folder. It must be at least 80 x 24.
2. Run `./firing-order`, or just `firing-order` in the Windows Command Prompt.
3. Press `G` for the automatic gearbox and hold `W`. Or press `A` and let it drive itself.

| | Keys |
|---|---|
| **Pedals** | `W` or `↑` gas, `S` or `↓` brake, `V` clutch, `Space` blips the throttle, `0`-`9` hold it at a set position, from closed to full |
| **Gears** | `X` up, `Z` down, `G` automatic gearbox |
| **Engine** | `←` `→` change engine, `E` ignition, `K` cold start |
| **Sound** | `C` moves the microphone (outside, engine bay, cabin), `+` `-` volume, `R` records to a WAV file |
| **Other** | `A` drives itself, `T` traction control, `L` stalling, `Q` quit |

**Launch control:** in first gear, hold the brake and the gas together, then let go of the brake. It works on everything with a gearbox.

**Stalling** is off by default. Press `L` to turn it on: in a manual gearbox, releasing the clutch at idle with no gas then stalls the engine. Hold the clutch or shift to neutral, and press `E` to restart. Auto-drive and the automatic gearbox keep slipping the clutch so they do not stall.

**The g-meter** fills to the right when the car speeds up and to the left when it brakes.

**On Linux and macOS**, use a terminal that reports key releases, such as kitty, Ghostty or foot. WezTerm can too, once you set [`config.enable_kitty_keyboard = true`](https://wezterm.org/config/lua/config/enable_kitty_keyboard.html). Others work, but the pedals are less precise and you can't hold two at once, so there is no launch control.

### Controller (Windows)

On Windows the gamepad uses XInput. Xbox 360, Xbox One and Xbox Series controllers work directly; DualShock 4 and DualSense controllers work through an XInput wrapper such as DS4Windows or Steam Input.

| Xbox | DualShock / DualSense | Action |
|---|---|---|
| `RT` / `LT` | `R2` / `L2` | Gas / brake (analog) |
| `RB` / `LB` | `R1` / `L1` | Gear up / down |
| Left stick down | Left stick down | Clutch (analog) |
| `B` | Circle | Automatic gearbox |
| `X` | Square | Traction control |
| `Y` | Triangle | Auto-drive |
| `Start` | Options | Ignition |
| `A` | Cross | Cold start |
| `Back` | Share / Create | Microphone |
| D-pad left / right | D-pad left / right | Change engine |
| D-pad up / down | D-pad up / down | Volume up / down |
| `L3` / `R3` | `L3` / `R3` | Blip the throttle / record |

## The engines

| Type | For example |
|---|---|
| **V engines** | Muscle V8, Exotic V10, Grand Tourer V12 |
| **Sixes, fives and fours** | Turbo Straight-six, Rally Five-cylinder, 1.9 TDI |
| **Bikes and oddballs** | Superbike Four, Twin-rotor Rotary, Fart Engine |
| **Heavy and airborne** | Semi-truck Diesel, Radial Aircraft, Fighter-plane V12 |

Run `./firing-order --list` to see them all.

## How it makes sound

The program simulates each engine 96,000 times a second, and the sound comes out of that:

- Every cylinder has a volume, pressure, temperature and gas mass.
- Valves open by crank angle, and gas flows through them.
- Fuel burns, a little differently each time, and pushes the piston, which turns the crankshaft.
- Pressure waves run through the headers, mufflers and tailpipes and bounce off every joint.
- A clutch, gearbox, tyres and car set the load on the engine.

So the V8 burble comes from its firing order, and the boxer rumble from headers of unequal length. The physics is simplified: it aims for believable sound, not engineering accuracy.

## Write sound files

```sh
./firing-order --render 6 v10.wav 30        # 30 seconds of engine 6
./firing-order --render 6 cabin.wav 30 2    # the same from the cabin (0 outside, 1 engine bay)
./firing-order --render-all sounds 30       # every engine
```

## Build it yourself

It is one source file. With CMake, on any system:

```sh
cmake -S . -B build
cmake --build build --config Release
```

Or directly:

```sh
# Linux
g++ -O2 -std=c++17 firing-order.cpp -o firing-order -pthread -ldl
# macOS
clang++ -O2 -std=c++17 firing-order.cpp -o firing-order -framework AudioToolbox
# Windows (Visual Studio developer prompt)
cl /O2 /std:c++17 /EHsc /utf-8 firing-order.cpp
```

CMake puts the program in `build/`, or in `build\Release\` with Visual Studio. The direct commands put it in the current folder.

Keep optimisation on. An unoptimised build may be too slow for live sound. `./firing-order --test` checks every engine on your computer.

## Use it in your own program

A game can include the simulation and drive an engine with its own car. Nothing here opens a window or a sound device: you ask for samples when you need them.

```cpp
#define FIRING_ORDER_NO_APP
#include "firing-order.cpp"             // in one source file of your program

std::atomic<double> rpm{900}, gas{0};   // your game writes these, from any thread

Engine engine(makeEngines()[0]);        // or your own EngineSpec. Takes a moment, so not on the audio thread
Studio studio;                          // microphone and volume

// Call engine.warmStart() once before the sound starts, then fill stereo 48 kHz buffers on the audio thread.
void audioCallback(float* stereo, int frames) {
    flushDenormals();
    engine.hold(rpm, gas, false, true, 1.0 / 60);   // spark cut, ignition, and seconds to glide to the new speed
    studio.render(engine, stereo, frames);
}
```

- `hold()` and `render()` use no locks and no memory allocation. Call everything on `Engine` from the audio thread.
- The glide hides the steps between your updates. Set it to the time between two of them, or a bit more.
- `click()` plays a gear going in, and `setFiring()` makes a cylinder misfire.

## Add your own engine

Copy an entry in `makeEngines()` in `firing-order.cpp` and change the numbers: firing order, displacement, pipe lengths, redline and so on. Loudness sets itself.

Want it in the project? See [CONTRIBUTING.md](CONTRIBUTING.md). What's planned next is in the [roadmap](ROADMAP.md).

## How it was made

Claude Opus 5.6 wrote and tested the original code from my prompts and feedback. It can't hear, so it tuned the sound by measuring it: harmonics, idle speed, rev times and noise.

## Licence

[MIT](LICENSE)

</details>
