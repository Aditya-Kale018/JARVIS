#include "core/Task.hpp"

#include "core/Exceptions.hpp"

namespace jarvis {

namespace {
constexpr std::size_t kMaxTextLength = 200; // PRD §46: truncate, don't reject.

std::string truncate(std::string text) {
    if (text.size() > kMaxTextLength) {
        text.resize(kMaxTextLength);
    }
    return text;
}
} // namespace

Task::Task(int id,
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
           std::optional<TimePoint> completedAt)
    : id_(id),
      title_(truncate(title)),
      description_(truncate(description)),
      category_(category),
      priority_(priority),
      importance_(importance),
      deadline_(deadline),
      estimatedDurationMinutes_(estimatedDurationMinutes),
      difficulty_(difficulty),
      energyRequired_(energyRequired),
      requiresLaptop_(requiresLaptop),
      requiredResources_(std::move(requiredResources)),
      dependsOn_(std::move(dependsOn)),
      status_(status),
      createdAt_(createdAt),
      completedAt_(completedAt) {
    if (title_.empty()) {
        throw InvalidTaskException("Task title must not be empty.");
    }
    if (estimatedDurationMinutes_ <= 0) {
        throw InvalidTaskException("Task duration must be a positive number of minutes.");
    }
    if (importance_ < 0 || importance_ > 100) {
        throw InvalidTaskException("Task importance must be between 0 and 100.");
    }
    if (difficulty_ < 0 || difficulty_ > 100) {
        throw InvalidTaskException("Task difficulty must be between 0 and 100.");
    }
}

void Task::setTitle(const std::string& title) {
    std::string cleaned = truncate(title);
    if (cleaned.empty()) {
        throw InvalidTaskException("Task title must not be empty.");
    }
    title_ = cleaned;
}

void Task::setImportance(int importance) {
    if (importance < 0 || importance > 100) {
        throw InvalidTaskException("Task importance must be between 0 and 100.");
    }
    importance_ = importance;
}

void Task::setEstimatedDurationMinutes(int minutes) {
    if (minutes <= 0) {
        throw InvalidTaskException("Task duration must be a positive number of minutes.");
    }
    estimatedDurationMinutes_ = minutes;
}

void Task::setDifficulty(int difficulty) {
    if (difficulty < 0 || difficulty > 100) {
        throw InvalidTaskException("Task difficulty must be between 0 and 100.");
    }
    difficulty_ = difficulty;
}

void Task::markCompleted(TimePoint when) {
    status_ = TaskStatus::COMPLETED;
    completedAt_ = when;
}

void Task::reopen() {
    status_ = TaskStatus::PENDING;
    completedAt_ = std::nullopt;
}

bool operator==(const Task& lhs, const Task& rhs) {
    return lhs.id() == rhs.id();
}

std::ostream& operator<<(std::ostream& os, const Task& task) {
    os << "#" << task.id() << " [" << toString(task.status()) << "] " << task.title()
       << " (" << toString(task.category()) << ", " << toString(task.priority())
       << ", " << task.estimatedDurationMinutes() << " min)";
    return os;
}

} // namespace jarvis
