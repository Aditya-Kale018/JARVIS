# Architecture

## Layers

```
UI (ConsoleInterface, InputHandler)
   |
App (JarvisApp — owns everything, drives the menu loop, orchestrates)
   |
Domain / Engine (Task, UserState, TaskManager, Rule hierarchy, DecisionEngine,
                 ConflictDetector, WhatIfSimulator)
   |
Persistence (FileManager — CSV/text I/O only, no business rules)
```

`ConsoleInterface` never computes a score or makes a decision — it only renders data the
engine already produced. `DecisionEngine` never touches a file or `std::cin`. `FileManager`
never validates business rules (that's `Task`'s constructor and `UserState::validate()`).
`JarvisApp` is the only class that knows about all of the above; it owns every top-level
object and contains the main menu loop, so orchestration lives in exactly one place.

## The decision pipeline (`DecisionEngine::evaluate`)

1. **Eligibility filter** — `ConflictDetector::isHardBlocked` excludes tasks with an
   incomplete/circular dependency, or whose duration exceeds available time by more than 3x
   (truly impossible today).
2. **Conflict detection** — `ConflictDetector::detectAll` records every soft/informational
   conflict across the whole task set (used by the Conflict Analysis screen).
3. **Rule evaluation** — each of 7 concrete `Rule` subclasses scores the task 0-100 via
   `evaluate()`, called polymorphically through `vector<unique_ptr<Rule>>`.
4. **Weighted aggregation** — the active `DecisionStrategy`'s `StrategyWeights` are zipped
   against the rules in their fixed construction order (Deadline, Priority, Importance, Time,
   Energy, Battery, Emergency).
5. **Risk calculation** — `riskIfDelayed = 0.5*urgency + 0.3*priority + 0.2*dependencyFactor`,
   reusing sub-scores already computed above.
6. **Ranking** — sorted by score descending, then the 5-step deterministic tie-break chain
   (earlier deadline, higher priority, higher importance, shorter duration, lower id).
7. **Recommendation + explanation build** — top pick, up to 2 alternatives, and a natural-
   language sentence assembled from the highest-magnitude rule contributions.

`DependencyRule` is a genuine `Rule` subclass (used by `ConflictDetector` for eligibility) but
is deliberately excluded from the DecisionEngine's own weighted-sum member vector, matching
the PRD's model decision: "rules score, eligibility gates."

## Why Task categories are an enum, not subclasses

`ACADEMIC`/`PERSONAL`/`WORK`/`EMERGENCY` differ only by a label used for filtering and the
`EmergencyRule` bonus — none of them need a distinct `evaluate()` or extra fields. Subclassing
here would be "inheritance for a label." Inheritance is instead used where it's earned: the
`Rule` hierarchy (8 subclasses, each with genuinely different scoring logic) and the
`DecisionStrategy` hierarchy (2 subclasses, each with a different weight profile).

## Value-semantics What-If simulation

`WhatIfSimulator::run` takes `std::vector<Task>` and `UserState` **by value**. Because neither
type holds polymorphic members (task-category inheritance was rejected), a plain copy
constructor is sufficient and safe — no `clone()`/deep-copy virtual machinery is needed. The
simulator mutates its private copies, runs a `DecisionEngine` on them, and returns the result;
the caller's real `TaskManager`/`UserState` are never touched (verified by
`WhatIfSimulatorTests.cpp`).

## Persistence

CSV for `tasks.csv`/`history.csv` (quoted-field, dependency-free parser in
`persistence/Csv.hpp`), `key=value` text for `user_state.txt`/`settings.txt`. `FileManager`
skips corrupted rows defensively and reports a count rather than crashing or losing the rest
of the file.
