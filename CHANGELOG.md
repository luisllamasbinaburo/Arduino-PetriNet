# Changelog

## 1.1.0

Maintenance release. Existing sketches keep compiling.

**Fixed**

- The `action` argument of `SetTransition()` was meant to be optional, but the default value was in the `.cpp`, so omitting it did not compile.
- A transition with a null condition crashed `Update()`. A null condition now means "always true".
- Transitions that were never configured contained garbage and could crash `Update()`. They are now ignored.
- `SetTransitionInputs()` / `SetTransitionOutputs()` could not change the number of places. New overloads take the count.
- Marks no longer wrap from 255 to 0.
- Out-of-range place or transition indices are ignored instead of writing outside the arrays.

**Changed**

- `PetriNetCondition` and `PetriNetAction` are now public types.
- Input and output arrays can be `const`.
- `Update()` returns `true` when at least one transition fired (it used to return `void`).
- Added `GetNumStates()`, `GetNumTransitions()` and a destructor. The net cannot be copied.
- Examples rewritten in English: `Blink`, `TrafficLight`, `Synchronization` (was `Simple`) and `Inheritance` (was `Heritance`).
- Unit tests, PC simulator that draws the README animations, and CI.

## 1.0.0

First release.
