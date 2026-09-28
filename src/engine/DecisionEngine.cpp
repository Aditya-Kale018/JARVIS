#include "engine/DecisionEngine.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>

#include "engine/BalancedStrategy.hpp"
#include "engine/BatteryRule.hpp"
#include "engine/DeadlineRule.hpp"
#include "engine/EmergencyRule.hpp"
#include "engine/EnergyRule.hpp"
#include "engine/ImportanceRule.hpp"
#include "engine/PriorityRule.hpp"
#include "engine/TimeCompatibilityRule.hpp"

namespace jarvis {

DecisionEngine::DecisionEngine(std::unique_ptr<DecisionStrategy> strategy) {
    rules_.push_back(std::make_unique<DeadlineRule>());
    rules_.push_back(std::make_unique<PriorityRule>());
    rules_.push_back(std::make_unique<ImportanceRule>());
    rules_.push_back(std::make_unique<TimeCompatibilityRule>());
    rules_.push_back(std::make_unique<EnergyRule>());
    rules_.push_back(std::make_unique<BatteryRule>());
    rules_.push_back(std::make_unique<EmergencyRule>());

    setStrategy(strategy ? std::move(strategy) : std::make_unique<BalancedStrategy>());
}

void DecisionEngine::setStrategy(std::unique_ptr<DecisionStrategy> strategy) {
    strategy_ = std::move(strategy);
    strategyName_ = strategy_->name();
}

double DecisionEngine::riskScore(const std::vector<RuleResult>& ruleResults) {
    // ruleResults[0] = DeadlineRule (urgency), ruleResults[1] = PriorityRule.
    double deadlineProximity = ruleResults[0].scoreContribution;
    double priorityFactor = ruleResults[1].scoreContribution;
    double dependencyBlockingFactor = 0.0; // task is eligible, so dependencies are satisfied
    return 0.5 * deadlineProximity + 0.3 * priorityFactor + 0.2 * dependencyBlockingFactor;
}

TaskEvaluation DecisionEngine::scoreTask(const Task& task, const UserState& state) const {
    TaskEvaluation eval;
    eval.taskId = task.id();
    eval.title = task.title();
    eval.deadline = task.deadline();
    eval.priority = task.priority();
    eval.importance = task.importance();
    eval.durationMinutes = task.estimatedDurationMinutes();

    eval.ruleResults.reserve(rules_.size());
    for (const auto& rule : rules_) {
        eval.ruleResults.push_back(rule->evaluate(task, state));
    }

    StrategyWeights w = strategy_->weights();
    double weights[7] = {w.deadline, w.priority, w.importance, w.time, w.energy, w.battery, w.emergency};
    double score = 0.0;
    for (std::size_t i = 0; i < eval.ruleResults.size(); ++i) {
        score += weights[i] * eval.ruleResults[i].scoreContribution;
    }
    eval.score = std::clamp(score, 0.0, 100.0);
    eval.risk = riskLevelFromScore(riskScore(eval.ruleResults));
    return eval;
}

bool DecisionEngine::tieBreakLess(const TaskEvaluation& a, const TaskEvaluation& b) {
    // PRD §47: earlier deadline, higher priority, higher importance, shorter
    // duration, lower id (oldest first). Returns true if `a` should rank
    // ahead of `b`.
    bool aHasDeadline = a.deadline.has_value();
    bool bHasDeadline = b.deadline.has_value();
    if (aHasDeadline != bHasDeadline) return aHasDeadline;
    if (aHasDeadline && bHasDeadline && *a.deadline != *b.deadline) {
        return *a.deadline < *b.deadline;
    }
    if (a.priority != b.priority) {
        return static_cast<int>(a.priority) > static_cast<int>(b.priority);
    }
    if (a.importance != b.importance) return a.importance > b.importance;
    if (a.durationMinutes != b.durationMinutes) return a.durationMinutes < b.durationMinutes;
    return a.taskId < b.taskId;
}

DecisionResult DecisionEngine::evaluate(const std::vector<Task>& allTasks, const UserState& state) const {
    DecisionResult result;
    result.conflicts = conflictDetector_.detectAll(allTasks, state);

    for (const Task& task : allTasks) {
        if (task.status() != TaskStatus::PENDING) continue;
        if (conflictDetector_.isHardBlocked(task, allTasks, state)) continue;
        result.rankedEligible.push_back(scoreTask(task, state));
    }

    std::stable_sort(result.rankedEligible.begin(), result.rankedEligible.end(),
        [](const TaskEvaluation& a, const TaskEvaluation& b) {
            if (std::abs(a.score - b.score) > 1e-9) return a.score > b.score;
            return tieBreakLess(a, b);
        });

    Recommendation& rec = result.recommendation;
    if (result.rankedEligible.empty()) {
        rec.hasRecommendation = false;
        return result;
    }

    const TaskEvaluation& top = result.rankedEligible.front();
    rec.hasRecommendation = true;
    rec.taskId = top.taskId;
    rec.taskTitle = top.title;
    rec.decisionScore = top.score;
    rec.riskIfDelayed = top.risk;

    // Rank rule contributions by distance from neutral (50), per PRD §23.
    std::vector<std::size_t> order(top.ruleResults.size());
    for (std::size_t i = 0; i < order.size(); ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
        return std::abs(top.ruleResults[a].scoreContribution - 50.0) >
               std::abs(top.ruleResults[b].scoreContribution - 50.0);
    });

    std::vector<std::string> positives;
    std::vector<std::string> negatives;
    for (std::size_t idx : order) {
        const RuleResult& rr = top.ruleResults[idx];
        if (rr.scoreContribution >= 50.0) positives.push_back(rr.explanation);
        else negatives.push_back(rr.explanation);
    }

    for (std::size_t i = 0; i < positives.size() && i < 2; ++i) rec.topReasons.push_back(positives[i]);
    if (!negatives.empty()) rec.topReasons.push_back(negatives.front());
    while (rec.topReasons.size() < 3 && rec.topReasons.size() < positives.size()) {
        // Fill up to 3 total reasons with remaining positives if fewer than
        // 2 positives + 1 negative were available.
        bool added = false;
        for (const auto& p : positives) {
            if (std::find(rec.topReasons.begin(), rec.topReasons.end(), p) == rec.topReasons.end()) {
                rec.topReasons.push_back(p);
                added = true;
                break;
            }
        }
        if (!added) break;
    }

    auto lowerFirstAndTrim = [](std::string text) {
        if (!text.empty() && text.back() == '.') text.pop_back();
        if (!text.empty()) text[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(text[0])));
        return text;
    };

    std::string sentence = "Complete \"" + top.title + "\" now";
    if (!positives.empty()) {
        sentence += " because " + lowerFirstAndTrim(positives[0]);
        if (positives.size() > 1) sentence += " and " + lowerFirstAndTrim(positives[1]);
    }
    if (!negatives.empty()) {
        sentence += "; note that " + lowerFirstAndTrim(negatives.front());
    }
    sentence += ".";
    rec.explanationSentence = sentence;

    for (const RuleResult& rr : top.ruleResults) {
        if (!rr.passed && rr.severity >= ConflictSeverity::MEDIUM) {
            rec.warnings.push_back(rr.explanation);
        }
    }

    for (std::size_t i = 1; i < result.rankedEligible.size() && i <= 2; ++i) {
        const TaskEvaluation& alt = result.rankedEligible[i];
        rec.alternatives.push_back(AlternativeTask{alt.taskId, alt.title, alt.score});
    }

    return result;
}

} // namespace jarvis
