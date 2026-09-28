#pragma once

#include <optional>
#include <string>
#include <vector>

#include "core/Task.hpp"
#include "core/UserState.hpp"
#include "engine/DecisionEngine.hpp"
#include "engine/Recommendation.hpp"

namespace jarvis {

enum class HypotheticalType { CHANGE_STATE, DELAY_TASK, COMPLETE_TASK_FIRST, SKIP_TASK };

struct Hypothetical {
    HypotheticalType type;
    std::optional<int> targetTaskId;   // DELAY_TASK / COMPLETE_TASK_FIRST / SKIP_TASK
    std::optional<int> delayMinutes;   // DELAY_TASK: shift deadline forward by this many minutes
    std::optional<UserState> newState; // CHANGE_STATE
};

struct SimulationOutcome {
    Recommendation recommendation;
    int simulatedAvailableMinutes = 0; // may be negative — a deficit, per PRD §25
    std::vector<std::string> impactNotes;
};

// Hypothetical evaluation (PRD §24/§26). Never touches the real
// TaskManager/UserState: it works purely on value-semantics copies supplied
// by the caller, which is safe here because Task/UserState hold no
// polymorphic members (task-category inheritance was rejected, §12) and a
// simple copy is therefore sufficient — no clone()/deep-copy machinery
// needed. Uses a DecisionEngine by reference (aggregation, not ownership).
class WhatIfSimulator {
public:
    SimulationOutcome run(std::vector<Task> tasksCopy,
                           UserState stateCopy,
                           const Hypothetical& hypothetical,
                           const DecisionEngine& engine) const;
};

} // namespace jarvis
