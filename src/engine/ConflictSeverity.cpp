#include "engine/ConflictSeverity.hpp"

namespace jarvis {

std::string toString(ConflictSeverity severity) {
    switch (severity) {
        case ConflictSeverity::INFO: return "INFO";
        case ConflictSeverity::LOW: return "LOW";
        case ConflictSeverity::MEDIUM: return "MEDIUM";
        case ConflictSeverity::HIGH: return "HIGH";
        case ConflictSeverity::CRITICAL: return "CRITICAL";
    }
    return "INFO";
}

} // namespace jarvis
