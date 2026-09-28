#pragma once

#include <vector>

#include "core/Task.hpp"
#include "core/UserState.hpp"
#include "engine/Conflict.hpp"

namespace jarvis {

// Hard/soft constraint checks (PRD §15/§21/§26). Reads Task/UserState but
// owns neither (association, PRD §28).
class ConflictDetector {
public:
    // True hard-eligibility blockers only: incomplete/circular dependency,
    // and duration exceeding available time by more than 3x. Corresponds to
    // PRD §21's eligibility gate (deadline-passed alone is NOT a hard block,
    // per the later refinement in the §46 edge-case table).
    bool isHardBlocked(const Task& task, const std::vector<Task>& allTasks, const UserState& state) const;

    // Per-task soft/informational conflicts (does not include hard blocks).
    std::vector<Conflict> detectTaskConflicts(const Task& task, const UserState& state) const;

    // Workload-level conflicts across all pending tasks (multiple HIGH
    // priority tasks competing, total workload exceeding available time).
    std::vector<Conflict> detectWorkloadConflicts(const std::vector<const Task*>& pending,
                                                   const UserState& state) const;

    // All conflicts (hard-block reasons included as CRITICAL conflicts, plus
    // soft conflicts and workload-level conflicts) across the whole task set.
    std::vector<Conflict> detectAll(const std::vector<Task>& allTasks, const UserState& state) const;
};

} // namespace jarvis
