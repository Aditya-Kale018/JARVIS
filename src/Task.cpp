#include "Task.hpp"

#include <algorithm>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace jarvis {

std::string toString(Priority p) {
    switch (p) {
        case Priority::LOW: return "LOW";
        case Priority::MEDIUM: return "MEDIUM";
        case Priority::HIGH: return "HIGH";
    }
    return "LOW";
}

Priority priorityFromString(const std::string& str) {
    if (str == "HIGH") return Priority::HIGH;
    if (str == "MEDIUM") return Priority::MEDIUM;
    return Priority::LOW;
}

double prioritySubScore(Priority priority) {
    switch (priority) {
        case Priority::LOW: return 30.0;
        case Priority::MEDIUM: return 65.0;
        case Priority::HIGH: return 100.0;
    }
    return 30.0;
}

std::string toString(EnergyLevel e) {
    switch (e) {
        case EnergyLevel::LOW: return "LOW";
        case EnergyLevel::MEDIUM: return "MEDIUM";
        case EnergyLevel::HIGH: return "HIGH";
    }
    return "LOW";
}

EnergyLevel energyFromString(const std::string& str) {
    if (str == "HIGH") return EnergyLevel::HIGH;
    if (str == "MEDIUM") return EnergyLevel::MEDIUM;
    return EnergyLevel::LOW;
}

std::string toString(TaskCategory c) {
    switch (c) {
        case TaskCategory::ACADEMIC: return "ACADEMIC";
        case TaskCategory::PERSONAL: return "PERSONAL";
        case TaskCategory::WORK: return "WORK";
        case TaskCategory::EMERGENCY: return "EMERGENCY";
    }
    return "ACADEMIC";
}

TaskCategory categoryFromString(const std::string& str) {
    if (str == "EMERGENCY") return TaskCategory::EMERGENCY;
    if (str == "WORK") return TaskCategory::WORK;
    if (str == "PERSONAL") return TaskCategory::PERSONAL;
    return TaskCategory::ACADEMIC;
}

std::string toString(TaskStatus s) {
    return (s == TaskStatus::COMPLETED) ? "COMPLETED" : "PENDING";
}

TaskStatus statusFromString(const std::string& str) {
    return (str == "COMPLETED") ? TaskStatus::COMPLETED : TaskStatus::PENDING;
}

Task::Task(int id,
           std::string title,
           TaskCategory category,
           Priority priority,
           int durationMinutes,
           std::optional<TimePoint> deadline,
           EnergyLevel energyRequired,
           bool requiresLaptop,
           std::vector<int> dependsOn,
           TaskStatus status)
    : id_(id),
      category_(category),
      priority_(priority),
      deadline_(deadline),
      energyRequired_(energyRequired),
      requiresLaptop_(requiresLaptop),
      dependsOn_(std::move(dependsOn)),
      status_(status) {
    setTitle(title);
    setDuration(durationMinutes);
}

void Task::setTitle(const std::string& title) {
    std::string cleaned = title;
    if (cleaned.size() > 100) cleaned.resize(100);
    if (cleaned.empty()) throw std::invalid_argument("Task title must not be empty.");
    title_ = cleaned;
}

void Task::setDuration(int minutes) {
    if (minutes <= 0) throw std::invalid_argument("Task duration must be positive.");
    durationMinutes_ = minutes;
}

bool operator==(const Task& a, const Task& b) {
    return a.id() == b.id();
}

std::ostream& operator<<(std::ostream& os, const Task& task) {
    os << "#" << task.id() << " [" << toString(task.status()) << "] "
       << task.title() << " (" << toString(task.category()) << ", "
       << toString(task.priority()) << ", " << task.duration() << " min)";
    return os;
}

} // namespace jarvis
