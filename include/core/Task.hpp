#pragma once

#include <chrono>
#include <optional>
#include <ostream>
#include <set>
#include <string>
#include <vector>

#include "core/EnergyLevel.hpp"
#include "core/Priority.hpp"
#include "core/TaskCategory.hpp"
#include "core/TaskStatus.hpp"

namespace jarvis {

using TimePoint = std::chrono::system_clock::time_point;

// Domain entity representing one task. Task categories are modelled as a
// plain enum field rather than subclasses (PRD §12): none of the four
// categories require distinct evaluate()-time behaviour, only a label used
// for filtering and the EmergencyRule bonus, so inheritance would be
// "inheritance for a label" — a well-known anti-pattern.
class Task {
public:
    // Validating constructor: throws InvalidTaskException on empty title or
    // non-positive duration (PRD §37, edge cases T01/T02).
    Task(int id,
         std::string title,
         std::string description,
         TaskCategory category,
         Priority priority,
         int importance,
         std::optional<TimePoint> deadline,
         int estimatedDurationMinutes,
         int difficulty,
         EnergyLevel energyRequired,
         bool requiresLaptop,
         std::set<std::string> requiredResources,
         std::vector<int> dependsOn,
         TaskStatus status,
         TimePoint createdAt,
         std::optional<TimePoint> completedAt);

    int id() const { return id_; }
    const std::string& title() const { return title_; }
    const std::string& description() const { return description_; }
    TaskCategory category() const { return category_; }
    Priority priority() const { return priority_; }
    int importance() const { return importance_; }
    const std::optional<TimePoint>& deadline() const { return deadline_; }
    int estimatedDurationMinutes() const { return estimatedDurationMinutes_; }
    int difficulty() const { return difficulty_; }
    EnergyLevel energyRequired() const { return energyRequired_; }
    bool requiresLaptop() const { return requiresLaptop_; }
    const std::set<std::string>& requiredResources() const { return requiredResources_; }
    const std::vector<int>& dependsOn() const { return dependsOn_; }
    TaskStatus status() const { return status_; }
    TimePoint createdAt() const { return createdAt_; }
    const std::optional<TimePoint>& completedAt() const { return completedAt_; }

    // Validated setters, used by "Edit Task" and "Mark Complete/Reopen".
    void setTitle(const std::string& title);
    void setDescription(const std::string& description) { description_ = description; }
    void setCategory(TaskCategory category) { category_ = category; }
    void setPriority(Priority priority) { priority_ = priority; }
    void setImportance(int importance);
    void setDeadline(std::optional<TimePoint> deadline) { deadline_ = deadline; }
    void setEstimatedDurationMinutes(int minutes);
    void setDifficulty(int difficulty);
    void setEnergyRequired(EnergyLevel level) { energyRequired_ = level; }
    void setRequiresLaptop(bool value) { requiresLaptop_ = value; }
    void setRequiredResources(std::set<std::string> resources) { requiredResources_ = std::move(resources); }
    void setDependsOn(std::vector<int> deps) { dependsOn_ = std::move(deps); }

    void markCompleted(TimePoint when);
    void reopen();

private:
    int id_;
    std::string title_;
    std::string description_;
    TaskCategory category_;
    Priority priority_;
    int importance_;
    std::optional<TimePoint> deadline_;
    int estimatedDurationMinutes_;
    int difficulty_;
    EnergyLevel energyRequired_;
    bool requiresLaptop_;
    std::set<std::string> requiredResources_;
    std::vector<int> dependsOn_;
    TaskStatus status_;
    TimePoint createdAt_;
    std::optional<TimePoint> completedAt_;
};

// Identity comparison (by id), used by find_if/dedup — not full field
// equality (PRD §36).
bool operator==(const Task& lhs, const Task& rhs);
std::ostream& operator<<(std::ostream& os, const Task& task);

} // namespace jarvis
