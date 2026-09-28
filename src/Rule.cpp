#include "Rule.hpp"

#include <algorithm>
#include <chrono>
#include <functional>
#include <unordered_set>

namespace jarvis {

// ----------------------------------------------------------------------------
// DeadlineRule
// ----------------------------------------------------------------------------
double DeadlineRule::computeUrgency(const Task& task, const UserState& state, bool* overdue) {
    if (overdue) *overdue = false;
    if (!task.deadline().has_value()) return 10.0;

    TimePoint now = state.currentTime();
    TimePoint dl = *task.deadline();
    if (dl < now) {
        if (overdue) *overdue = true;
        return 100.0;
    }

    auto hoursLeft = std::chrono::duration_cast<std::chrono::hours>(dl - now).count();
    long daysLeft = hoursLeft / 24;

    if (daysLeft <= 0) return 95.0; // Due today
    if (daysLeft <= 3) return 80.0; // Due in 1-3 days
    if (daysLeft <= 7) return 55.0; // Due in 3-7 days
    return 30.0;                    // Due in > 7 days
}

RuleResult DeadlineRule::evaluate(const Task& task, const UserState& state) const {
    RuleResult r;
    bool isOverdue = false;
    r.scoreContribution = computeUrgency(task, state, &isOverdue);

    if (isOverdue) {
        r.passed = false;
        r.explanation = "Deadline has passed (OVERDUE).";
    } else if (r.scoreContribution >= 95.0) {
        r.explanation = "Deadline is TODAY - urgent action required.";
    } else if (r.scoreContribution >= 80.0) {
        r.explanation = "Deadline approaching within 1-3 days.";
    } else if (r.scoreContribution >= 55.0) {
        r.explanation = "Due within a week.";
    } else if (r.scoreContribution >= 30.0) {
        r.explanation = "Deadline is comfortably more than a week away.";
    } else {
        r.explanation = "No deadline specified.";
    }
    return r;
}

// ----------------------------------------------------------------------------
// PriorityRule
// ----------------------------------------------------------------------------
RuleResult PriorityRule::evaluate(const Task& task, const UserState& /*state*/) const {
    RuleResult r;
    r.scoreContribution = prioritySubScore(task.priority());
    r.explanation = "Priority rating: " + toString(task.priority());
    return r;
}

// ----------------------------------------------------------------------------
// EnergyRule (Burnout Prevention)
// ----------------------------------------------------------------------------
RuleResult EnergyRule::evaluate(const Task& task, const UserState& state) const {
    RuleResult r;
    int userTier = (state.energy() <= 33) ? 1 : (state.energy() <= 66 ? 2 : 3);
    int taskTier = (task.energyRequired() == EnergyLevel::LOW) ? 1 :
                   (task.energyRequired() == EnergyLevel::MEDIUM ? 2 : 3);

    int gap = taskTier - userTier;
    double score = 100.0;
    if (gap > 0) score -= (gap * 35.0);

    // Stress penalty: High stress reduces stamina for complex tasks
    double stressPenalty = (state.stress() / 100.0) * 20.0;
    score = std::clamp(score - stressPenalty, 0.0, 100.0);

    r.scoreContribution = score;
    if (gap > 0) {
        r.passed = false;
        r.explanation = "Requires " + toString(task.energyRequired()) +
                        " energy, but your current energy is low. Risk of fatigue.";
    } else {
        r.explanation = "Energy requirement (" + toString(task.energyRequired()) + ") matches your stamina.";
    }
    return r;
}

// ----------------------------------------------------------------------------
// TimeRule
// ----------------------------------------------------------------------------
RuleResult TimeRule::evaluate(const Task& task, const UserState& state) const {
    RuleResult r;
    if (task.duration() <= state.availableTime()) {
        r.scoreContribution = 100.0;
        r.explanation = "Fits within your available " + std::to_string(state.availableTime()) + " min.";
    } else {
        int over = task.duration() - state.availableTime();
        r.scoreContribution = std::max(0.0, 100.0 - (over * 2.0));
        r.passed = false;
        r.explanation = "Requires " + std::to_string(task.duration()) + " min (exceeds available by " +
                        std::to_string(over) + " min).";
    }
    return r;
}

// ----------------------------------------------------------------------------
// BatteryRule
// ----------------------------------------------------------------------------
RuleResult BatteryRule::evaluate(const Task& task, const UserState& state) const {
    RuleResult r;
    if (!task.requiresLaptop()) {
        r.scoreContribution = 100.0;
        r.explanation = "Does not require a laptop.";
        return r;
    }
    if (state.batteryPercent() >= 25) {
        r.scoreContribution = 100.0;
        r.explanation = "Battery level (" + std::to_string(state.batteryPercent()) + "%) is sufficient.";
    } else {
        r.scoreContribution = (state.batteryPercent() / 25.0) * 100.0;
        r.passed = false;
        r.explanation = "Battery critically low (" + std::to_string(state.batteryPercent()) + "%).";
    }
    return r;
}

// ----------------------------------------------------------------------------
// EmergencyRule
// ----------------------------------------------------------------------------
RuleResult EmergencyRule::evaluate(const Task& task, const UserState& /*state*/) const {
    RuleResult r;
    if (task.category() == TaskCategory::EMERGENCY) {
        r.scoreContribution = 100.0;
        r.explanation = "EMERGENCY category item - high urgency.";
    } else {
        r.scoreContribution = 0.0;
        r.explanation = "Standard category item.";
    }
    return r;
}

// ----------------------------------------------------------------------------
// DependencyRule (Graph Cycle & Prerequisite Checks)
// ----------------------------------------------------------------------------
DependencyRule::DependencyRule(const std::vector<Task>& allTasks)
    : allTasks_(allTasks) {}

bool DependencyRule::hasCycle(const std::vector<Task>& tasks, int startId) {
    std::unordered_set<int> visited;
    std::unordered_set<int> inStack;

    std::function<bool(int)> dfs = [&](int id) -> bool {
        if (inStack.count(id)) return true;
        if (visited.count(id)) return false;

        visited.insert(id);
        inStack.insert(id);

        for (const auto& t : tasks) {
            if (t.id() == id) {
                for (int dep : t.dependsOn()) {
                    if (dfs(dep)) return true;
                }
                break;
            }
        }
        inStack.erase(id);
        return false;
    };

    return dfs(startId);
}

RuleResult DependencyRule::evaluate(const Task& task, const UserState& /*state*/) const {
    RuleResult r;
    r.scoreContribution = 100.0;

    if (hasCycle(allTasks_, task.id())) {
        r.passed = false;
        r.blocking = true;
        r.scoreContribution = 0.0;
        r.explanation = "Circular dependency detected! Prerequisite chain loops back on itself.";
        return r;
    }

    for (int depId : task.dependsOn()) {
        bool found = false;
        for (const auto& t : allTasks_) {
            if (t.id() == depId) {
                found = true;
                if (t.status() != TaskStatus::COMPLETED) {
                    r.passed = false;
                    r.blocking = true;
                    r.scoreContribution = 0.0;
                    r.explanation = "Prerequisite Task #" + std::to_string(depId) + " (\"" + t.title() + "\") is not yet completed.";
                    return r;
                }
                break;
            }
        }
        if (!found) {
            r.passed = false;
            r.blocking = true;
            r.scoreContribution = 0.0;
            r.explanation = "Depends on missing Task #" + std::to_string(depId);
            return r;
        }
    }

    r.explanation = "All prerequisites satisfied.";
    return r;
}

} // namespace jarvis
