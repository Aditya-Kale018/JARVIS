#pragma once

#include <memory>
#include <string>
#include <vector>

#include "Rule.hpp"
#include "Task.hpp"
#include "UserState.hpp"

namespace jarvis {

enum class RiskLevel { LOW, MODERATE, ELEVATED, HIGH, CRITICAL };
enum class WorkloadStatus { LIGHT, NORMAL, HEAVY, OVERLOADED, CRITICAL };

std::string toString(RiskLevel r);
std::string toString(WorkloadStatus w);

struct Conflict {
    std::string type;
    std::string severity; // INFO, WARNING, CRITICAL
    std::string message;
};

struct TaskEvaluation {
    const Task* task = nullptr;
    double score = 0.0;
    RiskLevel risk = RiskLevel::LOW;
    std::vector<std::pair<std::string, double>> breakdown;
    std::vector<std::string> warnings;
};

struct Recommendation {
    bool hasRecommendation = false;
    TaskEvaluation topTask;
    std::vector<TaskEvaluation> alternatives;
    std::string reasoning;
};

struct WorkloadReport {
    int totalPendingMinutes = 0;
    int availableMinutes = 0;
    WorkloadStatus status = WorkloadStatus::LIGHT;
    std::string advice;
};

struct SimulationOutcome {
    Recommendation recommendation;
    int remainingMinutes = 0;
    std::vector<std::string> notes;
    bool recommendationChanged = false;
};

class DecisionEngine {
public:
    DecisionEngine();

    Recommendation evaluate(const std::vector<Task>& allTasks, const UserState& user) const;
    std::vector<Conflict> detectConflicts(const std::vector<Task>& allTasks, const UserState& user) const;
    WorkloadReport analyzeWorkload(const std::vector<Task>& allTasks, const UserState& user) const;

    // What-If Simulation
    SimulationOutcome simulateStateChange(const std::vector<Task>& tasks, const UserState& current, const UserState& simulated) const;
    SimulationOutcome simulateDelayTask(const std::vector<Task>& tasks, const UserState& current, int taskId, int delayHours) const;
    SimulationOutcome simulateCompleteFirst(const std::vector<Task>& tasks, const UserState& current, int taskId) const;

private:
    std::vector<std::unique_ptr<Rule>> scoringRules_;
    TaskEvaluation evaluateSingle(const Task& task, const UserState& user) const;
    static bool tieBreaker(const TaskEvaluation& a, const TaskEvaluation& b);
};

} // namespace jarvis
