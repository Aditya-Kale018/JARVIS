#pragma once

#include <string>

#include "engine/ConflictSeverity.hpp"

namespace jarvis {

// Value type (POD-like) returned by every Rule::evaluate() call, per PRD §19.
struct RuleResult {
    double scoreContribution = 0.0; // 0-100 sub-score
    bool passed = true;             // false => soft-fail (penalty already applied)
    bool blocking = false;          // true => hard constraint violated
    ConflictSeverity severity = ConflictSeverity::INFO;
    std::string explanation;
};

} // namespace jarvis
