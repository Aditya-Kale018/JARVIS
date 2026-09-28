# J.A.R.V.I.S.

**Judgement and Adaptive Reasoning Virtual Intelligence System**
A terminal-based, offline, deterministic decision-support tool written in C++17, built as an
Object-Oriented Programming college project. JARVIS looks at your current situation (energy,
stress, available time, battery) and your task list, and tells you what to do right now —
with a transparent, rule-based explanation. No AI/ML, no network, no external dependencies.

See `docs/PRD.md` for the full product requirements this implementation follows, and
`docs/ARCHITECTURE.md` / `docs/VIVA_GUIDE.md` for design rationale and viva prep.

## Build

Requires CMake 3.16+ and a C++17 compiler (g++, clang++, or MSVC).

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

This produces two executables under `build/`:

- `jarvis` — the application
- `jarvis_tests` — the unit test suite

## Run

```bash
./build/jarvis
```

On first run it creates a `data/` directory (tasks.csv, user_state.txt, history.csv,
settings.txt) next to the working directory and populates it with sensible defaults. All
data is local, plain-text, and human-inspectable.

## Test

```bash
cd build && ctest --output-on-failure
```

or run the test binary directly: `./build/jarvis_tests`.

The suite hand-rolls a tiny dependency-free test framework (`tests/TestFramework.hpp`) rather
than pulling in GoogleTest, consistent with the project's zero-external-dependency policy. It
covers task validation, every scoring rule's boundary values, dependency/circular-dependency
detection, conflict detection, decision ranking + tie-breaks, the What-If simulator's
non-mutation guarantee, and FileManager round-trip/corrupted-row handling.

## Project layout

```
include/    Public headers, mirrored by domain area (core, engine, simulation, persistence, ui, app)
src/        Implementation files, one .cpp per .hpp
tests/      Hand-rolled unit tests
data/       Runtime CSV/text persistence (created on first run)
docs/       PRD, architecture notes, viva guide
```

## What this is not

No machine learning, no LLM, no external API, no GUI, no database server, no network access.
Every recommendation is produced by hand-written, inspectable C++ rules — see
`docs/ARCHITECTURE.md` for exactly how.
