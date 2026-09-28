#pragma once

#include <string>
#include <vector>

#include "engine/ConflictSeverity.hpp"

namespace jarvis {

enum class ConflictType {
    INSUFFICIENT_TIME,
    DEADLINE_PASSED,
    TIME_BEFORE_DEADLINE,
    ENERGY_EXCEEDED,
    CRITICAL_BATTERY,
    INCOMPLETE_DEPENDENCY,
    CIRCULAR_DEPENDENCY,
    HIGH_PRIORITY_CONTENTION,
    WORKLOAD_EXCEEDS_TIME,
};

std::string toString(ConflictType type);

// Value type produced by ConflictDetector (PRD §15/§26).
struct Conflict {
    ConflictType type;
    ConflictSeverity severity;
    std::vector<int> affectedTaskIds;
    std::string message;
};

} // namespace jarvis
