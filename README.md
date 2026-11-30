<p align="center">
  <img src="docs/images/banner.svg" alt="PetriNet: Petri nets for Arduino, ESP8266 and ESP32" width="100%">
</p>

<p align="center">
  <a href="https://github.com/luisllamasbinaburo/Arduino-PetriNet/actions/workflows/ci.yml"><img src="https://github.com/luisllamasbinaburo/Arduino-PetriNet/actions/workflows/ci.yml/badge.svg" alt="CI"></a>
  <a href="https://www.arduino.cc/reference/en/libraries/petrinetlib/"><img src="https://img.shields.io/badge/Arduino-Library%20Manager-00979D?logo=arduino&logoColor=white" alt="Arduino Library Manager"></a>
  <img src="https://img.shields.io/badge/platforms-AVR%20%7C%20ESP8266%20%7C%20ESP32%20%7C%20any-blue" alt="Platforms">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-Apache%202.0-green" alt="License"></a>
</p>

**PetriNet** runs [Petri nets](https://en.wikipedia.org/wiki/Petri_net) on a microcontroller. Use it when your sketch has several things going on at once that must wait for each other: two motors that must both finish before the next step, a machine that needs a part *and* a free robot, a crossing that only turns red when someone pressed the button.

You draw the net (places, transitions, marks), give each transition a condition and an action, and call `Update()` in `loop()`. No `delay()`, no tangle of flags.

<p align="center">
  <img src="docs/images/traffic_light.svg" alt="Animated Petri net of a pedestrian crossing" width="100%">
</p>

<p align="center"><sub>The <a href="examples/TrafficLight/TrafficLight.ino">TrafficLight</a> example running. Animation made by the <a href="tools/simulator">simulator</a> with the real library.</sub></p>

---

## Contents

- [Why a Petri net?](#why-a-petri-net)
- [Installation](#installation)
- [Quick start](#quick-start)
- [How it works](#how-it-works)
- [Examples](#examples)
- [Reference](#reference)
- [Tips and limitations](#tips-and-limitations)
- [Simulator and tests](#simulator-and-tests)
- [License](#license)

---

## Why a Petri net?

A **state machine** is always in exactly one state. That is perfect for a single device, but it gets awkward as soon as two processes run in parallel: you end up with a state for every combination, or with flags that say "A finished, still waiting for B".

A **Petri net** can be in several places at the same time, so each process keeps its own simple cycle and the net only joins them where they must meet.

| | State machine | Petri net |
|---|---|---|
| Active states | one | as many as marks |
| Parallel processes | combine their states by hand | each one is its own branch |
| "Wait until A **and** B are done" | flags and `if`s | a transition with two inputs |
| Count things (parts in a buffer, free slots) | extra variables | number of marks in a place |

If your problem is a single sequence, a state machine is simpler (see [Arduino-StateMachine](https://github.com/luisllamasbinaburo/Arduino-StateMachine)). If it has parallel branches, synchronization or shared resources, use a Petri net.

**Highlights**

- **Non-blocking**: `Update()` returns immediately, `loop()` stays free.
- **Conditions and actions** are plain functions or lambdas.
- **Lightweight**: no dependencies, about 11 bytes of RAM per transition and 2 per place on an Arduino UNO.
- **Tested**: unit tests on PC and CI that compiles every example for AVR, ESP8266 and ESP32.

---

## Installation

**Arduino IDE (Library Manager)**
1. *Sketch → Include Library → Manage Libraries…*
2. Search for **PetriNetLib** and click *Install*.

**Arduino IDE (ZIP)**
1. Download this repository as ZIP (*Code → Download ZIP*).
2. *Sketch → Include Library → Add .ZIP Library…* and select the file.

**PlatformIO** (`platformio.ini`)
```ini
lib_deps =
    https://github.com/luisllamasbinaburo/Arduino-PetriNet.git
```

---

## Quick start

Blink the built-in LED with a two-place net. Any board, nothing to wire.

<p align="center">
  <img src="docs/images/blink.svg" alt="Animated Petri net that blinks an LED" width="560">
</p>

```cpp
#include "PetriNetLib.h"

enum Place { On, Off };
enum Transition { TurnOff, TurnOn };

PetriNet net(2, 2);   // 2 places, 2 transitions

// Each transition moves the mark from one place to the other.
// Arrays must outlive the net: make them global or static.
const uint8_t onPlace[]  = { On };
const uint8_t offPlace[] = { Off };

unsigned long lastChange = 0;

bool halfSecondPassed() { return millis() - lastChange >= 500; }

void ledOn()  { digitalWrite(LED_BUILTIN, HIGH); lastChange = millis(); }
void ledOff() { digitalWrite(LED_BUILTIN, LOW);  lastChange = millis(); }

void setup()
{
  pinMode(LED_BUILTIN, OUTPUT);

  //                 transition  inputs  n   outputs   n   condition          action
  net.SetTransition(TurnOff,    onPlace, 1, offPlace, 1, halfSecondPassed, ledOff);
  net.SetTransition(TurnOn,     offPlace, 1, onPlace, 1, halfSecondPassed, ledOn);

  net.SetMarkup(On, 1);   // initial state: one mark in "On"
  ledOn();
}

void loop()
{
  net.Update();
}
```

That is the whole pattern: **create the net → describe each transition → put the initial marks → call `Update()`**.

---

## How it works

A Petri net has three ingredients:

- **Places** (circles) hold **marks** (dots). A mark means "this is happening" or "this is available".
- **Transitions** (bars) move marks: from their **input** places to their **output** places.
- **Arcs** (arrows) say which places are inputs and outputs of each transition.

A transition **fires** when every input place has at least one mark **and** its condition returns `true`. Firing removes one mark from each input, adds one mark to each output, and then calls the action.

<p align="center">
  <img src="docs/images/how_it_works.svg" alt="Animation of the firing rule" width="640">
</p>

With that single rule you get the classic building blocks:

| Pattern | How | Example |
|---|---|---|
| **Sequence** | output of one transition is the input of the next | Blink |
| **Fork** (start things in parallel) | one transition with several outputs | Synchronization, T0 |
| **Join** (wait for all of them) | one transition with several inputs | Synchronization, T2 |
| **Event from outside** | `loop()` adds a mark with `SetMarkup()` | TrafficLight, Request |
| **Resource / counter** | a place with several marks | — |

### What happens in `Update()`

1. Every transition is checked against the **current** marking: inputs marked and condition `true`.
2. The ones that pass fire **in index order**. If two of them need the same mark, the first one gets it (lower index wins).
3. Marks produced in this call are not used until the **next** call, so a mark moves at most one step per `Update()`.

`Update()` returns `true` if anything fired, which is handy to print the state only when it changes.

---

## Examples

| Example | What it shows | Hardware |
|---|---|---|
| [Blink](examples/Blink/Blink.ino) | The smallest net: two places, two timed transitions | Built-in LED |
| [TrafficLight](examples/TrafficLight/TrafficLight.ino) | Pedestrian crossing. External events as marks, a transition with no condition | 3 LEDs + 1 button |
| [Synchronization](examples/Synchronization/Synchronization.ino) | Two stations that run in parallel, meet at two points and have a timeout | Serial Monitor only |
| [Inheritance](examples/Inheritance/Inheritance.ino) | The same net packaged in a class derived from `PetriNet` | Serial Monitor only |

<details>
<summary><b>Synchronization example, animated</b></summary>

<p align="center">
  <img src="docs/images/synchronization.svg" alt="Animated Petri net of two synchronized stations" width="100%">
</p>

Send `A` or `B` from the Serial Monitor (9600 baud). T0 and T2 need a mark in both stations, so neither station can go past them alone. If station B waits more than 5 s at SB2, T6 sends it back.

</details>

<details>
<summary><b>TrafficLight wiring</b></summary>

| Part | Pin |
|---|---|
| Green LED (with 220 Ω resistor) | 2 |
| Yellow LED (with 220 Ω resistor) | 3 |
| Red LED (with 220 Ω resistor) | 4 |
| Push button to GND (internal pull-up) | 7 |

</details>

---

## Reference

```cpp
#include "PetriNetLib.h"
```

### Constructor

| | |
|---|---|
| `PetriNet(uint8_t numStates, uint8_t numTransitions)` | Places are numbered `0 … numStates-1`, transitions `0 … numTransitions-1`. Up to 255 of each. |

### Running the net

| Method | Description |
|---|---|
| `bool Update()` | Fires every transition that can fire. Returns `true` if at least one fired. Call it in `loop()`. |

### Defining transitions

| Method | Description |
|---|---|
| `void SetTransition(t, inputs, numInputs, outputs, numOutputs, condition = nullptr, action = nullptr)` | Configures transition `t`. `inputs` and `outputs` are arrays of place numbers. |
| `void SetTransitionInputs(t, inputs)` | Replaces the input array, keeping the count. |
| `void SetTransitionInputs(t, inputs, numInputs)` | Replaces the input array and the count. |
| `void SetTransitionOutputs(t, outputs)` | Replaces the output array, keeping the count. |
| `void SetTransitionOutputs(t, outputs, numOutputs)` | Replaces the output array and the count. |
| `void SetTransitionCondition(t, condition)` | Changes the condition. `nullptr` = always true. |
| `void SetTransitionAction(t, action)` | Changes the action. `nullptr` = no action. |

Condition and action types:

```cpp
typedef bool (*PetriNet::PetriNetCondition)();   // return true to allow firing
typedef void (*PetriNet::PetriNetAction)();      // called after firing
```

### Marks

| Method | Description |
|---|---|
| `void SetMarkup(uint8_t place, uint8_t marks)` | Sets the number of marks of a place. Use it for the initial marking and to inject external events. |
| `uint8_t GetMarkup(uint8_t place) const` | Marks in a place. |
| `void ClearMarks()` | Removes every mark. |
| `uint8_t GetNumStates() const` | Number of places. |
| `uint8_t GetNumTransitions() const` | Number of transitions. |

Out-of-range indices are ignored (`GetMarkup` returns 0), and marks saturate at 255.

---

## Tips and limitations

- **The arrays are not copied.** `SetTransition()` stores a pointer to your `inputs`/`outputs` arrays, so they must be global or `static`. A local array in `setup()` will be gone when `setup()` returns.
- **Conditions are plain function pointers.** Lambdas work only if they capture nothing (`[]() { ... }`). Use global variables to share data with them, as the examples do.
- **Keep conditions cheap.** They run on every `Update()`. Read the sensor or the serial port once in `loop()`, store the result, and let the conditions compare it.
- **Give each place a name** with an `enum`. `SetMarkup(Red, 1)` reads much better than `SetMarkup(2, 1)`. Avoid names that Arduino already uses, like `A0` or `B1`.
- **Order matters on conflicts.** When two transitions compete for the same mark, the one with the lower index wins. Give it the index of the one you want to prioritise.
- **Memory**: the net uses `new` once in the constructor (about 11 bytes per transition and 2 per place on AVR). Create it as a global and it never allocates again.

---

## Simulator and tests

The library logic is tested on the PC, no board needed:

```bash
g++ -std=c++11 -Wall -I src src/PetriNetLib.cpp extras/test/tests.cpp -o tests && ./tests
```

The animations in this README are made by [`tools/simulator`](tools/simulator), which runs the real library with a fake clock and writes each step as a frame of an animated SVG. Use it to try your own nets on the PC.

GitHub Actions runs the tests (C++11/17/20), compiles every example for Arduino UNO, ESP8266 and ESP32, and runs `arduino-lint` on each push. See [CHANGELOG.md](CHANGELOG.md) for what changed in 1.1.

---

## License

PetriNet is © Luis Llamas, licensed under the [Apache License 2.0](LICENSE).

More Arduino tutorials and libraries at **[luisllamas.es](https://www.luisllamas.es)**. The original article (in Spanish) is [Librería de Arduino PetriNet](https://www.luisllamas.es/libreria-de-arduino-petrinet/).
