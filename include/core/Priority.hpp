#pragma once

#include <string>

namespace jarvis {

enum class Priority { LOW, MEDIUM, HIGH };

std::string toString(Priority priority);
Priority priorityFromString(const std::string& text);

// LOW=30, MEDIUM=65, HIGH=100 per PRD §17 scoring table.
double prioritySubScore(Priority priority);

} // namespace jarvis
