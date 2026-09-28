#include "core/TaskCategory.hpp"

#include <stdexcept>

namespace jarvis {

std::string toString(TaskCategory category) {
    switch (category) {
        case TaskCategory::ACADEMIC: return "ACADEMIC";
        case TaskCategory::PERSONAL: return "PERSONAL";
        case TaskCategory::WORK: return "WORK";
        case TaskCategory::EMERGENCY: return "EMERGENCY";
    }
    return "ACADEMIC";
}

TaskCategory taskCategoryFromString(const std::string& text) {
    if (text == "ACADEMIC") return TaskCategory::ACADEMIC;
    if (text == "PERSONAL") return TaskCategory::PERSONAL;
    if (text == "WORK") return TaskCategory::WORK;
    if (text == "EMERGENCY") return TaskCategory::EMERGENCY;
    throw std::invalid_argument("Unknown TaskCategory: " + text);
}

} // namespace jarvis
