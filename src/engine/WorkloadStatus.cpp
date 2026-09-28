#include "engine/WorkloadStatus.hpp"

#include "engine/DeadlineRule.hpp"

namespace jarvis {

std::string toString(WorkloadStatus status) {
    switch (status) {
        case WorkloadStatus::LIGHT: return "LIGHT";
        case WorkloadStatus::NORMAL: return "NORMAL";
        case WorkloadStatus::HEAVY: return "HEAVY";
        case WorkloadStatus::OVERLOADED: return "OVERLOADED";
        case WorkloadStatus::CRITICAL: return "CRITICAL";
    }
    return "LIGHT";
}

WorkloadReport analyzeWorkload(const std::vector<const Task*>& pendingTasks, const UserState& state) {
    WorkloadReport report;
    report.availableMinutes = state.availableTimeMinutes();

    bool anyOverdueHighPriority = false;
    for (const Task* task : pendingTasks) {
        report.totalPendingMinutes += task->estimatedDurationMinutes();

        bool overdue = false;
        double urgency = DeadlineRule::urgencySubScore(*task, state, &overdue);
        if (urgency >= 80.0) {
            ++report.highRiskDeadlineCount;
        } else if (urgency >= 55.0 && urgency < 80.0) {
            ++report.mediumRiskDeadlineCount;
        }
        if (overdue && task->priority() == Priority::HIGH) {
            anyOverdueHighPriority = true;
        }
    }

    double ratio = report.availableMinutes > 0
        ? (100.0 * report.totalPendingMinutes / report.availableMinutes)
        : (report.totalPendingMinutes > 0 ? 1000.0 : 0.0);

    if (anyOverdueHighPriority || ratio > 250.0) {
        report.status = WorkloadStatus::CRITICAL;
        report.suggestedAction = "Address overdue high-priority tasks immediately.";
    } else if (ratio >= 151.0 || report.highRiskDeadlineCount >= 2) {
        report.status = WorkloadStatus::OVERLOADED;
        report.suggestedAction = "Focus on deadline-sensitive tasks; consider deferring low-priority items.";
    } else if (ratio >= 101.0 || report.highRiskDeadlineCount >= 1) {
        report.status = WorkloadStatus::HEAVY;
        report.suggestedAction = "Prioritize tasks with the nearest deadlines today.";
    } else if (ratio >= 51.0) {
        report.status = WorkloadStatus::NORMAL;
        report.suggestedAction = "Workload is manageable; proceed with your top recommendation.";
    } else {
        report.status = WorkloadStatus::LIGHT;
        report.suggestedAction = "Workload is light; a good time to get ahead or rest.";
    }

    return report;
}

} // namespace jarvis
