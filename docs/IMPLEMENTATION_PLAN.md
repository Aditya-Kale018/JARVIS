# Implementation Plan (as executed)

Followed the PRD §67 phase order: core domain (Task/UserState) → TaskManager → InputHandler →
FileManager → Rule abstraction → 8 concrete rules → DecisionStrategy (Balanced +
DeadlineFocused) → DecisionEngine → Recommendation/explanation → ConflictDetector →
WorkloadAnalyzer → WhatIfSimulator → HistoryManager → ConsoleInterface/JarvisApp → tests.

## Scope delivered

Implements the PRD §64 "Recommended College Submission Version": the full MVP (§63) plus
ConflictDetector + Conflict Analysis screen, Workload Analysis, WhatIfSimulator,
HistoryManager, the full navigation tree (§40), input validation polish, and both
DecisionStrategy implementations.

## Scope deliberately not implemented (bonus, §65)

- `LowEnergyStrategy` / `LowStressStrategy` / `EmergencyStrategy` — bonus-only per §20/§65
- ANSI colour toggle — plain-ASCII is the required default (§41); colour is optional bonus
- Cross-session productivity summary / plain-text session export

None of these are required for the Recommended version, and the PRD explicitly says no bonus
feature should be started before the core system is complete and tested (§73).

## Deviations from an earlier illustrative PRD passage, per a later refinement

Two places in the PRD state an illustrative rule and then a later section states a different,
more precise one. Per the task instructions ("check later sections before assuming"), the
later/more precise statement was treated as authoritative:

1. **"Deadline already passed" as a hard constraint (§21) vs. the §46 edge-case table.**
   §21 lists "deadline already passed and category is not EMERGENCY" as a hard (exclude
   entirely) constraint. §46's edge-case table, however, says an overdue task is "included
   with CRITICAL risk unless truly impossible (hard-block only past the 3x duration
   threshold)." The two are mutually exclusive as written. This implementation follows §46:
   overdue tasks are still eligible and still rankable (with `DeadlineRule` returning urgency
   100 and a HIGH-severity conflict via `ConflictDetector::detectTaskConflicts`); only the
   dependency and 3x-duration checks are true hard blocks
   (`ConflictDetector::isHardBlocked`).

2. **Emergency-bonus weight redistribution (§17).** The prose says a non-emergency task's
   0.10 emergency weight is "redistributed to other factors," but the worked example directly
   below it computes the final score as a plain weighted sum with the emergency term simply
   omitted (weights summing to 0.90, not 1.0) — landing on 82, matching the reproducible
   arithmetic. Since §17 states its own worked example is "the authoritative, reproducible
   formula the implementation must follow," `DecisionEngine::scoreTask` implements the literal
   sum without redistribution.

Both decisions are called out here and in inline comments at their point of implementation
(`ConflictDetector::isHardBlocked`, `EmergencyRule.hpp`) so they're easy to defend in a viva.
