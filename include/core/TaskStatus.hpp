#pragma once

#include <string>

namespace jarvis {

enum class TaskStatus { PENDING, COMPLETED, BLOCKED };

std::string toString(TaskStatus status);
TaskStatus taskStatusFromString(const std::string& text);

} // namespace jarvis
