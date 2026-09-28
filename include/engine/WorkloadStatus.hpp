#pragma once

#include <string>
#include <vector>

#include "core/Task.hpp"
#include "core/UserState.hpp"

namespace jarvis {

enum class WorkloadStatus { LIGHT, NORMAL, HEAVY, OVERLOADED, CRITICAL };

std::string toString(WorkloadStatus status);

struct WorkloadReport {
    int totalPendingMinutes = 0;
    int availableMinutes = 0;
    int highRiskDeadlineCount = 0;
    int mediumRiskDeadlineCount = 0;
    WorkloadStatus status = WorkloadStatus::LIGHT;
    std::string suggestedAction;
};

// PRD §14. Kept as a free-function utility (§76 explicitly allows this
// instead of a class, since it holds no state of its own).
WorkloadReport analyzeWorkload(const std::vector<const Task*>& pendingTasks, const UserState& state);

} // namespace jarvis
