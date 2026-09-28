#include "engine/Conflict.hpp"

namespace jarvis {

std::string toString(ConflictType type) {
    switch (type) {
        case ConflictType::INSUFFICIENT_TIME: return "Insufficient Time";
        case ConflictType::DEADLINE_PASSED: return "Deadline Passed";
        case ConflictType::TIME_BEFORE_DEADLINE: return "Insufficient Time Before Deadline";
        case ConflictType::ENERGY_EXCEEDED: return "Energy Exceeded";
        case ConflictType::CRITICAL_BATTERY: return "Critical Battery";
        case ConflictType::INCOMPLETE_DEPENDENCY: return "Incomplete Dependency";
        case ConflictType::CIRCULAR_DEPENDENCY: return "Circular Dependency";
        case ConflictType::HIGH_PRIORITY_CONTENTION: return "High-Priority Contention";
        case ConflictType::WORKLOAD_EXCEEDS_TIME: return "Workload Exceeds Available Time";
    }
    return "Unknown";
}

} // namespace jarvis
