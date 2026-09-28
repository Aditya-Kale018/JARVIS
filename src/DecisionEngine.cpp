#include "DecisionEngine.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace jarvis {

std::string toString(RiskLevel r) {
    switch (r) {
        case RiskLevel::LOW: return "LOW";
        case RiskLevel::MODERATE: return "MODERATE";
        case RiskLevel::ELEVATED: return "ELEVATED";
        case RiskLevel::HIGH: return "HIGH";
        case RiskLevel::CRITICAL: return "CRITICAL";
    }
    return "LOW";
}

std::string toString(WorkloadStatus w) {
    switch (w) {
        case WorkloadStatus::LIGHT: return "LIGHT";
        case WorkloadStatus::NORMAL: return "NORMAL";
        case WorkloadStatus::HEAVY: return "HEAVY";
        case WorkloadStatus::OVERLOADED: return "OVERLOADED";
        case WorkloadStatus::CRITICAL: return "CRITICAL";
    }
    return "LIGHT";
}

DecisionEngine::DecisionEngine() {
    scoringRules_.push_back(std::make_unique<DeadlineRule>());
    scoringRules_.push_back(std::make_unique<PriorityRule>());
    scoringRules_.push_back(std::make_unique<EnergyRule>());
    scoringRules_.push_back(std::make_unique<TimeRule>());
    scoringRules_.push_back(std::make_unique<BatteryRule>());
    scoringRules_.push_back(std::make_unique<EmergencyRule>());
}

TaskEvaluation DecisionEngine::evaluateSingle(const Task& task, const UserState& user) const {
    TaskEvaluation eval;
    eval.task = &task;

    double weightedSum = 0.0;
    double totalWeight = 0.0;

    for (const auto& rule : scoringRules_) {
        RuleResult res = rule->evaluate(task, user);
        double w = rule->defaultWeight();
        weightedSum += (res.scoreContribution * w);
        totalWeight += w;

        eval.breakdown.push_back({rule->name(), res.scoreContribution});
        if (!res.passed) {
            eval.warnings.push_back(res.explanation);
        }
    }

    eval.score = (totalWeight > 0.0) ? (weightedSum / totalWeight) : 0.0;

    // Risk Analysis: Driven primarily by deadline urgency and priority
    double urgency = eval.breakdown[0].second;
    double priority = eval.breakdown[1].second;
    double combinedRisk = (urgency * 0.6) + (priority * 0.4);

    if (combinedRisk >= 85.0) eval.risk = RiskLevel::CRITICAL;
    else if (combinedRisk >= 70.0) eval.risk = RiskLevel::HIGH;
    else if (combinedRisk >= 50.0) eval.risk = RiskLevel::ELEVATED;
    else if (combinedRisk >= 35.0) eval.risk = RiskLevel::MODERATE;
    else eval.risk = RiskLevel::LOW;

    return eval;
}

bool DecisionEngine::tieBreaker(const TaskEvaluation& a, const TaskEvaluation& b) {
    if (std::abs(a.score - b.score) > 0.5) return a.score > b.score;

    // 1. Earlier deadline wins
    bool aHasDl = a.task->deadline().has_value();
    bool bHasDl = b.task->deadline().has_value();
    if (aHasDl != bHasDl) return aHasDl;
    if (aHasDl && bHasDl && *a.task->deadline() != *b.task->deadline()) {
        return *a.task->deadline() < *b.task->deadline();
    }

    // 2. Higher priority wins
    if (a.task->priority() != b.task->priority()) {
        return static_cast<int>(a.task->priority()) > static_cast<int>(b.task->priority());
    }

    // 3. Shorter duration wins
    if (a.task->duration() != b.task->duration()) {
        return a.task->duration() < b.task->duration();
    }

    // 4. Oldest ID wins
    return a.task->id() < b.task->id();
}

Recommendation DecisionEngine::evaluate(const std::vector<Task>& allTasks, const UserState& user) const {
    Recommendation rec;
    DependencyRule depRule(allTasks);

    std::vector<TaskEvaluation> eligible;

    for (const auto& task : allTasks) {
        if (task.status() != TaskStatus::PENDING) continue;

        // Eligibility check (Dependencies & Cycle detection)
        RuleResult depCheck = depRule.evaluate(task, user);
        if (depCheck.blocking) continue;

        eligible.push_back(evaluateSingle(task, user));
    }

    if (eligible.empty()) {
        rec.hasRecommendation = false;
        rec.reasoning = "No eligible tasks found. Check prerequisites or free up available time.";
        return rec;
    }

    std::stable_sort(eligible.begin(), eligible.end(), tieBreaker);

    rec.hasRecommendation = true;
    rec.topTask = eligible.front();

    for (std::size_t i = 1; i < eligible.size() && i <= 2; ++i) {
        rec.alternatives.push_back(eligible[i]);
    }

    // Generate concise natural language reasoning
    std::ostringstream ss;
    ss << "Optimal choice based on " << toString(rec.topTask.task->priority()) << " priority";
    if (rec.topTask.breakdown[0].second >= 80.0) ss << " and approaching deadline";
    if (rec.topTask.breakdown[2].second >= 80.0) ss << ", well-matched to your energy";
    ss << ".";
    rec.reasoning = ss.str();

    return rec;
}

std::vector<Conflict> DecisionEngine::detectConflicts(const std::vector<Task>& allTasks, const UserState& user) const {
    std::vector<Conflict> conflicts;
    DependencyRule depRule(allTasks);

    for (const auto& task : allTasks) {
        if (task.status() != TaskStatus::PENDING) continue;

        // Dependency conflicts
        RuleResult depResult = depRule.evaluate(task, user);
        if (depResult.blocking) {
            conflicts.push_back({"DEPENDENCY", "CRITICAL",
                "Task #" + std::to_string(task.id()) + " (\"" + task.title() + "\"): " + depResult.explanation});
        }

        // Deadline passed
        if (task.deadline().has_value() && *task.deadline() < user.currentTime()) {
            conflicts.push_back({"OVERDUE", "CRITICAL",
                "Task #" + std::to_string(task.id()) + " (\"" + task.title() + "\") has missed its deadline!"});
        }

        // Severe time mismatch
        if (task.duration() > 2 * user.availableTime()) {
            conflicts.push_back({"INSUFFICIENT TIME", "WARNING",
                "Task #" + std::to_string(task.id()) + " takes " + std::to_string(task.duration()) +
                " min, exceeding available time (" + std::to_string(user.availableTime()) + " min) significantly."});
        }

        // Energy exhaustion
        if (task.energyRequired() == EnergyLevel::HIGH && user.energy() <= 30) {
            conflicts.push_back({"BURNOUT RISK", "WARNING",
                "Task #" + std::to_string(task.id()) + " requires HIGH energy while current energy is " +
                std::to_string(user.energy()) + "%. Consider resting first."});
        }
    }
    return conflicts;
}

WorkloadReport DecisionEngine::analyzeWorkload(const std::vector<Task>& allTasks, const UserState& user) const {
    WorkloadReport report;
    report.availableMinutes = user.availableTime();

    for (const auto& t : allTasks) {
        if (t.status() == TaskStatus::PENDING) {
            report.totalPendingMinutes += t.duration();
        }
    }

    if (report.availableMinutes == 0) {
        report.status = WorkloadStatus::CRITICAL;
        report.advice = "Zero available time! Free up a time block before starting work.";
        return report;
    }

    double ratio = (static_cast<double>(report.totalPendingMinutes) / report.availableMinutes) * 100.0;

    if (ratio > 200.0) {
        report.status = WorkloadStatus::CRITICAL;
        report.advice = "Workload exceeds available time by over 200%. Defer non-critical tasks to prevent burnout.";
    } else if (ratio > 130.0) {
        report.status = WorkloadStatus::OVERLOADED;
        report.advice = "Workload exceeds available time. Focus strictly on top 1-2 priorities.";
    } else if (ratio > 80.0) {
        report.status = WorkloadStatus::HEAVY;
        report.advice = "Schedule is tightly packed. Avoid taking on new commitments today.";
    } else if (ratio > 40.0) {
        report.status = WorkloadStatus::NORMAL;
        report.advice = "Workload is balanced and comfortably executable.";
    } else {
        report.status = WorkloadStatus::LIGHT;
        report.advice = "Light workload. Excellent window for deep learning or rest.";
    }

    return report;
}

// ----------------------------------------------------------------------------
// What-If Simulator Implementations
// ----------------------------------------------------------------------------
SimulationOutcome DecisionEngine::simulateStateChange(const std::vector<Task>& tasks,
                                                      const UserState& current,
                                                      const UserState& simulated) const {
    SimulationOutcome outcome;
    Recommendation curRec = evaluate(tasks, current);
    Recommendation simRec = evaluate(tasks, simulated);

    outcome.recommendation = simRec;
    outcome.remainingMinutes = simulated.availableTime();
    outcome.recommendationChanged = (curRec.topTask.task != simRec.topTask.task);

    std::ostringstream ss;
    ss << "Simulated Energy: " << simulated.energy() << "% (was " << current.energy() << "%), "
       << "Time: " << simulated.availableTime() << " min (was " << current.availableTime() << " min).";
    outcome.notes.push_back(ss.str());

    if (outcome.recommendationChanged) {
        outcome.notes.push_back("Decision Shift: Recommendation changed to \"" +
                               (simRec.hasRecommendation ? simRec.topTask.task->title() : "None") + "\".");
    } else {
        outcome.notes.push_back("Decision Unchanged: The same task remains optimal under this scenario.");
    }
    return outcome;
}

SimulationOutcome DecisionEngine::simulateDelayTask(const std::vector<Task>& tasks,
                                                    const UserState& current,
                                                    int taskId,
                                                    int delayHours) const {
    SimulationOutcome outcome;
    std::vector<Task> simulatedTasks = tasks;

    std::string taskName;
    for (auto& t : simulatedTasks) {
        if (t.id() == taskId) {
            taskName = t.title();
            if (t.deadline().has_value()) {
                t.setDeadline(*t.deadline() + std::chrono::hours(delayHours));
            }
            break;
        }
    }

    Recommendation curRec = evaluate(tasks, current);
    Recommendation simRec = evaluate(simulatedTasks, current);

    outcome.recommendation = simRec;
    outcome.remainingMinutes = current.availableTime();
    outcome.recommendationChanged = (curRec.topTask.task != simRec.topTask.task);

    outcome.notes.push_back("Simulated delaying \"" + taskName + "\" by " + std::to_string(delayHours) + " hours.");
    if (outcome.recommendationChanged) {
        outcome.notes.push_back("Result: Relieves immediate pressure. Top priority shifts to \"" +
                               simRec.topTask.task->title() + "\".");
    } else {
        outcome.notes.push_back("Result: \"" + taskName + "\" remains top priority even after delay.");
    }
    return outcome;
}

SimulationOutcome DecisionEngine::simulateCompleteFirst(const std::vector<Task>& tasks,
                                                        const UserState& current,
                                                        int taskId) const {
    SimulationOutcome outcome;
    std::vector<Task> simulatedTasks = tasks;
    int taskDuration = 0;
    std::string taskName;

    for (auto& t : simulatedTasks) {
        if (t.id() == taskId) {
            taskName = t.title();
            taskDuration = t.duration();
            t.markCompleted();
            break;
        }
    }

    UserState simulatedUser = current;
    simulatedUser.setAvailableTime(std::max(0, current.availableTime() - taskDuration));

    Recommendation simRec = evaluate(simulatedTasks, simulatedUser);

    outcome.recommendation = simRec;
    outcome.remainingMinutes = simulatedUser.availableTime();
    outcome.recommendationChanged = true;

    outcome.notes.push_back("Simulated completing \"" + taskName + "\" first (" +
                           std::to_string(taskDuration) + " min spent).");
    outcome.notes.push_back("Remaining Time: " + std::to_string(outcome.remainingMinutes) + " min.");
    if (simRec.hasRecommendation) {
        outcome.notes.push_back("Next recommended step: \"" + simRec.topTask.task->title() + "\".");
    } else {
        outcome.notes.push_back("No further tasks fit comfortably in the remaining time.");
    }

    return outcome;
}

} // namespace jarvis
