#include "core/Priority.hpp"

#include <stdexcept>

namespace jarvis {

std::string toString(Priority priority) {
    switch (priority) {
        case Priority::LOW: return "LOW";
        case Priority::MEDIUM: return "MEDIUM";
        case Priority::HIGH: return "HIGH";
    }
    return "LOW";
}

Priority priorityFromString(const std::string& text) {
    if (text == "LOW") return Priority::LOW;
    if (text == "MEDIUM") return Priority::MEDIUM;
    if (text == "HIGH") return Priority::HIGH;
    throw std::invalid_argument("Unknown Priority: " + text);
}

double prioritySubScore(Priority priority) {
    switch (priority) {
        case Priority::LOW: return 30.0;
        case Priority::MEDIUM: return 65.0;
        case Priority::HIGH: return 100.0;
    }
    return 30.0;
}

} // namespace jarvis
