# PRD Summary — J.A.R.V.I.S.

This is a condensed reference to the governing Product Requirements Document (the original is
a 44-page, 78-section document supplied for this project). It captures the decisions that
shaped the implementation; consult the original PRD for full section text, sample
transcripts, and the full viva question bank.

## What JARVIS is

A local, offline, terminal-based C++17 application that recommends **what to do right now**
from a task list, given the user's current energy/stress/time/battery. All reasoning is
deterministic, hand-written rule logic — no ML, no LLM, no network, no database server.

## Core requirements implemented

- **Task management**: add/edit/delete/complete/reopen/search/filter/sort (PRD §11)
- **UserState capture**: energy, stress, availableTimeMinutes, batteryPercent (PRD §10)
- **8 scoring/blocking rules** behind a common `Rule` interface (PRD §19)
- **2 decision strategies** (Balanced, DeadlineFocused) as thin weight profiles (PRD §20)
- **Eligibility (hard) vs. conflict (soft) constraints** (PRD §21/§15)
- **Risk analysis** (5-band LOW..CRITICAL) (PRD §22)
- **Explanation engine** — condensed sentence + detailed per-rule breakdown (PRD §23)
- **What-If simulation** on value-semantics copies, never mutating real data (PRD §24/§25)
- **Workload analysis** (5-band LIGHT..CRITICAL) (PRD §14)
- **CSV/text persistence** with defensive corrupted-row handling (PRD §31-33)
- **Decision history log** (PRD §26)
- **Full terminal navigation tree** (PRD §40)
- **Deterministic 5-step tie-break chain** (PRD §47)

## Class architecture (PRD §26-27)

`Task`, `UserState`, `TaskManager`, `Rule` (abstract) + 8 concrete rules, `RuleResult`,
`DecisionStrategy` (abstract) + 2 concrete strategies, `DecisionEngine`, `ConflictDetector`,
`Conflict`, `Recommendation`, `WhatIfSimulator`, `HistoryEntry`/`HistoryManager`,
`FileManager`, `Settings`, `ConsoleInterface`, `InputHandler`, `User`, `JarvisApp`.

Rejected by design (PRD §12/§26/§30): `AcademicTask`/`PersonalTask`/`WorkTask`/`EmergencyTask`
subclasses (category is a plain enum field), a separate `StressRule` class (folded into
`EnergyRule`), a full multi-strategy hierarchy beyond two strategies, and the
Factory/Command/Observer patterns (none of their preconditions exist in this product).

## Scoring model (PRD §17)

Weighted sum of 7 sub-scores (0-100 each): Deadline urgency (0.25), Priority (0.15),
Importance (0.10), Time compatibility (0.15), Energy compatibility (0.15), Battery/resource
compatibility (0.10), Emergency bonus (0.10). Deadline urgency itself is a piecewise table
(PRD §18), not a continuous formula, for viva-explainability and exact-value testability.

## Where this implementation resolved an internal PRD ambiguity

See `docs/IMPLEMENTATION_PLAN.md`, "Deviations from an earlier illustrative PRD passage" —
two places where a later/more precise PRD statement was followed over an earlier illustrative
one, per the project's own instruction to prefer later refinements.

## MVP vs. Recommended vs. Bonus (PRD §63-66)

This build targets the **Recommended College Submission Version** (§64): MVP plus
ConflictDetector, Workload Analysis, WhatIfSimulator, HistoryManager, the full nav tree, and
both decision strategies. Bonus features (§65) — extra strategies, ANSI colour, session
export — are intentionally not implemented, per §73's scope-risk guidance to not start bonus
work before the core system is complete and tested.
