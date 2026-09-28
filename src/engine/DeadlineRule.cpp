#include "engine/DeadlineRule.hpp"

#include <chrono>

namespace jarvis {

namespace {
using namespace std::chrono;

long daysBetween(TimePoint from, TimePoint to) {
    auto diff = duration_cast<hours>(to - from).count();
    // Round toward zero on the day boundary; a fraction of a day still
    // counts as "due today" if diff is small and positive.
    return diff / 24;
}
} // namespace

double DeadlineRule::urgencySubScore(const Task& task, const UserState& state, bool* isOverdue) {
    if (isOverdue) *isOverdue = false;
    if (!task.deadline().has_value()) {
        return 10.0; // No deadline
    }
    TimePoint now = state.currentTime();
    TimePoint deadline = *task.deadline();
    if (deadline < now) {
        if (isOverdue) *isOverdue = true;
        return 100.0; // Overdue
    }
    long days = daysBetween(now, deadline);
    if (days <= 0) return 95.0;       // Due today
    if (days <= 3) return 80.0;       // Due in 1-3 days
    if (days <= 7) return 55.0;       // Due in 3-7 days
    return 30.0;                      // Due in > 7 days
}

RuleResult DeadlineRule::evaluate(const Task& task, const UserState& state) const {
    RuleResult result;
    bool overdue = false;
    result.scoreContribution = urgencySubScore(task, state, &overdue);
    if (overdue) {
        result.passed = false;
        result.severity = ConflictSeverity::HIGH;
        result.explanation = "Deadline has already passed (overdue).";
    } else if (result.scoreContribution >= 95.0) {
        result.explanation = "Deadline is today (urgency " +
            std::to_string(static_cast<int>(result.scoreContribution)) + "/100).";
    } else if (result.scoreContribution >= 80.0) {
        result.explanation = "Deadline is within 1-3 days (urgency " +
            std::to_string(static_cast<int>(result.scoreContribution)) + "/100).";
    } else if (result.scoreContribution >= 55.0) {
        result.explanation = "Deadline is within a week (urgency " +
            std::to_string(static_cast<int>(result.scoreContribution)) + "/100).";
    } else if (result.scoreContribution >= 30.0) {
        result.explanation = "Deadline is more than a week away (urgency " +
            std::to_string(static_cast<int>(result.scoreContribution)) + "/100).";
    } else {
        result.explanation = "No deadline set.";
    }
    return result;
}

} // namespace jarvis
