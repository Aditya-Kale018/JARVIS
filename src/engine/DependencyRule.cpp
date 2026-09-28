#include "engine/DependencyRule.hpp"

#include <algorithm>
#include <functional>
#include <unordered_set>
#include <vector>

namespace jarvis {

namespace {
const Task* findTask(const std::vector<Task>& tasks, int id) {
    for (const auto& t : tasks) {
        if (t.id() == id) return &t;
    }
    return nullptr;
}

// Depth-first cycle detection starting from `startId`, walking dependsOn
// edges. Returns true if a cycle reachable from startId is found (PRD §46,
// test T11).
bool hasCycleFrom(const std::vector<Task>& tasks, int startId) {
    std::unordered_set<int> visiting;
    std::unordered_set<int> visited;

    std::function<bool(int)> dfs = [&](int id) -> bool {
        if (visiting.count(id)) return true; // back-edge => cycle
        if (visited.count(id)) return false;
        visiting.insert(id);
        const Task* t = findTask(tasks, id);
        if (t) {
            for (int dep : t->dependsOn()) {
                if (dfs(dep)) return true;
            }
        }
        visiting.erase(id);
        visited.insert(id);
        return false;
    };
    return dfs(startId);
}
} // namespace

RuleResult DependencyRule::evaluate(const Task& task, const UserState& /*state*/) const {
    RuleResult result;
    result.scoreContribution = 100.0;

    if (hasCycleFrom(allTasks_, task.id())) {
        result.passed = false;
        result.blocking = true;
        result.scoreContribution = 0.0;
        result.severity = ConflictSeverity::CRITICAL;
        result.explanation = "Circular dependency detected involving this task.";
        return result;
    }

    for (int depId : task.dependsOn()) {
        const Task* dep = findTask(allTasks_, depId);
        if (!dep) {
            result.passed = false;
            result.blocking = true;
            result.scoreContribution = 0.0;
            result.severity = ConflictSeverity::HIGH;
            result.explanation = "Depends on missing task #" + std::to_string(depId) + ".";
            return result;
        }
        if (dep->status() != TaskStatus::COMPLETED) {
            result.passed = false;
            result.blocking = true;
            result.scoreContribution = 0.0;
            result.severity = ConflictSeverity::HIGH;
            result.explanation = "Depends on incomplete task #" + std::to_string(depId) +
                " (" + dep->title() + ").";
            return result;
        }
    }

    result.explanation = "All dependencies satisfied.";
    return result;
}

} // namespace jarvis
