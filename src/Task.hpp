#pragma once

#include <chrono>
#include <optional>
#include <ostream>
#include <string>
#include <vector>

namespace jarvis {

using TimePoint = std::chrono::system_clock::time_point;

enum class Priority { LOW, MEDIUM, HIGH };
enum class EnergyLevel { LOW, MEDIUM, HIGH };
enum class TaskCategory { ACADEMIC, PERSONAL, WORK, EMERGENCY };
enum class TaskStatus { PENDING, COMPLETED };

std::string toString(Priority p);
Priority priorityFromString(const std::string& str);
double prioritySubScore(Priority priority);

std::string toString(EnergyLevel e);
EnergyLevel energyFromString(const std::string& str);

std::string toString(TaskCategory c);
TaskCategory categoryFromString(const std::string& str);

std::string toString(TaskStatus s);
TaskStatus statusFromString(const std::string& str);

class Task {
public:
    Task(int id,
         std::string title,
         TaskCategory category,
         Priority priority,
         int durationMinutes,
         std::optional<TimePoint> deadline,
         EnergyLevel energyRequired,
         bool requiresLaptop = false,
         std::vector<int> dependsOn = {},
         TaskStatus status = TaskStatus::PENDING);

    int id() const { return id_; }
    const std::string& title() const { return title_; }
    TaskCategory category() const { return category_; }
    Priority priority() const { return priority_; }
    int duration() const { return durationMinutes_; }
    const std::optional<TimePoint>& deadline() const { return deadline_; }
    EnergyLevel energyRequired() const { return energyRequired_; }
    bool requiresLaptop() const { return requiresLaptop_; }
    const std::vector<int>& dependsOn() const { return dependsOn_; }
    TaskStatus status() const { return status_; }

    void setTitle(const std::string& title);
    void setCategory(TaskCategory c) { category_ = c; }
    void setPriority(Priority p) { priority_ = p; }
    void setDuration(int minutes);
    void setDeadline(std::optional<TimePoint> dl) { deadline_ = dl; }
    void setEnergyRequired(EnergyLevel e) { energyRequired_ = e; }
    void setRequiresLaptop(bool req) { requiresLaptop_ = req; }
    void setDependsOn(std::vector<int> deps) { dependsOn_ = std::move(deps); }

    void markCompleted() { status_ = TaskStatus::COMPLETED; }
    void reopen() { status_ = TaskStatus::PENDING; }

private:
    int id_;
    std::string title_;
    TaskCategory category_;
    Priority priority_;
    int durationMinutes_;
    std::optional<TimePoint> deadline_;
    EnergyLevel energyRequired_;
    bool requiresLaptop_;
    std::vector<int> dependsOn_;
    TaskStatus status_;
};

bool operator==(const Task& a, const Task& b);
std::ostream& operator<<(std::ostream& os, const Task& task);

} // namespace jarvis
