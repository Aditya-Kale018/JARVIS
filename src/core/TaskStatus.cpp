#include "core/TaskStatus.hpp"

#include <stdexcept>

namespace jarvis {

std::string toString(TaskStatus status) {
    switch (status) {
        case TaskStatus::PENDING: return "PENDING";
        case TaskStatus::COMPLETED: return "COMPLETED";
        case TaskStatus::BLOCKED: return "BLOCKED";
    }
    return "PENDING";
}

TaskStatus taskStatusFromString(const std::string& text) {
    if (text == "PENDING") return TaskStatus::PENDING;
    if (text == "COMPLETED") return TaskStatus::COMPLETED;
    if (text == "BLOCKED") return TaskStatus::BLOCKED;
    throw std::invalid_argument("Unknown TaskStatus: " + text);
}

} // namespace jarvis
