#include "engine/PriorityRule.hpp"

namespace jarvis {

RuleResult PriorityRule::evaluate(const Task& task, const UserState& /*state*/) const {
    RuleResult result;
    result.scoreContribution = prioritySubScore(task.priority());
    result.explanation = "Priority is " + toString(task.priority()) + ".";
    return result;
}

} // namespace jarvis
