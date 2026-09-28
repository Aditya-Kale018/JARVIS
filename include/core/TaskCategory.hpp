#pragma once

#include <string>

namespace jarvis {

enum class TaskCategory { ACADEMIC, PERSONAL, WORK, EMERGENCY };

std::string toString(TaskCategory category);
TaskCategory taskCategoryFromString(const std::string& text);

} // namespace jarvis
