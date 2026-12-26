# Playground

Firing Order in the browser, with a car you can click on. Every part changes the sound: engine, exhaust, gearbox, turbo, suspension, wiring, and the road under it.

Download [`index.html`](index.html) and open it in a current Edge, Chrome or Firefox. It is one file, needs no installation and works offline.

| Key | Does |
|---|---|
| W / S, or the arrow keys | gas / brake |
| G | 0 to top speed through every gear |
| Space | handbrake, with the clutch down: rev it and let go to launch |
| Q / E | shift down / up |
| I | stop or start the engine |
| N, D | neutral, drive for me |
| V | flip between setup A and B |
| P, J | hit a pothole, jump (needs a road and some speed) |
| Ctrl+Z | undo |

**Load test:** move this slider and the engine stays at those revs, like on a test bench. "Hold gas" below it then becomes "Load": 0% is engine braking, around 20% is cruising, 100% is flat out up a hill. The gas pedal gives full load while you press it.

Load/save keeps setups in your browser, or in a file you can share. Record makes a WAV of the same fixed drive every time, so two setups are easy to compare.

## What it adds to the simulator

Every change has its own switch, and most have a slider. "All changes…" in the page lists them all.

- **Exhaust:** grouped pops and crackle, big-block growl, an exhaust that opens with the gas
- **Turbo and supercharger:** several kinds of flutter and blow-off, spool whistle, a supercharger with a bypass; both fit on any engine
- **Gearbox:** gear whine, shifter and driveline clunks, automatic, paddles or a handle, your own ratios
- **Worn-out cars:** loose engine mounts, misfires, bad wiring, a nearly empty tank, cold starts, a loose exhaust, rattling panels and junk
- **Roads:** seven surfaces, five kinds of weather, hills, bumps, uneven ground and jumps, with a suspension that shakes everything above
- **Tools:** equalizer, four microphone positions, comparing two setups, WAV export

## How it is put together

| Path | What it is |
|---|---|
| `engine/play.hpp` | the simulation from `firing-order.cpp` (commit `5a431e8`), without the terminal program, plus changes to the sound |
| `engine/switches.hpp`, `build.hpp` | every switch and slider, and the parts you can change on an engine |
| `engine/drive.hpp`, `road.hpp`, `shitbox.hpp` | driving, the road and suspension, and what a worn car does with them |
| `engine/round8.hpp`, `wear.hpp`, `loose.hpp`, `thump.hpp` | the sounds: turbo and pops, wear, things that bang, piston thumps |
| `engine/web.cpp`, `rig.hpp`, `export.hpp`, `eq.hpp` | what the page talks to, WAV export, equalizer |
| `engine/hum.hpp` | the steady rev whine and engine whir many games use, calculated from a list of notes |
| `engine/small.hpp` | nine small, rough engines from Firing Order and its forks |
| `engine/pack.hpp` | loads the engines of a pack, if there is one |
| `page/` | the page: plain JavaScript and CSS, no libraries |
| `pack/` | optional: engines and cars from one game, see below |

`firing-order.cpp` itself is not changed. Because `play.hpp` started from an older commit, later changes to `firing-order.cpp` are not in it.

## Build it

You need Python and `pip install ziglang`.

```sh
cd playground
sh wasm.sh        # after changing the C++ or a pack
python build.py   # writes index.html
```

## Packs

A folder named `pack` adds the engines and cars of a game. Without it, everything else works the same.

| File | Holds |
|---|---|
| `pack/engines.hpp` | `packEngines()`: a list of `PackEngine` (see `engine/pack.hpp`), with ids like `mygame:V8` |
| `pack/bodies.js` | side views of the cars, added to `BODIES` (see `page/cars.js`) |
| `pack/pack.json` | the car list, the headings, the gravity in m/s², the text for the About box and, optionally, `vanilla`: which switches the game itself does not have (`off`), which it does (`on`), and extra ones per engine (`engines`). That adds a Vanilla tick box, on by default. `motors` says what each engine looks like (see `page/motors.js`) |

All three files are needed. Build again after adding, changing or deleting the folder.

## Credits

The engines under "Small and rough" were made by other people for [Firing Order](https://github.com/Meenic/firing-order) and its forks, all under the MIT license:

| Engine here | Made by | Original |
|---|---|---|
| Air-cooled Flat-four | Roman Pushkin | VW Type 1 Flat-four, [Meenic/firing-order](https://github.com/Meenic/firing-order) |
| Fart Can Four | mamanakis | 2 AM Fart Can Civic, [Meenic/firing-order](https://github.com/Meenic/firing-order) |
| Dry-clutch V-twin | rftek | Ducati Monster 900, [Meenic/firing-order](https://github.com/Meenic/firing-order) |
| Offset-crank Twin | Roque | KTM 790 Duke, [Meenic/firing-order](https://github.com/Meenic/firing-order) |
| Antique Flathead Four, Two-popper Tractor | au12 | Ford Model T, John Deere B, [au12/Manifold](https://github.com/au12/Manifold) |
| Two-stroke Triple, Air-cooled Flat Twin, Old Air-cooled Four | deoviron3d | Mach IV Triple, BMW Boxer Twin, Honda CB750 Four, [deoviron3d/firing-order](https://github.com/deoviron3d/firing-order) |

The tractor, the triple, the flat twin and the old four have the weight and gears of a small car here, so they can be driven in this page.

## License

MIT, like Firing Order: see [LICENSE](../LICENSE).
