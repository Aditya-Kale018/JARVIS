#include "engine/ImportanceRule.hpp"

namespace jarvis {

RuleResult ImportanceRule::evaluate(const Task& task, const UserState& /*state*/) const {
    RuleResult result;
    result.scoreContribution = static_cast<double>(task.importance());
    result.explanation = "Importance is rated " + std::to_string(task.importance()) + "/100.";
    return result;
}

} // namespace jarvis
