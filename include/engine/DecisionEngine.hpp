#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "core/Task.hpp"
#include "core/UserState.hpp"
#include "engine/Conflict.hpp"
#include "engine/ConflictDetector.hpp"
#include "engine/DecisionStrategy.hpp"
#include "engine/Recommendation.hpp"
#include "engine/Rule.hpp"
#include "engine/RiskLevel.hpp"

namespace jarvis {

// Per-task scoring breakdown, used both for ranking and for the "Detailed
// Analysis" screen (PRD §23). Copies the small tie-break-relevant fields
// rather than holding a Task* so results stay valid after evaluate() returns.
struct TaskEvaluation {
    int taskId = -1;
    std::string title;
    double score = 0.0;
    RiskLevel risk = RiskLevel::LOW;
    std::vector<RuleResult> ruleResults; // fixed order: Deadline,Priority,Importance,Time,Energy,Battery,Emergency
    std::optional<TimePoint> deadline;
    Priority priority = Priority::LOW;
    int importance = 0;
    int durationMinutes = 0;
};

struct DecisionResult {
    std::vector<TaskEvaluation> rankedEligible; // eligible tasks, ranked best-first
    std::vector<Conflict> conflicts;            // across the whole task set
    Recommendation recommendation;
};

// Orchestrates the full decision pipeline (PRD §16): eligibility filter ->
// conflict detection -> rule evaluation -> weighted aggregation -> risk ->
// ranking -> recommendation + explanation build.
class DecisionEngine {
public:
    explicit DecisionEngine(std::unique_ptr<DecisionStrategy> strategy = nullptr);

    void setStrategy(std::unique_ptr<DecisionStrategy> strategy);
    const std::string& strategyName() const { return strategyName_; }

    DecisionResult evaluate(const std::vector<Task>& allTasks, const UserState& state) const;

private:
    std::vector<std::unique_ptr<Rule>> rules_; // 7 scoring rules, fixed order matching StrategyWeights
    std::unique_ptr<DecisionStrategy> strategy_;
    std::string strategyName_;
    ConflictDetector conflictDetector_;

    TaskEvaluation scoreTask(const Task& task, const UserState& state) const;
    static double riskScore(const std::vector<RuleResult>& ruleResults);
    static bool tieBreakLess(const TaskEvaluation& a, const TaskEvaluation& b);
};

} // namespace jarvis
