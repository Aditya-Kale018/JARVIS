# Viva Guide

Quick-reference map from PRD viva questions (§71) to where the answer lives in this codebase.

| Question | Where to look |
|---|---|
| Where is encapsulation? | `include/core/Task.hpp`, `include/core/UserState.hpp` — private fields, validating constructors/setters |
| Where is abstraction? | `include/engine/Rule.hpp`, `include/engine/DecisionStrategy.hpp` — pure virtual `evaluate()`/`weights()` |
| Where is inheritance? | `Rule` → 8 files in `include/engine/*Rule.hpp`; `DecisionStrategy` → `BalancedStrategy.hpp`, `DeadlineFocusedStrategy.hpp` |
| Where is runtime polymorphism? | `DecisionEngine::scoreTask` in `src/engine/DecisionEngine.cpp` — `rule->evaluate(...)` over `vector<unique_ptr<Rule>>` |
| Where is composition? | `TaskManager` owns `vector<Task>` (`include/core/TaskManager.hpp`); `HistoryManager` owns `vector<HistoryEntry>` |
| Where is aggregation? | `WhatIfSimulator::run` takes a `const DecisionEngine&` — uses it, doesn't own it |
| Where are smart pointers? | `DecisionEngine`'s `vector<unique_ptr<Rule>>` and `unique_ptr<DecisionStrategy>` |
| Where is RAII? | `FileManager`'s `std::ofstream`/`std::ifstream` — closed automatically on scope exit |
| Where is move semantics used? | `TaskManager::addTask(Task&&)` in `src/core/TaskManager.cpp` |
| Where is operator overloading? | `Task::operator<<` and `Task::operator==` in `src/core/Task.cpp` |
| Where is function overloading? | `TaskManager::findById(int)` vs `findByTitle(const std::string&)` |
| Where is exception handling? | `InvalidTaskException` (Task ctor), `FileException` (FileManager I/O failures), `DependencyException` reasoning surfaces via `DependencyRule`'s blocking `RuleResult` |
| Why is Task category an enum, not subclasses? | `docs/ARCHITECTURE.md` — "Why Task categories are an enum" |
| How does What-If avoid mutating real data? | `WhatIfSimulator::run` takes copies by value; see `tests/WhatIfSimulatorTests.cpp` for the proof test |
| How are ties broken? | `DecisionEngine::tieBreakLess` in `src/engine/DecisionEngine.cpp` |
| How are deadlines scored? | `DeadlineRule::urgencySubScore` — piecewise table, not a continuous formula |

For the full question set with model answers, see PRD §71 (`docs/PRD.md`).
