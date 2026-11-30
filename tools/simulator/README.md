# PetriNet simulator

Compiles the real library for your PC, runs the nets of the examples with a
scripted sequence of events and records them as animated SVG files. This is how
the animations of the main README are made.

## Build and run

You need CMake and a C++11 compiler (Visual Studio, GCC or Clang). From the repository root:

```bash
cmake -S tools/simulator -B tools/simulator/build
cmake --build tools/simulator/build --config Release
```

Then run it with the output folder as argument:

```bash
tools/simulator/build/Release/petri_sim docs/images   # Visual Studio
tools/simulator/build/petri_sim docs/images           # GCC / Clang
```

It prints every step (time, event, transitions fired, marks) and writes:

| File | Net |
|---|---|
| `how_it_works.svg` | The firing rule: every input marked + condition true |
| `blink.svg` | `examples/Blink` |
| `traffic_light.svg` | `examples/TrafficLight` |
| `synchronization.svg` | `examples/Synchronization` and `examples/Inheritance` |

## How it works

- `millis()` is a fake clock that the script moves forward, so a 5 s timeout takes no real time.
- Each step calls the real `PetriNet::Update()`. The actions record which transitions fired.
- Each step becomes one frame. Frames are `<g>` groups shown one at a time with a CSS animation,
  so the output is a small, sharp SVG that GitHub plays inside an `<img>`.

To draw your own net, copy one of the functions in `main.cpp`, give each place and
transition a position, and write the script with `Step(view, net, ms, event, caption)`.
