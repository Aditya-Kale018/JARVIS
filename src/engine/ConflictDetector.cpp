#include "engine/ConflictDetector.hpp"

#include <chrono>
#include <numeric>

#include "engine/DependencyRule.hpp"
#include "engine/EnergyRule.hpp"

namespace jarvis {

namespace {
using namespace std::chrono;
}

bool ConflictDetector::isHardBlocked(const Task& task,
                                      const std::vector<Task>& allTasks,
                                      const UserState& state) const {
    DependencyRule depRule(allTasks);
    RuleResult depResult = depRule.evaluate(task, state);
    if (depResult.blocking) return true;

    // Truly impossible today: duration exceeds available time by more than
    // 3x (PRD §21) — distinct from merely "tight", which is a soft penalty.
    if (task.estimatedDurationMinutes() > 3 * state.availableTimeMinutes()) {
        return true;
    }
    return false;
}

std::vector<Conflict> ConflictDetector::detectTaskConflicts(const Task& task, const UserState& state) const {
    std::vector<Conflict> conflicts;

    if (task.deadline().has_value() && *task.deadline() < state.currentTime()) {
        ConflictSeverity severity = task.priority() == Priority::HIGH ? ConflictSeverity::CRITICAL
                                                                       : ConflictSeverity::HIGH;
        conflicts.push_back(Conflict{ConflictType::DEADLINE_PASSED, severity, {task.id()},
            "\"" + task.title() + "\" is overdue."});
    } else if (task.deadline().has_value()) {
        auto minutesLeft = duration_cast<minutes>(*task.deadline() - state.currentTime()).count();
        if (minutesLeft < task.estimatedDurationMinutes()) {
            conflicts.push_back(Conflict{ConflictType::TIME_BEFORE_DEADLINE, ConflictSeverity::HIGH,
                {task.id()},
                "\"" + task.title() + "\" needs " + std::to_string(task.estimatedDurationMinutes()) +
                    " min but only " + std::to_string(minutesLeft) + " min remain before its deadline."});
        }
    }

    if (task.estimatedDurationMinutes() > state.availableTimeMinutes() &&
        task.estimatedDurationMinutes() <= 3 * state.availableTimeMinutes()) {
        conflicts.push_back(Conflict{ConflictType::INSUFFICIENT_TIME, ConflictSeverity::MEDIUM,
            {task.id()},
            "Requires " + std::to_string(task.estimatedDurationMinutes()) + " min but only " +
                std::to_string(state.availableTimeMinutes()) + " min available."});
    }

    EnergyRule energyRule;
    RuleResult energyResult = energyRule.evaluate(task, state);
    if (!energyResult.passed && energyResult.severity >= ConflictSeverity::MEDIUM) {
        conflicts.push_back(Conflict{ConflictType::ENERGY_EXCEEDED, energyResult.severity,
            {task.id()}, energyResult.explanation});
    }

    if (task.requiresLaptop() && state.batteryPercent() < 10) {
        conflicts.push_back(Conflict{ConflictType::CRITICAL_BATTERY, ConflictSeverity::CRITICAL,
            {task.id()}, "Laptop required and battery is below 10%."});
    }

    return conflicts;
}

std::vector<Conflict> ConflictDetector::detectWorkloadConflicts(const std::vector<const Task*>& pending,
                                                                  const UserState& state) const {
    std::vector<Conflict> conflicts;

    int totalMinutes = 0;
    std::vector<int> highPriorityIds;
    int highPriorityMinutes = 0;
    for (const Task* task : pending) {
        totalMinutes += task->estimatedDurationMinutes();
        if (task->priority() == Priority::HIGH) {
            highPriorityIds.push_back(task->id());
            highPriorityMinutes += task->estimatedDurationMinutes();
        }
    }

    if (totalMinutes > state.availableTimeMinutes()) {
        conflicts.push_back(Conflict{ConflictType::WORKLOAD_EXCEEDS_TIME, ConflictSeverity::MEDIUM,
            {}, "Total pending work (" + std::to_string(totalMinutes) +
                " min) exceeds available time (" + std::to_string(state.availableTimeMinutes()) + " min)."});
    }

    if (highPriorityIds.size() >= 2 && highPriorityMinutes > state.availableTimeMinutes()) {
        conflicts.push_back(Conflict{ConflictType::HIGH_PRIORITY_CONTENTION, ConflictSeverity::HIGH,
            highPriorityIds,
            std::to_string(highPriorityIds.size()) +
                " HIGH-priority tasks are competing for insufficient shared time."});
    }

    return conflicts;
}

std::vector<Conflict> ConflictDetector::detectAll(const std::vector<Task>& allTasks, const UserState& state) const {
    std::vector<Conflict> conflicts;
    DependencyRule depRule(allTasks);

    std::vector<const Task*> pending;
    for (const Task& task : allTasks) {
        if (task.status() != TaskStatus::PENDING) continue;
        pending.push_back(&task);

        RuleResult depResult = depRule.evaluate(task, state);
        if (depResult.blocking) {
            ConflictType type = depResult.explanation.find("Circular") != std::string::npos
                ? ConflictType::CIRCULAR_DEPENDENCY
                : ConflictType::INCOMPLETE_DEPENDENCY;
            conflicts.push_back(Conflict{type, ConflictSeverity::CRITICAL, {task.id()}, depResult.explanation});
        }

        for (auto& c : detectTaskConflicts(task, state)) conflicts.push_back(c);
    }

    for (auto& c : detectWorkloadConflicts(pending, state)) conflicts.push_back(c);
    return conflicts;
}

} // namespace jarvis
