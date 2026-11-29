// ============================================================================
// J.A.R.V.I.S. - Decision Intelligence & Burnout Prevention Engine
// Unified Implementation (main.cpp)
//
// Organized simply into 8 modular sections:
// 1. User State Implementation
// 2. Task Model, Validations & Operators
// 3. Decision Rules & Runtime Polymorphism
// 4. Decision Engine & What-If Simulator
// 5. CSV Persistence & Storage Manager
// 6. Human-Centric Terminal User Interface
// 7. JarvisApp Terminal Controller
// 8. JarvisGUI (Raylib High-Tech Graphical Interface)
// main() Entry Point (Auto-selects GUI with --cli fallback)
// ============================================================================

#include "jarvis.hpp"
#include "raylib.h"

// Prevent Raylib preprocessor macros from colliding with C++ tokens
#undef RED
#undef GREEN
#undef BLUE
#undef YELLOW
#undef MAGENTA
#undef WHITE
#undef PURPLE
#undef LIGHTGRAY
#undef GRAY
#undef DARKGRAY
#undef RAYWHITE

#include <chrono>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <unordered_set>

namespace jarvis {

// ============================================================================
// SECTION 1: USER STATE IMPLEMENTATION
// ============================================================================

UserState::UserState(int energy, int stress, int availableTime, int batteryPercent, TimePoint currentTime)
    : energy_(std::clamp(energy, 0, 100)),
      stress_(std::clamp(stress, 0, 100)),
      availableTime_(std::max(0, availableTime)),
      batteryPercent_(std::clamp(batteryPercent, 0, 100)),
      currentTime_(currentTime) {}

// ============================================================================
// SECTION 2: TASK MODEL, STRING CONVERTERS & OPERATORS
// ============================================================================

std::string toString(Priority p) {
    switch (p) {
        case Priority::LOW: return "LOW";
        case Priority::MEDIUM: return "MEDIUM";
        case Priority::HIGH: return "HIGH";
    }
    return "LOW";
}

Priority priorityFromString(const std::string& str) {
    if (str == "HIGH") return Priority::HIGH;
    if (str == "MEDIUM") return Priority::MEDIUM;
    return Priority::LOW;
}

double prioritySubScore(Priority priority) {
    switch (priority) {
        case Priority::LOW: return 30.0;
        case Priority::MEDIUM: return 65.0;
        case Priority::HIGH: return 100.0;
    }
    return 30.0;
}

std::string toString(EnergyLevel e) {
    switch (e) {
        case EnergyLevel::LOW: return "LOW";
        case EnergyLevel::MEDIUM: return "MEDIUM";
        case EnergyLevel::HIGH: return "HIGH";
    }
    return "LOW";
}

EnergyLevel energyFromString(const std::string& str) {
    if (str == "HIGH") return EnergyLevel::HIGH;
    if (str == "MEDIUM") return EnergyLevel::MEDIUM;
    return EnergyLevel::LOW;
}

std::string toString(TaskCategory c) {
    switch (c) {
        case TaskCategory::ACADEMIC: return "ACADEMIC";
        case TaskCategory::PERSONAL: return "PERSONAL";
        case TaskCategory::WORK: return "WORK";
        case TaskCategory::EMERGENCY: return "EMERGENCY";
    }
    return "ACADEMIC";
}

TaskCategory categoryFromString(const std::string& str) {
    if (str == "EMERGENCY") return TaskCategory::EMERGENCY;
    if (str == "WORK") return TaskCategory::WORK;
    if (str == "PERSONAL") return TaskCategory::PERSONAL;
    return TaskCategory::ACADEMIC;
}

std::string toString(TaskStatus s) {
    return (s == TaskStatus::COMPLETED) ? "COMPLETED" : "PENDING";
}

TaskStatus statusFromString(const std::string& str) {
    return (str == "COMPLETED") ? TaskStatus::COMPLETED : TaskStatus::PENDING;
}

Task::Task(int id,
           std::string title,
           TaskCategory category,
           Priority priority,
           int durationMinutes,
           std::optional<TimePoint> deadline,
           EnergyLevel energyRequired,
           bool requiresLaptop,
           std::vector<int> dependsOn,
           TaskStatus status)
    : id_(id),
      category_(category),
      priority_(priority),
      deadline_(deadline),
      energyRequired_(energyRequired),
      requiresLaptop_(requiresLaptop),
      dependsOn_(std::move(dependsOn)),
      status_(status) {
    setTitle(title);
    setDuration(durationMinutes);
}

void Task::setTitle(const std::string& title) {
    std::string cleaned = title;
    if (cleaned.size() > 100) cleaned.resize(100);
    if (cleaned.empty()) throw std::invalid_argument("Task title must not be empty.");
    title_ = cleaned;
}

void Task::setDuration(int minutes) {
    if (minutes <= 0) throw std::invalid_argument("Task duration must be positive.");
    durationMinutes_ = minutes;
}

bool operator==(const Task& a, const Task& b) {
    return a.id() == b.id();
}

std::ostream& operator<<(std::ostream& os, const Task& task) {
    os << "#" << task.id() << " [" << toString(task.status()) << "] "
       << task.title() << " (" << toString(task.category()) << ", "
       << toString(task.priority()) << ", " << task.duration() << " min)";
    return os;
}

// ============================================================================
// SECTION 3: DECISION RULES (RUNTIME POLYMORPHISM)
// ============================================================================

double DeadlineRule::computeUrgency(const Task& task, const UserState& state, bool* overdue) {
    if (overdue) *overdue = false;
    if (!task.deadline().has_value()) return 10.0;

    TimePoint now = state.currentTime();
    TimePoint dl = *task.deadline();
    if (dl < now) {
        if (overdue) *overdue = true;
        return 100.0;
    }

    auto hoursLeft = std::chrono::duration_cast<std::chrono::hours>(dl - now).count();
    long daysLeft = hoursLeft / 24;

    if (daysLeft <= 0) return 95.0; // Due today
    if (daysLeft <= 3) return 80.0; // Due in 1-3 days
    if (daysLeft <= 7) return 55.0; // Due in 3-7 days
    return 30.0;                    // Due in > 7 days
}

RuleResult DeadlineRule::evaluate(const Task& task, const UserState& state) const {
    RuleResult r;
    bool isOverdue = false;
    r.scoreContribution = computeUrgency(task, state, &isOverdue);

    if (isOverdue) {
        r.passed = false;
        r.explanation = "Deadline has passed (OVERDUE).";
    } else if (r.scoreContribution >= 95.0) {
        r.explanation = "Deadline is TODAY - urgent action required.";
    } else if (r.scoreContribution >= 80.0) {
        r.explanation = "Deadline approaching within 1-3 days.";
    } else if (r.scoreContribution >= 55.0) {
        r.explanation = "Due within a week.";
    } else if (r.scoreContribution >= 30.0) {
        r.explanation = "Deadline is comfortably more than a week away.";
    } else {
        r.explanation = "No deadline specified.";
    }
    return r;
}

RuleResult PriorityRule::evaluate(const Task& task, const UserState& /*state*/) const {
    RuleResult r;
    r.scoreContribution = prioritySubScore(task.priority());
    r.explanation = "Priority rating: " + toString(task.priority());
    return r;
}

RuleResult EnergyRule::evaluate(const Task& task, const UserState& state) const {
    RuleResult r;
    int userTier = (state.energy() <= 33) ? 1 : (state.energy() <= 66 ? 2 : 3);
    int taskTier = (task.energyRequired() == EnergyLevel::LOW) ? 1 :
                   (task.energyRequired() == EnergyLevel::MEDIUM ? 2 : 3);

    int gap = taskTier - userTier;
    double score = 100.0;
    if (gap > 0) score -= (gap * 35.0);

    double stressPenalty = (state.stress() / 100.0) * 20.0;
    score = std::clamp(score - stressPenalty, 0.0, 100.0);

    r.scoreContribution = score;
    if (gap > 0) {
        r.passed = false;
        r.explanation = "Requires " + toString(task.energyRequired()) +
                        " energy, but your current energy is low. Risk of fatigue.";
    } else {
        r.explanation = "Energy requirement (" + toString(task.energyRequired()) + ") matches your stamina.";
    }
    return r;
}

RuleResult TimeRule::evaluate(const Task& task, const UserState& state) const {
    RuleResult r;
    if (task.duration() <= state.availableTime()) {
        r.scoreContribution = 100.0;
        r.explanation = "Fits within your available " + std::to_string(state.availableTime()) + " min.";
    } else {
        int over = task.duration() - state.availableTime();
        r.scoreContribution = std::max(0.0, 100.0 - (over * 2.0));
        r.passed = false;
        r.explanation = "Requires " + std::to_string(task.duration()) + " min (exceeds available by " +
                        std::to_string(over) + " min).";
    }
    return r;
}

RuleResult BatteryRule::evaluate(const Task& task, const UserState& state) const {
    RuleResult r;
    if (!task.requiresLaptop()) {
        r.scoreContribution = 100.0;
        r.explanation = "Does not require a laptop.";
        return r;
    }
    if (state.batteryPercent() >= 25) {
        r.scoreContribution = 100.0;
        r.explanation = "Battery level (" + std::to_string(state.batteryPercent()) + "%) is sufficient.";
    } else {
        r.scoreContribution = (state.batteryPercent() / 25.0) * 100.0;
        r.passed = false;
        r.explanation = "Battery critically low (" + std::to_string(state.batteryPercent()) + "%).";
    }
    return r;
}

RuleResult EmergencyRule::evaluate(const Task& task, const UserState& /*state*/) const {
    RuleResult r;
    if (task.category() == TaskCategory::EMERGENCY) {
        r.scoreContribution = 100.0;
        r.explanation = "EMERGENCY category item - high urgency.";
    } else {
        r.scoreContribution = 0.0;
        r.explanation = "Standard category item.";
    }
    return r;
}

DependencyRule::DependencyRule(const std::vector<Task>& allTasks)
    : allTasks_(allTasks) {}

bool DependencyRule::hasCycle(const std::vector<Task>& tasks, int startId) {
    std::unordered_set<int> visited;
    std::unordered_set<int> inStack;

    std::function<bool(int)> dfs = [&](int id) -> bool {
        if (inStack.count(id)) return true;
        if (visited.count(id)) return false;

        visited.insert(id);
        inStack.insert(id);

        for (const auto& t : tasks) {
            if (t.id() == id) {
                for (int dep : t.dependsOn()) {
                    if (dfs(dep)) return true;
                }
                break;
            }
        }
        inStack.erase(id);
        return false;
    };

    return dfs(startId);
}

RuleResult DependencyRule::evaluate(const Task& task, const UserState& /*state*/) const {
    RuleResult r;
    r.scoreContribution = 100.0;

    if (hasCycle(allTasks_, task.id())) {
        r.passed = false;
        r.blocking = true;
        r.scoreContribution = 0.0;
        r.explanation = "Circular dependency detected! Prerequisite chain loops back on itself.";
        return r;
    }

    for (int depId : task.dependsOn()) {
        bool found = false;
        for (const auto& t : allTasks_) {
            if (t.id() == depId) {
                found = true;
                if (t.status() != TaskStatus::COMPLETED) {
                    r.passed = false;
                    r.blocking = true;
                    r.scoreContribution = 0.0;
                    r.explanation = "Prerequisite Task #" + std::to_string(depId) + " (\"" + t.title() + "\") is not yet completed.";
                    return r;
                }
                break;
            }
        }
        if (!found) {
            r.passed = false;
            r.blocking = true;
            r.scoreContribution = 0.0;
            r.explanation = "Depends on missing Task #" + std::to_string(depId);
            return r;
        }
    }

    r.explanation = "All prerequisites satisfied.";
    return r;
}

// ============================================================================
// SECTION 4: DECISION ENGINE & WHAT-IF SIMULATOR
// ============================================================================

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

    bool aHasDl = a.task->deadline().has_value();
    bool bHasDl = b.task->deadline().has_value();
    if (aHasDl != bHasDl) return aHasDl;
    if (aHasDl && bHasDl && *a.task->deadline() != *b.task->deadline()) {
        return *a.task->deadline() < *b.task->deadline();
    }

    if (a.task->priority() != b.task->priority()) {
        return static_cast<int>(a.task->priority()) > static_cast<int>(b.task->priority());
    }

    if (a.task->duration() != b.task->duration()) {
        return a.task->duration() < b.task->duration();
    }

    return a.task->id() < b.task->id();
}

Recommendation DecisionEngine::evaluate(const std::vector<Task>& allTasks, const UserState& user) const {
    Recommendation rec;
    DependencyRule depRule(allTasks);

    std::vector<TaskEvaluation> eligible;

    for (const auto& task : allTasks) {
        if (task.status() != TaskStatus::PENDING) continue;

        RuleResult depCheck = depRule.evaluate(task, user);
        if (depCheck.blocking) continue;

        eligible.push_back(evaluateSingle(task, user));
    }

    if (eligible.empty()) {
        rec.hasRecommendation = false;
        rec.reasoning = "No eligible tasks found. Check prerequisites or free up available focus time.";
        return rec;
    }

    std::stable_sort(eligible.begin(), eligible.end(), tieBreaker);

    rec.hasRecommendation = true;
    rec.topTask = eligible.front();

    for (std::size_t i = 1; i < eligible.size() && i <= 2; ++i) {
        rec.alternatives.push_back(eligible[i]);
    }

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

        RuleResult depResult = depRule.evaluate(task, user);
        if (depResult.blocking) {
            conflicts.push_back({"DEPENDENCY", "CRITICAL",
                "Task #" + std::to_string(task.id()) + " (\"" + task.title() + "\"): " + depResult.explanation});
        }

        if (task.deadline().has_value() && *task.deadline() < user.currentTime()) {
            conflicts.push_back({"OVERDUE", "CRITICAL",
                "Task #" + std::to_string(task.id()) + " (\"" + task.title() + "\") has missed its deadline!"});
        }

        if (task.duration() > 2 * user.availableTime()) {
            conflicts.push_back({"INSUFFICIENT TIME", "WARNING",
                "Task #" + std::to_string(task.id()) + " takes " + std::to_string(task.duration()) +
                " min, exceeding available time (" + std::to_string(user.availableTime()) + " min) significantly."});
        }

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

    // Rebind task pointers to persistent tasks vector to prevent dangling stack pointers
    if (simRec.hasRecommendation && simRec.topTask.task) {
        int targetId = simRec.topTask.task->id();
        for (const auto& pt : tasks) {
            if (pt.id() == targetId) {
                simRec.topTask.task = &pt;
                break;
            }
        }
    }
    for (auto& alt : simRec.alternatives) {
        if (alt.task) {
            int targetId = alt.task->id();
            for (const auto& pt : tasks) {
                if (pt.id() == targetId) {
                    alt.task = &pt;
                    break;
                }
            }
        }
    }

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

    // Rebind task pointers to persistent tasks vector
    if (simRec.hasRecommendation && simRec.topTask.task) {
        int targetId = simRec.topTask.task->id();
        for (const auto& pt : tasks) {
            if (pt.id() == targetId) {
                simRec.topTask.task = &pt;
                break;
            }
        }
    }
    for (auto& alt : simRec.alternatives) {
        if (alt.task) {
            int targetId = alt.task->id();
            for (const auto& pt : tasks) {
                if (pt.id() == targetId) {
                    alt.task = &pt;
                    break;
                }
            }
        }
    }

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

// ============================================================================
// SECTION 5: PERSISTENCE & STORAGE MANAGER (CSV)
// ============================================================================

namespace {
long long timeToEpoch(TimePoint tp) {
    return std::chrono::duration_cast<std::chrono::seconds>(tp.time_since_epoch()).count();
}

TimePoint epochToTime(long long sec) {
    return TimePoint(std::chrono::seconds(sec));
}

std::string joinInts(const std::vector<int>& vec, char sep = ';') {
    std::string res;
    for (std::size_t i = 0; i < vec.size(); ++i) {
        if (i > 0) res += sep;
        res += std::to_string(vec[i]);
    }
    return res;
}

std::vector<int> splitInts(const std::string& str, char sep = ';') {
    std::vector<int> res;
    if (str.empty()) return res;
    std::stringstream ss(str);
    std::string token;
    while (std::getline(ss, token, sep)) {
        if (!token.empty()) {
            try { res.push_back(std::stoi(token)); } catch (...) {}
        }
    }
    return res;
}
} // namespace

Storage::Storage(std::string dataDir)
    : dataDir_(std::move(dataDir)),
      tasksPath_(dataDir_ + "/tasks.csv"),
      historyPath_(dataDir_ + "/history.csv") {
    ensureDirectory();
    load();
}

void Storage::ensureDirectory() const {
    std::filesystem::create_directories(dataDir_);
}

void Storage::addTask(Task task) {
    if (task.id() >= nextId_) nextId_ = task.id() + 1;
    tasks_.push_back(std::move(task));
    save();
}

bool Storage::updateTask(int id, Task updated) {
    for (auto& t : tasks_) {
        if (t.id() == id) {
            t = std::move(updated);
            save();
            return true;
        }
    }
    return false;
}

bool Storage::deleteTask(int id) {
    auto it = std::remove_if(tasks_.begin(), tasks_.end(), [id](const Task& t) { return t.id() == id; });
    if (it != tasks_.end()) {
        tasks_.erase(it, tasks_.end());
        save();
        return true;
    }
    return false;
}

bool Storage::toggleComplete(int id) {
    for (auto& t : tasks_) {
        if (t.id() == id) {
            if (t.status() == TaskStatus::COMPLETED) t.reopen();
            else t.markCompleted();
            save();
            return true;
        }
    }
    return false;
}

const Task* Storage::findById(int id) const {
    for (const auto& t : tasks_) {
        if (t.id() == id) return &t;
    }
    return nullptr;
}

Task* Storage::findByIdMutable(int id) {
    for (auto& t : tasks_) {
        if (t.id() == id) return &t;
    }
    return nullptr;
}

std::vector<const Task*> Storage::searchByKeyword(const std::string& query) const {
    std::vector<const Task*> results;
    std::string q = query;
    for (char& c : q) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

    for (const auto& t : tasks_) {
        std::string title = t.title();
        for (char& c : title) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (title.find(q) != std::string::npos) {
            results.push_back(&t);
        }
    }
    return results;
}

void Storage::load() {
    tasks_.clear();
    std::ifstream in(tasksPath_);
    if (!in.is_open()) return;

    std::string line;
    bool isHeader = true;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        if (isHeader) { isHeader = false; continue; }

        std::stringstream ss(line);
        std::string idStr, title, catStr, priStr, durStr, dlStr, engStr, lapStr, depStr, stStr;

        if (std::getline(ss, idStr, ',') &&
            std::getline(ss, title, ',') &&
            std::getline(ss, catStr, ',') &&
            std::getline(ss, priStr, ',') &&
            std::getline(ss, durStr, ',') &&
            std::getline(ss, dlStr, ',') &&
            std::getline(ss, engStr, ',') &&
            std::getline(ss, lapStr, ',') &&
            std::getline(ss, depStr, ',') &&
            std::getline(ss, stStr, ',')) {
            try {
                int id = std::stoi(idStr);
                TaskCategory cat = categoryFromString(catStr);
                Priority pri = priorityFromString(priStr);
                int dur = std::stoi(durStr);
                std::optional<TimePoint> dl;
                if (!dlStr.empty()) dl = epochToTime(std::stoll(dlStr));
                EnergyLevel eng = energyFromString(engStr);
                bool laptop = (lapStr == "1" || lapStr == "true");
                std::vector<int> deps = splitInts(depStr, ';');
                TaskStatus st = statusFromString(stStr);

                tasks_.emplace_back(id, title, cat, pri, dur, dl, eng, laptop, deps, st);
                nextId_ = std::max(nextId_, id + 1);
            } catch (...) {}
        }
    }
}

void Storage::save() const {
    std::ofstream out(tasksPath_, std::ios::trunc);
    if (!out.is_open()) return;

    out << "id,title,category,priority,duration,deadline,energy,laptop,dependsOn,status\n";
    for (const auto& t : tasks_) {
        out << t.id() << ","
            << t.title() << ","
            << toString(t.category()) << ","
            << toString(t.priority()) << ","
            << t.duration() << ","
            << (t.deadline().has_value() ? std::to_string(timeToEpoch(*t.deadline())) : "") << ","
            << toString(t.energyRequired()) << ","
            << (t.requiresLaptop() ? "1" : "0") << ","
            << joinInts(t.dependsOn(), ';') << ","
            << toString(t.status()) << "\n";
    }
}

void Storage::appendHistory(const HistoryRecord& record) const {
    bool needsHeader = !std::filesystem::exists(historyPath_);
    std::ofstream out(historyPath_, std::ios::app);
    if (!out.is_open()) return;

    if (needsHeader) out << "timestamp,taskId,title,score,risk\n";
    out << record.timestamp << ","
        << record.taskId << ","
        << record.title << ","
        << record.score << ","
        << record.risk << "\n";
}

std::vector<HistoryRecord> Storage::loadHistory() const {
    std::vector<HistoryRecord> history;
    std::ifstream in(historyPath_);
    if (!in.is_open()) return history;

    std::string line;
    bool isHeader = true;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        if (isHeader) { isHeader = false; continue; }

        std::stringstream ss(line);
        std::string ts, idStr, title, scStr, risk;
        if (std::getline(ss, ts, ',') &&
            std::getline(ss, idStr, ',') &&
            std::getline(ss, title, ',') &&
            std::getline(ss, scStr, ',') &&
            std::getline(ss, risk, ',')) {
            try {
                history.push_back({ts, std::stoi(idStr), title, std::stod(scStr), risk});
            } catch (...) {}
        }
    }
    return history;
}

// ============================================================================
// SECTION 6: HUMAN-CENTRIC TERMINAL UI IMPLEMENTATION
// ============================================================================

void UI::clearScreen() {
    std::cout << "\033[2J\033[H" << std::flush;
}

void UI::pause(const std::string& prompt) {
    std::cout << "\n" << ansi::DIM << prompt << ansi::RESET;
    std::string line;
    std::getline(std::cin, line);
}

std::string UI::visualMeter(int percent, int width, bool invertColors) {
    int val = std::clamp(percent, 0, 100);
    int filled = (val * width) / 100;

    std::string barColor;
    if (!invertColors) {
        if (val >= 65) barColor = ansi::C_GREEN;
        else if (val >= 35) barColor = ansi::C_YELLOW;
        else barColor = ansi::C_RED;
    } else {
        if (val <= 35) barColor = ansi::C_GREEN;
        else if (val <= 65) barColor = ansi::C_YELLOW;
        else barColor = ansi::C_RED;
    }

    std::string bar = barColor + "[";
    for (int i = 0; i < width; ++i) {
        if (i < filled) bar += "#";
        else bar += "-";
    }
    bar += "] " + std::to_string(percent) + "%" + ansi::RESET;
    return bar;
}

std::string UI::formatDate(TimePoint tp) {
    std::time_t t = std::chrono::system_clock::to_time_t(tp);
    std::tm tmv{};
#if defined(_WIN32)
    localtime_s(&tmv, &t);
#else
    localtime_r(&t, &tmv);
#endif
    std::ostringstream oss;
    oss << std::put_time(&tmv, "%Y-%m-%d");
    return oss.str();
}

void UI::printEmpathyGreeting(const UserState& state) {
    auto now = std::chrono::system_clock::to_time_t(state.currentTime());
    std::tm tmv{};
#if defined(_WIN32)
    localtime_s(&tmv, &now);
#else
    localtime_r(&now, &tmv);
#endif
    int hour = tmv.tm_hour;
    std::string timeGreeting;
    if (hour < 12) timeGreeting = "Good morning";
    else if (hour < 17) timeGreeting = "Good afternoon";
    else timeGreeting = "Good evening";

    std::cout << ansi::C_CYAN << ansi::BOLD << " " << timeGreeting << "! " << ansi::RESET;

    if (state.energy() >= 70 && state.stress() <= 35) {
        std::cout << ansi::C_GREEN << "Your cognitive stamina is high and stress is low. Ideal window for peak focus.\n" << ansi::RESET;
    } else if (state.energy() <= 35 && state.stress() >= 60) {
        std::cout << ansi::C_RED << "Notice: High stress and low energy detected. Pacing work to prevent burnout.\n" << ansi::RESET;
    } else if (state.energy() <= 35) {
        std::cout << ansi::C_YELLOW << "Energy is running low. JARVIS is prioritizing lighter, quick-win tasks.\n" << ansi::RESET;
    } else if (state.stress() >= 60) {
        std::cout << ansi::C_YELLOW << "Stress is elevated. Take a breath—let's tackle just one priority at a time.\n" << ansi::RESET;
    } else {
        std::cout << ansi::C_WHITE << "System ready. Here is your current operational overview:\n" << ansi::RESET;
    }
}

void UI::printHeader(const std::string& title) {
    std::cout << "\n" << ansi::C_CYAN << ansi::BOLD << "+===================================================================+\n";
    std::cout << "|  " << std::left << std::setw(63) << title << "|\n";
    std::cout << "+===================================================================+" << ansi::RESET << "\n";
}

void UI::printDashboard(const UserState& state, std::size_t taskCount, int urgentCount, int conflictCount) {
    std::cout << ansi::C_CYAN << ansi::BOLD
              << "+===================================================================+\n"
              << "|  J.A.R.V.I.S. - Decision & Burnout Prevention Intelligence Engine  |\n"
              << "+===================================================================+" << ansi::RESET << "\n";

    std::cout << "| Energy Level: " << std::left << std::setw(28) << visualMeter(state.energy(), 10, false)
              << " | Stress: " << std::left << std::setw(30) << visualMeter(state.stress(), 10, true) << "|\n";

    std::cout << "| Available Time: " << ansi::BOLD << std::left << std::setw(5) << (std::to_string(state.availableTime()) + "m") << ansi::RESET
              << " (" << (state.availableTime() / 60) << "h " << (state.availableTime() % 60) << "m)"
              << "         | Battery: " << std::left << std::setw(30) << visualMeter(state.batteryPercent(), 10, false) << "|\n";

    std::cout << ansi::C_CYAN << "+-------------------------------------------------------------------+" << ansi::RESET << "\n";

    std::string conflictBadge = (conflictCount > 0) ? (ansi::C_RED + std::to_string(conflictCount) + " ACTIVE" + ansi::RESET) : (ansi::C_GREEN + "0 Active" + ansi::RESET);
    std::string urgentBadge = (urgentCount > 0) ? (ansi::C_YELLOW + std::to_string(urgentCount) + " Today" + ansi::RESET) : (ansi::C_GREEN + "0 None" + ansi::RESET);

    std::cout << "| Pending Tasks: " << ansi::BOLD << std::left << std::setw(4) << taskCount << ansi::RESET
              << " | Urgent Due: " << std::left << std::setw(15) << urgentBadge
              << " | Conflicts: " << std::left << std::setw(20) << conflictBadge << "|\n";

    std::cout << ansi::C_CYAN << "+-------------------------------------------------------------------+" << ansi::RESET << "\n";
}

void UI::printMainMenu() {
    std::cout << "| " << ansi::BOLD << "[1] Ask JARVIS: What Should I Do Right Now?" << ansi::RESET << "                       |\n"
              << "| [2] Manage Tasks (View, Add, Edit, Complete, Delete)              |\n"
              << "| [3] Workload & Cognitive Capacity Audit                           |\n"
              << "| [4] Conflict & Dependency Bottleneck Detection                    |\n"
              << "| [5] What-If Scenario Simulator                                    |\n"
              << "| [6] Update Current State (Energy, Stress, Time, Battery)          |\n"
              << "| [7] Decision History Log                                          |\n"
              << "| " << ansi::DIM << "[8] Exit & Save All" << ansi::RESET << "                                               |\n"
              << ansi::C_CYAN << "+-------------------------------------------------------------------+" << ansi::RESET << "\n";
}

void UI::displayTaskList(const std::vector<Task>& tasks) {
    if (tasks.empty()) {
        std::cout << "\n" << ansi::C_YELLOW << "(No tasks registered in the system yet. Add one!)" << ansi::RESET << "\n";
        return;
    }

    std::cout << "\n+-----+--------------------------------+----------+--------+---------+------------+------------+\n";
    std::cout << "| ID  | Title                          | Category | Pri    | Dur     | Energy Req | Status     |\n";
    std::cout << "+-----+--------------------------------+----------+--------+---------+------------+------------+\n";

    for (const auto& t : tasks) {
        std::string titleTrunc = t.title();
        if (titleTrunc.size() > 30) titleTrunc = titleTrunc.substr(0, 27) + "...";

        std::string priColor = (t.priority() == Priority::HIGH) ? ansi::C_RED :
                               (t.priority() == Priority::MEDIUM ? ansi::C_YELLOW : ansi::C_GREEN);

        std::string stColor = (t.status() == TaskStatus::COMPLETED) ? ansi::C_GREEN : ansi::C_WHITE;

        std::cout << "| " << std::setw(3) << t.id()
                  << " | " << std::left << std::setw(30) << titleTrunc
                  << " | " << std::setw(8) << toString(t.category())
                  << " | " << priColor << std::setw(6) << toString(t.priority()) << ansi::RESET
                  << " | " << std::setw(5) << (std::to_string(t.duration()) + "m")
                  << " | " << std::setw(10) << toString(t.energyRequired())
                  << " | " << stColor << std::setw(10) << toString(t.status()) << ansi::RESET
                  << " |\n";
    }
    std::cout << "+-----+--------------------------------+----------+--------+---------+------------+------------+\n";
}

void UI::displayRecommendation(const Recommendation& rec) {
    if (!rec.hasRecommendation) {
        std::cout << "\n" << ansi::C_YELLOW << "[!] " << rec.reasoning << ansi::RESET << "\n";
        return;
    }

    printHeader("J.A.R.V.I.S. OPTIMAL ACTION RECOMMENDATION");

    std::cout << ansi::BOLD << ">> Recommended Task : " << ansi::C_GREEN << "#" << rec.topTask.task->id()
              << " \"" << rec.topTask.task->title() << "\"" << ansi::RESET << "\n";
    std::cout << ">> Category         : " << toString(rec.topTask.task->category()) << "\n";
    std::cout << ">> Priority Rating  : " << toString(rec.topTask.task->priority()) << "\n";
    std::cout << ">> Duration         : " << rec.topTask.task->duration() << " minutes\n";
    if (rec.topTask.task->deadline().has_value()) {
        std::cout << ">> Deadline         : " << ansi::C_YELLOW << formatDate(*rec.topTask.task->deadline()) << ansi::RESET << "\n";
    }
    std::cout << ">> Computed Score   : " << ansi::BOLD << std::fixed << std::setprecision(1) << rec.topTask.score << " / 100.0" << ansi::RESET << "\n";

    std::string riskColor = (rec.topTask.risk == RiskLevel::CRITICAL || rec.topTask.risk == RiskLevel::HIGH) ? ansi::C_RED :
                            (rec.topTask.risk == RiskLevel::ELEVATED ? ansi::C_YELLOW : ansi::C_GREEN);
    std::cout << ">> Risk if Delayed  : " << riskColor << "[" << toString(rec.topTask.risk) << "]" << ansi::RESET << "\n";
    std::cout << ">> Rationale        : " << ansi::C_CYAN << rec.reasoning << ansi::RESET << "\n";

    std::cout << "\n--- Factor-by-Factor Evaluation Breakdown ---\n";
    for (const auto& [factor, score] : rec.topTask.breakdown) {
        std::cout << "  * " << std::left << std::setw(20) << factor << ": "
                  << std::setw(5) << score << " / 100  "
                  << visualMeter(static_cast<int>(score), 8, false) << "\n";
    }

    if (!rec.topTask.warnings.empty()) {
        std::cout << "\n" << ansi::C_YELLOW << "--- Attention Warnings ---" << ansi::RESET << "\n";
        for (const auto& w : rec.topTask.warnings) {
            std::cout << "  " << ansi::C_YELLOW << "[!] " << w << ansi::RESET << "\n";
        }
    }

    if (!rec.alternatives.empty()) {
        std::cout << "\n--- Alternative Candidates (Runner-Ups) ---\n";
        for (const auto& alt : rec.alternatives) {
            std::cout << "  - Task #" << alt.task->id() << " \"" << alt.task->title()
                      << "\" (Score: " << std::fixed << std::setprecision(1) << alt.score
                      << " | " << toString(alt.task->priority()) << " Pri)\n";
        }
    }
}

void UI::displayConflicts(const std::vector<Conflict>& conflicts) {
    printHeader("SYSTEM CONFLICT & BOTTLENECK ANALYSIS");
    if (conflicts.empty()) {
        std::cout << "\n" << ansi::C_GREEN << "[OK] No bottlenecks or scheduling conflicts detected! Your schedule is viable." << ansi::RESET << "\n";
        return;
    }

    std::cout << "Identified " << ansi::C_RED << conflicts.size() << " conflict(s):" << ansi::RESET << "\n\n";
    for (const auto& c : conflicts) {
        std::string badgeColor = (c.severity == "CRITICAL") ? ansi::C_RED : ansi::C_YELLOW;
        std::cout << "  " << badgeColor << "[" << c.severity << "] " << c.type << ":" << ansi::RESET << "\n";
        std::cout << "      " << c.message << "\n\n";
    }
}

void UI::displayWorkload(const WorkloadReport& report) {
    printHeader("WORKLOAD & COGNITIVE CAPACITY AUDIT");
    std::cout << "Total Pending Work Load  : " << ansi::BOLD << report.totalPendingMinutes << " minutes ("
              << (report.totalPendingMinutes / 60) << "h " << (report.totalPendingMinutes % 60) << "m)" << ansi::RESET << "\n";
    std::cout << "Available Focus Time     : " << ansi::BOLD << report.availableMinutes << " minutes ("
              << (report.availableMinutes / 60) << "h " << (report.availableMinutes % 60) << "m)" << ansi::RESET << "\n";

    double capacity = (report.availableMinutes > 0)
        ? (static_cast<double>(report.totalPendingMinutes) / report.availableMinutes) * 100.0
        : 100.0;

    std::string capColor = (capacity > 130.0) ? ansi::C_RED : (capacity > 80.0 ? ansi::C_YELLOW : ansi::C_GREEN);
    std::cout << "Capacity Utilization     : " << capColor << ansi::BOLD << std::fixed << std::setprecision(1) << capacity << "%" << ansi::RESET << "\n";
    std::cout << "Workload Status          : " << capColor << "[" << toString(report.status) << "]" << ansi::RESET << "\n";
    std::cout << "\nBurnout Prevention Advice:\n" << ansi::C_CYAN << "  >> " << report.advice << ansi::RESET << "\n";
}

void UI::displaySimulationComparison(const SimulationOutcome& outcome) {
    printHeader("WHAT-IF SCENARIO SIMULATION RESULTS");
    for (const auto& note : outcome.notes) {
        std::cout << ansi::C_CYAN << ">> " << note << ansi::RESET << "\n";
    }
    std::cout << "\nOutcome Recommendation:\n";
    if (outcome.recommendation.hasRecommendation) {
        std::cout << "  Task " << ansi::C_GREEN << ansi::BOLD << "#" << outcome.recommendation.topTask.task->id()
                  << " \"" << outcome.recommendation.topTask.task->title() << "\"" << ansi::RESET
                  << " (Score: " << std::fixed << std::setprecision(1)
                  << outcome.recommendation.topTask.score << "/100)\n";
    } else {
        std::cout << "  " << ansi::C_YELLOW << "No viable task under this simulated condition." << ansi::RESET << "\n";
    }
}

void UI::displayHistory(const std::vector<HistoryRecord>& history) {
    printHeader("JARVIS PAST DECISION HISTORY LOG");
    if (history.empty()) {
        std::cout << "\n" << ansi::C_YELLOW << "(No recommendations logged yet. Run 'Ask JARVIS' to record decisions.)" << ansi::RESET << "\n";
        return;
    }

    std::cout << "+---------------------+--------+--------------------------------+--------+----------+\n";
    std::cout << "| Timestamp           | Task # | Title                          | Score  | Risk     |\n";
    std::cout << "+---------------------+--------+--------------------------------+--------+----------+\n";
    for (const auto& h : history) {
        std::string titleTrunc = h.title;
        if (titleTrunc.size() > 30) titleTrunc = titleTrunc.substr(0, 27) + "...";
        std::cout << "| " << std::left << std::setw(19) << h.timestamp
                  << " | " << std::setw(6) << h.taskId
                  << " | " << std::setw(30) << titleTrunc
                  << " | " << std::setw(6) << std::fixed << std::setprecision(1) << h.score
                  << " | " << std::setw(8) << h.risk << " |\n";
    }
    std::cout << "+---------------------+--------+--------------------------------+--------+----------+\n";
}

int UI::readInt(const std::string& prompt, int min, int max) {
    while (true) {
        std::cout << prompt;
        std::string line;
        if (!std::getline(std::cin, line) || line.empty()) continue;
        try {
            int val = std::stoi(line);
            if (val >= min && val <= max) return val;
        } catch (...) {}
        std::cout << ansi::C_RED << "[!] Please enter a whole number between " << min << " and " << max << ".\n" << ansi::RESET;
    }
}

std::string UI::readString(const std::string& prompt, bool allowEmpty) {
    while (true) {
        std::cout << prompt;
        std::string line;
        if (!std::getline(std::cin, line)) return "";
        if (allowEmpty || !line.empty()) return line;
        std::cout << ansi::C_RED << "[!] This field cannot be left blank.\n" << ansi::RESET;
    }
}

std::optional<TimePoint> UI::readDate(const std::string& prompt) {
    while (true) {
        std::cout << prompt << " (YYYY-MM-DD or blank for none): ";
        std::string line;
        if (!std::getline(std::cin, line) || line.empty()) return std::nullopt;

        int y, m, d;
        char dash1, dash2;
        std::istringstream iss(line);
        if (iss >> y >> dash1 >> m >> dash2 >> d && dash1 == '-' && dash2 == '-') {
            std::tm tmv{};
            tmv.tm_year = y - 1900;
            tmv.tm_mon = m - 1;
            tmv.tm_mday = d;
            tmv.tm_hour = 23;
            tmv.tm_min = 59;
            std::time_t t = std::mktime(&tmv);
            if (t != -1) return std::chrono::system_clock::from_time_t(t);
        }
        std::cout << ansi::C_RED << "[!] Invalid date format. Please use YYYY-MM-DD.\n" << ansi::RESET;
    }
}

bool UI::confirm(const std::string& prompt) {
    std::cout << prompt << " (y/n): ";
    std::string line;
    std::getline(std::cin, line);
    return (!line.empty() && (line[0] == 'y' || line[0] == 'Y'));
}

// ============================================================================
// SECTION 7: APPLICATION CONTROLLER (JarvisApp - CLI MODE)
// ============================================================================

class JarvisApp {
private:
    UserState userState_;
    Storage storage_;
    DecisionEngine engine_;
    bool running_ = true;

    std::string currentTimestamp() const {
        std::time_t t = std::chrono::system_clock::to_time_t(userState_.currentTime());
        std::tm tmv{};
#if defined(_WIN32)
        localtime_s(&tmv, &t);
#else
        localtime_r(&t, &tmv);
#endif
        std::ostringstream oss;
        oss << std::put_time(&tmv, "%Y-%m-%d %H:%M");
        return oss.str();
    }

    void handleAskJarvis() {
        UI::clearScreen();
        Recommendation rec = engine_.evaluate(storage_.tasks(), userState_);
        UI::displayRecommendation(rec);

        if (rec.hasRecommendation) {
            HistoryRecord hr;
            hr.timestamp = currentTimestamp();
            hr.taskId = rec.topTask.task->id();
            hr.title = rec.topTask.task->title();
            hr.score = rec.topTask.score;
            hr.risk = toString(rec.topTask.risk);
            storage_.appendHistory(hr);
        }

        UI::pause("Press [Enter] to return to Dashboard...");
    }

    void handleManageTasks() {
        bool inTaskHub = true;
        while (inTaskHub) {
            UI::clearScreen();
            UI::printHeader("TASK MANAGEMENT HUB");
            std::cout << " [1] List All Registered Tasks\n"
                      << " [2] Add New Task\n"
                      << " [3] Edit Existing Task\n"
                      << " [4] Toggle Task Complete / Reopen\n"
                      << " [5] Delete Task\n"
                      << " [6] Search Tasks by Keyword\n"
                      << " [7] Return to Main Dashboard\n";

            int opt = UI::readInt("Action (1-7): ", 1, 7);
            if (opt == 1) {
                UI::clearScreen();
                UI::printHeader("ALL REGISTERED TASKS");
                UI::displayTaskList(storage_.tasks());
                UI::pause("Press [Enter] to return to Task Hub...");
            } else if (opt == 2) {
                UI::clearScreen();
                UI::printHeader("CREATE A NEW TASK");
                std::string title = UI::readString("Task Title: ");
                std::cout << "Category (1: ACADEMIC, 2: PERSONAL, 3: WORK, 4: EMERGENCY): ";
                int catInt = UI::readInt("", 1, 4);
                TaskCategory cat = (catInt == 4 ? TaskCategory::EMERGENCY :
                                   (catInt == 3 ? TaskCategory::WORK :
                                   (catInt == 2 ? TaskCategory::PERSONAL : TaskCategory::ACADEMIC)));

                std::cout << "Priority (1: LOW, 2: MEDIUM, 3: HIGH): ";
                int priInt = UI::readInt("", 1, 3);
                Priority pri = (priInt == 3 ? Priority::HIGH : (priInt == 1 ? Priority::LOW : Priority::MEDIUM));

                int dur = UI::readInt("Estimated Duration (minutes): ", 1, 10000);
                auto dl = UI::readDate("Deadline");

                std::cout << "Energy Required (1: LOW, 2: MEDIUM, 3: HIGH): ";
                int engInt = UI::readInt("", 1, 3);
                EnergyLevel eng = (engInt == 3 ? EnergyLevel::HIGH : (engInt == 1 ? EnergyLevel::LOW : EnergyLevel::MEDIUM));

                bool laptop = UI::confirm("Does this task require a laptop?");

                std::string depStr = UI::readString("Prerequisite Task IDs separated by comma (or blank for none): ", true);
                std::vector<int> deps;
                if (!depStr.empty()) {
                    std::stringstream ss(depStr);
                    std::string tok;
                    while (std::getline(ss, tok, ',')) {
                        try { deps.push_back(std::stoi(tok)); } catch (...) {}
                    }
                }

                Task newTask(storage_.nextId(), title, cat, pri, dur, dl, eng, laptop, deps);
                storage_.addTask(std::move(newTask));
                std::cout << "\n\033[32m[OK] Task created successfully!\033[0m\n";
                UI::pause("Press [Enter] to return to Task Hub...");
            } else if (opt == 3) {
                UI::clearScreen();
                UI::printHeader("EDIT EXISTING TASK");
                UI::displayTaskList(storage_.tasks());
                int id = UI::readInt("Enter Task ID to edit: ", 1, 100000);
                Task* t = storage_.findByIdMutable(id);
                if (!t) {
                    std::cout << "\033[31m[!] Task ID not found.\033[0m\n";
                } else {
                    std::string newTitle = UI::readString("New title (or press enter to keep \"" + t->title() + "\"): ", true);
                    if (!newTitle.empty()) t->setTitle(newTitle);

                    std::cout << "New duration in min (0 to keep " << t->duration() << "m): ";
                    int newDur = UI::readInt("", 0, 10000);
                    if (newDur > 0) t->setDuration(newDur);

                    storage_.save();
                    std::cout << "\n\033[32m[OK] Task #" << id << " updated successfully.\033[0m\n";
                }
                UI::pause("Press [Enter] to return to Task Hub...");
            } else if (opt == 4) {
                UI::clearScreen();
                UI::printHeader("TOGGLE TASK COMPLETION STATUS");
                UI::displayTaskList(storage_.tasks());
                int id = UI::readInt("Enter Task ID to complete/reopen: ", 1, 100000);
                if (storage_.toggleComplete(id)) {
                    std::cout << "\n\033[32m[OK] Task #" << id << " status updated.\033[0m\n";
                } else {
                    std::cout << "\033[31m[!] Task ID not found.\033[0m\n";
                }
                UI::pause("Press [Enter] to return to Task Hub...");
            } else if (opt == 5) {
                UI::clearScreen();
                UI::printHeader("DELETE A TASK");
                UI::displayTaskList(storage_.tasks());
                int id = UI::readInt("Enter Task ID to delete: ", 1, 100000);
                if (UI::confirm("Are you sure you want to permanently delete Task #" + std::to_string(id) + "?")) {
                    if (storage_.deleteTask(id)) std::cout << "\n\033[32m[OK] Task deleted.\033[0m\n";
                    else std::cout << "\033[31m[!] Task not found.\033[0m\n";
                }
                UI::pause("Press [Enter] to return to Task Hub...");
            } else if (opt == 6) {
                UI::clearScreen();
                UI::printHeader("SEARCH TASKS");
                std::string q = UI::readString("Enter search keyword: ");
                auto matches = storage_.searchByKeyword(q);
                if (matches.empty()) {
                    std::cout << "\n\033[33m(No tasks matching \"" << q << "\" found.)\033[0m\n";
                } else {
                    std::vector<Task> copy;
                    for (const auto* m : matches) copy.push_back(*m);
                    UI::displayTaskList(copy);
                }
                UI::pause("Press [Enter] to return to Task Hub...");
            } else if (opt == 7) {
                inTaskHub = false;
            }
        }
    }

    void handleWorkload() {
        UI::clearScreen();
        WorkloadReport report = engine_.analyzeWorkload(storage_.tasks(), userState_);
        UI::displayWorkload(report);
        UI::pause("Press [Enter] to return to Dashboard...");
    }

    void handleConflicts() {
        UI::clearScreen();
        auto conflicts = engine_.detectConflicts(storage_.tasks(), userState_);
        UI::displayConflicts(conflicts);
        UI::pause("Press [Enter] to return to Dashboard...");
    }

    void handleWhatIf() {
        UI::clearScreen();
        UI::printHeader("WHAT-IF SCENARIO SIMULATOR");
        std::cout << " [1] What if I take a rest and restore my energy & stress?\n"
                  << " [2] What if I delay a specific task's deadline?\n"
                  << " [3] What if I complete a specific task right now?\n"
                  << " [4] Back to Main Dashboard\n";

        int sub = UI::readInt("Simulation scenario (1-4): ", 1, 4);
        if (sub == 1) {
            UI::clearScreen();
            UI::printHeader("SIMULATE: REST & ENERGY RECOVERY");
            int newEnergy = UI::readInt("Hypothetical energy after rest (0-100%): ", 0, 100);
            int newTime = UI::readInt("Hypothetical available focus time (minutes): ", 0, 10000);
            UserState simulated = userState_;
            simulated.setEnergy(newEnergy);
            simulated.setAvailableTime(newTime);
            simulated.setStress(15);

            UI::clearScreen();
            SimulationOutcome outcome = engine_.simulateStateChange(storage_.tasks(), userState_, simulated);
            UI::displaySimulationComparison(outcome);
            UI::pause("Press [Enter] to return to Dashboard...");
        } else if (sub == 2) {
            UI::clearScreen();
            UI::printHeader("SIMULATE: POSTPONE TASK DEADLINE");
            UI::displayTaskList(storage_.tasks());
            int id = UI::readInt("Enter Task ID to delay: ", 1, 100000);
            int hours = UI::readInt("How many hours to push the deadline? ", 1, 720);

            UI::clearScreen();
            SimulationOutcome outcome = engine_.simulateDelayTask(storage_.tasks(), userState_, id, hours);
            UI::displaySimulationComparison(outcome);
            UI::pause("Press [Enter] to return to Dashboard...");
        } else if (sub == 3) {
            UI::clearScreen();
            UI::printHeader("SIMULATE: FINISH TASK FIRST");
            UI::displayTaskList(storage_.tasks());
            int id = UI::readInt("Enter Task ID to complete first: ", 1, 100000);

            UI::clearScreen();
            SimulationOutcome outcome = engine_.simulateCompleteFirst(storage_.tasks(), userState_, id);
            UI::displaySimulationComparison(outcome);
            UI::pause("Press [Enter] to return to Dashboard...");
        }
    }

    void handleUpdateState() {
        UI::clearScreen();
        UI::printHeader("CHECK-IN: UPDATE COGNITIVE & HARDWARE STATE");
        std::cout << "Help JARVIS adjust to how you are feeling right now:\n\n";

        int e = UI::readInt("  1. How is your energy level right now? (0-100%): ", 0, 100);
        int s = UI::readInt("  2. How stressed do you feel? (0-100%): ", 0, 100);
        int t = UI::readInt("  3. How many minutes of focus time do you have? ", 0, 10000);
        int b = UI::readInt("  4. What is your laptop/device battery level? (0-100%): ", 0, 100);

        userState_.setEnergy(e);
        userState_.setStress(s);
        userState_.setAvailableTime(t);
        userState_.setBatteryPercent(b);

        std::cout << "\n\033[32m[OK] Personal state updated! JARVIS will now adapt recommendations to this state.\033[0m\n";
        UI::pause("Press [Enter] to return to Dashboard...");
    }

    void handleHistory() {
        UI::clearScreen();
        auto hist = storage_.loadHistory();
        UI::displayHistory(hist);
        UI::pause("Press [Enter] to return to Dashboard...");
    }

public:
    JarvisApp() : userState_(80, 20, 120, 95), storage_("data") {}

    void run() {
        while (running_) {
            UI::clearScreen();

            int urgentCount = 0;
            int conflictCount = static_cast<int>(engine_.detectConflicts(storage_.tasks(), userState_).size());

            for (const auto& t : storage_.tasks()) {
                if (t.status() == TaskStatus::PENDING && t.deadline().has_value()) {
                    auto hours = std::chrono::duration_cast<std::chrono::hours>(*t.deadline() - userState_.currentTime()).count();
                    if (hours <= 24) ++urgentCount;
                }
            }

            std::size_t pendingCount = 0;
            for (const auto& t : storage_.tasks()) {
                if (t.status() == TaskStatus::PENDING) ++pendingCount;
            }

            UI::printEmpathyGreeting(userState_);
            UI::printDashboard(userState_, pendingCount, urgentCount, conflictCount);
            UI::printMainMenu();

            int choice = UI::readInt("Select an option (1-8): ", 1, 8);
            switch (choice) {
                case 1: handleAskJarvis(); break;
                case 2: handleManageTasks(); break;
                case 3: handleWorkload(); break;
                case 4: handleConflicts(); break;
                case 5: handleWhatIf(); break;
                case 6: handleUpdateState(); break;
                case 7: handleHistory(); break;
                case 8:
                default:
                    UI::clearScreen();
                    storage_.save();
                    std::cout << "\n\033[32m[OK] All tasks, states, and history logs safely stored. Goodbye!\033[0m\n\n";
                    running_ = false;
                    break;
            }
        }
    }
};

// ============================================================================
// SECTION 8: RAYLIB GRAPHICAL USER INTERFACE (JarvisGUI)
// ============================================================================

namespace gui {

const Color BG_DARK        = { 11, 15, 25, 255 };      // Main background
const Color PANEL_BG       = { 18, 25, 40, 255 };      // Card surface
const Color PANEL_BORDER   = { 32, 48, 76, 255 };      // Card stroke
const Color ACCENT_CYAN    = { 0, 229, 255, 255 };     // Electric cyan
const Color ACCENT_GREEN   = { 0, 230, 118, 255 };     // Vibrant Green
const Color ACCENT_AMBER   = { 255, 179, 0, 255 };     // Amber Gold
const Color ACCENT_RED     = { 255, 61, 0, 255 };      // Alert Red
const Color TEXT_PRIMARY   = { 240, 246, 252, 255 };   // Crisp white
const Color TEXT_MUTED     = { 136, 153, 175, 255 };   // Steel gray
const Color HOVER_OVERLAY  = { 255, 255, 255, 18 };    // Subtle hover glow

void DrawCard(Rectangle rec, Color bg = PANEL_BG, Color border = PANEL_BORDER, float roundness = 0.04f) {
    DrawRectangleRounded(rec, roundness, 8, bg);
    DrawRectangleRoundedLinesEx(rec, roundness, 8, 1.5f, border);
}

bool DrawButton(Rectangle rec, const char* text, bool active, Color normalBg, Color textCol = TEXT_PRIMARY) {
    Vector2 mouse = GetMousePosition();
    bool hovered = CheckCollisionPointRec(mouse, rec);
    Color bg = active ? ACCENT_CYAN : (hovered ? ColorAlpha(normalBg, 0.85f) : normalBg);
    Color fg = active ? BG_DARK : textCol;

    DrawRectangleRounded(rec, 0.15f, 6, bg);
    DrawRectangleRoundedLinesEx(rec, 0.15f, 6, 1.2f, active ? ACCENT_CYAN : PANEL_BORDER);
    if (hovered && !active) {
        DrawRectangleRounded(rec, 0.15f, 6, HOVER_OVERLAY);
    }

    int textW = MeasureText(text, 14);
    DrawText(text, static_cast<int>(rec.x + (rec.width - textW) / 2.0f), static_cast<int>(rec.y + (rec.height - 14) / 2.0f), 14, fg);
    return hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

void DrawProgressBar(Rectangle rec, float percent, Color fill, const char* label = nullptr) {
    DrawRectangleRounded(rec, 0.25f, 6, { 14, 20, 32, 255 });
    DrawRectangleRoundedLinesEx(rec, 0.25f, 6, 1.0f, PANEL_BORDER);

    float p = std::clamp(percent, 0.0f, 100.0f);
    if (p > 0.0f) {
        Rectangle fillRec = { rec.x + 2, rec.y + 2, (rec.width - 4) * (p / 100.0f), rec.height - 4 };
        DrawRectangleRounded(fillRec, 0.25f, 6, fill);
    }

    if (label) {
        DrawText(label, static_cast<int>(rec.x + rec.width + 10), static_cast<int>(rec.y + 2), 14, TEXT_PRIMARY);
    }
}

void DrawSlider(Rectangle rec, int& val, int minVal, int maxVal, const char* label, const char* suffix, Color fillCol) {
    DrawText(label, static_cast<int>(rec.x), static_cast<int>(rec.y - 18), 13, TEXT_MUTED);

    std::string valStr = std::to_string(val) + suffix;
    int valW = MeasureText(valStr.c_str(), 13);
    DrawText(valStr.c_str(), static_cast<int>(rec.x + rec.width - valW), static_cast<int>(rec.y - 18), 13, fillCol);

    Vector2 mouse = GetMousePosition();
    bool hovered = CheckCollisionPointRec(mouse, rec);

    if (hovered && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        float ratio = std::clamp((mouse.x - rec.x) / rec.width, 0.0f, 1.0f);
        val = static_cast<int>(minVal + ratio * (maxVal - minVal));
    }

    float p = (val - minVal) * 100.0f / (maxVal - minVal);
    DrawProgressBar(rec, p, fillCol);

    float knobX = rec.x + (rec.width * (p / 100.0f));
    DrawCircle(static_cast<int>(knobX), static_cast<int>(rec.y + rec.height / 2), 7.0f, TEXT_PRIMARY);
    DrawCircle(static_cast<int>(knobX), static_cast<int>(rec.y + rec.height / 2), 4.0f, fillCol);
}

} // namespace gui

void JarvisGUI::run(Storage& storage, UserState& userState, DecisionEngine& engine, bool testMode, int initialTab) {
    const int screenWidth = 1280;
    const int screenHeight = 820;

    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(screenWidth, screenHeight, "J.A.R.V.I.S. - Decision & Burnout Prevention Engine");
    SetTargetFPS(60);
    SetExitKey(KEY_NULL); // Don't let ESC close window directly

    int currentTab = std::clamp(initialTab, 0, 4); // 0: HUD, 1: Tasks, 2: Simulator, 3: Bottlenecks, 4: History
    std::string statusNotice = "System operational. Engine synchronized with real-time state.";
    int frameCounter = 0;

    // New task modal fields
    bool showAddModal = false;
    char titleInput[128] = "Prepare Final Project Demo";
    int titleLen = static_cast<int>(std::strlen(titleInput));
    int newCatIdx = 0; // 0: Academic, 1: Personal, 2: Work, 3: Emergency
    int newPriIdx = 2; // 0: Low, 1: Med, 2: High
    int newDuration = 60;
    int newEnergyIdx = 2; // 0: Low, 1: Med, 2: High
    bool newLaptopReq = true;

    // Simulation states
    int simEnergy = 90;
    int simTime = 120;
    int simDelayHours = 24;

    while (!WindowShouldClose()) {
        // Recalculate recommendation and audit reports live
        Recommendation rec = engine.evaluate(storage.tasks(), userState);
        WorkloadReport workload = engine.analyzeWorkload(storage.tasks(), userState);
        auto conflicts = engine.detectConflicts(storage.tasks(), userState);

        BeginDrawing();
        ClearBackground(gui::BG_DARK);

        // ====================================================================
        // TOP NAVIGATION BAR
        // ====================================================================
        DrawRectangle(0, 0, screenWidth, 68, { 14, 20, 34, 255 });
        DrawLine(0, 68, screenWidth, 68, gui::PANEL_BORDER);

        // Logo & Branding
        DrawText("J.A.R.V.I.S.", 24, 14, 24, gui::ACCENT_CYAN);
        DrawText("DECISION INTELLIGENCE & BURNOUT SHIELD", 24, 42, 11, gui::TEXT_MUTED);

        // Navigation Tabs
        const char* tabLabels[] = {
            "DECISION HUD",
            "TASK HUB",
            "SIMULATOR",
            "BOTTLENECKS",
            "DECISION LOG"
        };

        float tabStartX = 340.0f;
        for (int i = 0; i < 5; ++i) {
            Rectangle tabRec = { tabStartX + (i * 155.0f), 16.0f, 145.0f, 36.0f };
            if (gui::DrawButton(tabRec, tabLabels[i], currentTab == i, { 20, 28, 46, 255 })) {
                currentTab = i;
            }
        }

        // ====================================================================
        // LEFT SIDEBAR: BIOMETRICS & LIVE HARDWARE STATE CONTROLS
        // ====================================================================
        Rectangle sideRec = { 20.0f, 82.0f, 320.0f, 720.0f };
        gui::DrawCard(sideRec);

        DrawText("PERSONAL OPERATIONAL STATE", 38, 100, 14, gui::ACCENT_CYAN);
        DrawLine(38, 122, 320, 122, gui::PANEL_BORDER);

        int curEnergy = userState.energy();
        int curStress = userState.stress();
        int curTime = userState.availableTime();
        int curBattery = userState.batteryPercent();

        // Sliders
        Rectangle s1 = { 40.0f, 155.0f, 260.0f, 10.0f };
        gui::DrawSlider(s1, curEnergy, 0, 100, "Energy Stamina", "%", curEnergy >= 65 ? gui::ACCENT_GREEN : (curEnergy >= 35 ? gui::ACCENT_AMBER : gui::ACCENT_RED));
        userState.setEnergy(curEnergy);

        Rectangle s2 = { 40.0f, 205.0f, 260.0f, 10.0f };
        gui::DrawSlider(s2, curStress, 0, 100, "Cognitive Stress Level", "%", curStress <= 35 ? gui::ACCENT_GREEN : (curStress <= 65 ? gui::ACCENT_AMBER : gui::ACCENT_RED));
        userState.setStress(curStress);

        Rectangle s3 = { 40.0f, 255.0f, 260.0f, 10.0f };
        gui::DrawSlider(s3, curTime, 15, 300, "Available Focus Time", "m", gui::ACCENT_CYAN);
        userState.setAvailableTime(curTime);

        Rectangle s4 = { 40.0f, 305.0f, 260.0f, 10.0f };
        gui::DrawSlider(s4, curBattery, 0, 100, "Laptop / Hardware Battery", "%", curBattery >= 25 ? gui::ACCENT_GREEN : gui::ACCENT_RED);
        userState.setBatteryPercent(curBattery);

        // Empathy AI Guidance Box
        Rectangle empathyRec = { 35.0f, 345.0f, 280.0f, 130.0f };
        gui::DrawCard(empathyRec, { 14, 22, 36, 255 }, gui::PANEL_BORDER, 0.06f);
        DrawText("JARVIS EMPATHY MONITOR", 48, 357, 12, gui::ACCENT_AMBER);

        std::string adviceStr;
        if (curEnergy >= 70 && curStress <= 35) {
            adviceStr = "High cognitive energy & low stress.\nOptimal peak focus window.\nTackle challenging academic goals.";
        } else if (curEnergy <= 35 && curStress >= 60) {
            adviceStr = "High stress & low energy detected.\nRisk of fatigue and burnout.\nPacing with lightweight items.";
        } else if (curEnergy <= 35) {
            adviceStr = "Energy is depleted.\nPrioritizing low-stamina wins\nand restorative rest.";
        } else if (curStress >= 60) {
            adviceStr = "Stress is elevated.\nTake a breath—execute one small\nfocused item at a time.";
        } else {
            adviceStr = "Balanced mental stamina.\nMaintain steady momentum.";
        }
        DrawText(adviceStr.c_str(), 48, 380, 12, gui::TEXT_PRIMARY);

        // Capacity & Workload Gauge Card
        Rectangle workRec = { 35.0f, 490.0f, 280.0f, 140.0f };
        gui::DrawCard(workRec, { 14, 22, 36, 255 }, gui::PANEL_BORDER, 0.06f);
        DrawText("COGNITIVE CAPACITY AUDIT", 48, 502, 12, gui::ACCENT_CYAN);

        double capUtil = (userState.availableTime() > 0)
            ? (static_cast<double>(workload.totalPendingMinutes) / userState.availableTime()) * 100.0
            : 100.0;
        Color capColor = (capUtil > 130.0) ? gui::ACCENT_RED : (capUtil > 80.0 ? gui::ACCENT_AMBER : gui::ACCENT_GREEN);

        std::string capStr = "Utilization: " + std::to_string(static_cast<int>(capUtil)) + "% [" + toString(workload.status) + "]";
        DrawText(capStr.c_str(), 48, 524, 13, capColor);

        Rectangle capBar = { 48.0f, 546.0f, 254.0f, 10.0f };
        gui::DrawProgressBar(capBar, static_cast<float>(capUtil), capColor);

        std::string pendStr = "Pending: " + std::to_string(workload.totalPendingMinutes) + "m / Free: " + std::to_string(userState.availableTime()) + "m";
        DrawText(pendStr.c_str(), 48, 566, 12, gui::TEXT_MUTED);

        if (!conflicts.empty()) {
            std::string cAlert = "[!] " + std::to_string(conflicts.size()) + " Active Schedule Conflict(s)";
            DrawText(cAlert.c_str(), 48, 592, 12, gui::ACCENT_RED);
        } else {
            DrawText("[OK] Prerequisites Satisfied", 48, 592, 12, gui::ACCENT_GREEN);
        }

        // Reset to Default button
        Rectangle resetBtn = { 45.0f, 650.0f, 260.0f, 34.0f };
        if (gui::DrawButton(resetBtn, "Reset State to Defaults", false, { 25, 36, 56, 255 })) {
            userState.setEnergy(80);
            userState.setStress(20);
            userState.setAvailableTime(120);
            userState.setBatteryPercent(95);
            statusNotice = "Personal state reset to default optimal configuration.";
        }

        // Live status bar on bottom of sidebar
        DrawText(statusNotice.c_str(), 35, 760, 11, gui::TEXT_MUTED);

        // ====================================================================
        // MAIN DISPLAY AREA (SWITCHED BY TAB)
        // ====================================================================
        float mainX = 358.0f;
        float mainY = 82.0f;
        float mainW = 902.0f;
        float mainH = 720.0f;

        if (currentTab == 0) {
            // ----------------------------------------------------------------
            // TAB 0: ⚡ DECISION HUD & RECOMMENDATION
            // ----------------------------------------------------------------
            Rectangle heroRec = { mainX, mainY, mainW, 350.0f };
            gui::DrawCard(heroRec, gui::PANEL_BG, gui::ACCENT_CYAN, 0.04f);

            DrawText("#1 JARVIS OPTIMAL ACTION RECOMMENDATION", static_cast<int>(mainX + 24), static_cast<int>(mainY + 20), 13, gui::ACCENT_CYAN);

            if (rec.hasRecommendation) {
                const auto& top = rec.topTask;

                // Task title
                std::string tTitle = "#" + std::to_string(top.task->id()) + "  " + top.task->title();
                DrawText(tTitle.c_str(), static_cast<int>(mainX + 24), static_cast<int>(mainY + 45), 22, gui::TEXT_PRIMARY);

                // Meta Badges
                float badgeX = mainX + 24;
                float badgeY = mainY + 82;

                auto drawChip = [&](const char* text, Color bg, Color fg) {
                    int w = MeasureText(text, 12) + 16;
                    Rectangle chip = { badgeX, badgeY, static_cast<float>(w), 24.0f };
                    DrawRectangleRounded(chip, 0.4f, 4, bg);
                    DrawText(text, static_cast<int>(badgeX + 8), static_cast<int>(badgeY + 5), 12, fg);
                    badgeX += w + 8;
                };

                drawChip(toString(top.task->category()).c_str(), { 20, 45, 80, 255 }, gui::ACCENT_CYAN);
                drawChip((toString(top.task->priority()) + " PRIORITY").c_str(), top.task->priority() == Priority::HIGH ? Color{ 80, 20, 20, 255 } : Color{ 60, 50, 20, 255 }, top.task->priority() == Priority::HIGH ? gui::ACCENT_RED : gui::ACCENT_AMBER);
                drawChip((std::to_string(top.task->duration()) + " MINUTES").c_str(), { 30, 40, 55, 255 }, gui::TEXT_PRIMARY);
                drawChip((toString(top.task->energyRequired()) + " ENERGY").c_str(), { 20, 60, 40, 255 }, gui::ACCENT_GREEN);
                drawChip(("RISK: " + toString(top.risk)).c_str(), { 60, 30, 20, 255 }, gui::ACCENT_AMBER);

                // Score dial / circle
                Rectangle scoreBox = { mainX + mainW - 170.0f, mainY + 30.0f, 140.0f, 100.0f };
                gui::DrawCard(scoreBox, { 14, 22, 38, 255 }, gui::ACCENT_CYAN, 0.08f);
                DrawText("DECISION SCORE", static_cast<int>(scoreBox.x + 16), static_cast<int>(scoreBox.y + 16), 11, gui::TEXT_MUTED);

                std::ostringstream scStream;
                scStream << std::fixed << std::setprecision(1) << top.score;
                std::string scStr = scStream.str();
                DrawText(scStr.c_str(), static_cast<int>(scoreBox.x + 22), static_cast<int>(scoreBox.y + 36), 34, gui::ACCENT_CYAN);
                DrawText("/ 100.0", static_cast<int>(scoreBox.x + 85), static_cast<int>(scoreBox.y + 54), 13, gui::TEXT_MUTED);

                // Rationale Box
                Rectangle ratRec = { mainX + 24, mainY + 120.0f, mainW - 48.0f, 60.0f };
                gui::DrawCard(ratRec, { 14, 20, 32, 255 }, gui::PANEL_BORDER, 0.06f);
                DrawText("WHY JARVIS PICKED THIS:", static_cast<int>(ratRec.x + 14), static_cast<int>(ratRec.y + 12), 11, gui::ACCENT_AMBER);
                DrawText(rec.reasoning.c_str(), static_cast<int>(ratRec.x + 14), static_cast<int>(ratRec.y + 30), 14, gui::TEXT_PRIMARY);

                // Action Buttons
                Rectangle act1 = { mainX + 24, mainY + 195.0f, 220.0f, 38.0f };
                if (gui::DrawButton(act1, "[V] Mark Completed Now", false, gui::ACCENT_GREEN, gui::BG_DARK)) {
                    storage.toggleComplete(top.task->id());
                    statusNotice = "Task #" + std::to_string(top.task->id()) + " completed! JARVIS recalculated next priority.";
                }

                Rectangle act2 = { mainX + 260, mainY + 195.0f, 220.0f, 38.0f };
                if (gui::DrawButton(act2, "Log Decision to History", false, { 30, 45, 70, 255 })) {
                    HistoryRecord hr;
                    std::time_t t = std::chrono::system_clock::to_time_t(userState.currentTime());
                    std::tm tmv{};
#if defined(_WIN32)
                    localtime_s(&tmv, &t);
#else
                    localtime_r(&t, &tmv);
#endif
                    std::ostringstream oss;
                    oss << std::put_time(&tmv, "%Y-%m-%d %H:%M");
                    hr.timestamp = oss.str();
                    hr.taskId = top.task->id();
                    hr.title = top.task->title();
                    hr.score = top.score;
                    hr.risk = toString(top.risk);
                    storage.appendHistory(hr);
                    statusNotice = "Decision record logged to history audit file.";
                }

                if (!top.warnings.empty()) {
                    Rectangle warnRec = { mainX + 24, mainY + 250.0f, mainW - 48.0f, 75.0f };
                    gui::DrawCard(warnRec, { 35, 25, 20, 255 }, gui::ACCENT_AMBER, 0.05f);
                    DrawText("[!] ATTENTION FACTOR WARNINGS:", static_cast<int>(warnRec.x + 14), static_cast<int>(warnRec.y + 10), 12, gui::ACCENT_AMBER);
                    int wy = static_cast<int>(warnRec.y + 28);
                    for (const auto& w : top.warnings) {
                        DrawText(("- " + w).c_str(), static_cast<int>(warnRec.x + 14), wy, 12, gui::TEXT_PRIMARY);
                        wy += 18;
                    }
                }
            } else {
                DrawText(rec.reasoning.c_str(), static_cast<int>(mainX + 24), static_cast<int>(mainY + 60), 16, gui::ACCENT_AMBER);
            }

            // Lower Section: Factor Breakdown & Alternatives
            float lowerY = mainY + 368.0f;
            float lowerH = mainH - 368.0f;

            // Factor Breakdown Panel
            Rectangle factorRec = { mainX, lowerY, 490.0f, lowerH };
            gui::DrawCard(factorRec);
            DrawText("6-FACTOR WEIGHTED EVALUATION MATRIX", static_cast<int>(factorRec.x + 20), static_cast<int>(factorRec.y + 18), 13, gui::ACCENT_CYAN);
            DrawLine(factorRec.x + 20, factorRec.y + 38, factorRec.x + 470, factorRec.y + 38, gui::PANEL_BORDER);

            if (rec.hasRecommendation) {
                float fy = factorRec.y + 55.0f;
                for (const auto& [factor, score] : rec.topTask.breakdown) {
                    DrawText(factor.c_str(), static_cast<int>(factorRec.x + 20), static_cast<int>(fy), 13, gui::TEXT_PRIMARY);

                    std::string scTxt = std::to_string(static_cast<int>(score)) + "/100";
                    DrawText(scTxt.c_str(), static_cast<int>(factorRec.x + 200), static_cast<int>(fy), 13, gui::ACCENT_CYAN);

                    Rectangle barRec = { factorRec.x + 260.0f, fy + 2.0f, 200.0f, 10.0f };
                    Color barCol = (score >= 80.0) ? gui::ACCENT_GREEN : (score >= 50.0 ? gui::ACCENT_AMBER : gui::ACCENT_RED);
                    gui::DrawProgressBar(barRec, static_cast<float>(score), barCol);

                    fy += 38.0f;
                }
            }

            // Runner-Up Alternatives Panel
            Rectangle altRec = { mainX + 508.0f, lowerY, mainW - 508.0f, lowerH };
            gui::DrawCard(altRec);
            DrawText("ALTERNATIVE CANDIDATES (RUNNER-UPS)", static_cast<int>(altRec.x + 20), static_cast<int>(altRec.y + 18), 13, gui::ACCENT_AMBER);
            DrawLine(altRec.x + 20, altRec.y + 38, altRec.x + altRec.width - 20, altRec.y + 38, gui::PANEL_BORDER);

            if (rec.alternatives.empty()) {
                DrawText("No alternative candidates available.", static_cast<int>(altRec.x + 20), static_cast<int>(altRec.y + 60), 13, gui::TEXT_MUTED);
            } else {
                float ay = altRec.y + 55.0f;
                for (const auto& alt : rec.alternatives) {
                    Rectangle aCard = { altRec.x + 16, ay, altRec.width - 32, 90 };
                    gui::DrawCard(aCard, { 14, 22, 36, 255 }, gui::PANEL_BORDER, 0.06f);

                    std::string aTitle = "#" + std::to_string(alt.task->id()) + " " + alt.task->title();
                    if (aTitle.size() > 28) aTitle = aTitle.substr(0, 25) + "...";
                    DrawText(aTitle.c_str(), static_cast<int>(aCard.x + 14), static_cast<int>(aCard.y + 14), 14, gui::TEXT_PRIMARY);

                    std::string meta = toString(alt.task->category()) + " | " + toString(alt.task->priority()) + " Pri | " + std::to_string(alt.task->duration()) + "m";
                    DrawText(meta.c_str(), static_cast<int>(aCard.x + 14), static_cast<int>(aCard.y + 36), 12, gui::TEXT_MUTED);

                    std::ostringstream altSc;
                    altSc << "Score: " << std::fixed << std::setprecision(1) << alt.score << " / 100";
                    DrawText(altSc.str().c_str(), static_cast<int>(aCard.x + 14), static_cast<int>(aCard.y + 58), 12, gui::ACCENT_CYAN);

                    Rectangle completeAltBtn = { aCard.x + aCard.width - 110, aCard.y + 28, 95, 32 };
                    if (gui::DrawButton(completeAltBtn, "Done", false, { 25, 40, 65, 255 })) {
                        storage.toggleComplete(alt.task->id());
                        statusNotice = "Completed alternative task #" + std::to_string(alt.task->id());
                    }

                    ay += 105.0f;
                }
            }

        } else if (currentTab == 1) {
            // ----------------------------------------------------------------
            // TAB 1: 📋 TASK MANAGEMENT HUB
            // ----------------------------------------------------------------
            Rectangle hubRec = { mainX, mainY, mainW, mainH };
            gui::DrawCard(hubRec);

            DrawText("REGISTERED TASK INVENTORY", static_cast<int>(mainX + 24), static_cast<int>(mainY + 20), 16, gui::ACCENT_CYAN);
            int tTitleW = MeasureText("REGISTERED TASK INVENTORY", 16);
            std::string tCountStr = "(" + std::to_string(storage.tasks().size()) + " Total Registered)";
            DrawText(tCountStr.c_str(), static_cast<int>(mainX + 24 + tTitleW + 12), static_cast<int>(mainY + 22), 14, gui::TEXT_MUTED);

            Rectangle addBtnRec = { mainX + mainW - 160.0f, mainY + 16.0f, 136.0f, 34.0f };
            if (gui::DrawButton(addBtnRec, showAddModal ? "Cancel" : "+ Create Task", showAddModal, gui::ACCENT_CYAN)) {
                showAddModal = !showAddModal;
            }

            DrawLine(mainX + 20, mainY + 60, mainX + mainW - 20, mainY + 60, gui::PANEL_BORDER);

            if (showAddModal) {
                // Interactive Add Task Form Panel
                Rectangle formRec = { mainX + 24, mainY + 75, mainW - 48, 220 };
                gui::DrawCard(formRec, { 14, 22, 38, 255 }, gui::ACCENT_CYAN, 0.05f);

                DrawText("CREATE A NEW TASK ENTITY", static_cast<int>(formRec.x + 20), static_cast<int>(formRec.y + 16), 14, gui::ACCENT_CYAN);

                // Title Input Field
                DrawText("Task Title (Type keyboard to edit):", static_cast<int>(formRec.x + 20), static_cast<int>(formRec.y + 44), 12, gui::TEXT_MUTED);
                Rectangle inputRec = { formRec.x + 20, formRec.y + 64, formRec.width - 40, 32 };
                DrawRectangleRec(inputRec, { 10, 14, 24, 255 });
                DrawRectangleLinesEx(inputRec, 1.2f, gui::ACCENT_CYAN);
                DrawText(titleInput, static_cast<int>(inputRec.x + 10), static_cast<int>(inputRec.y + 8), 14, gui::TEXT_PRIMARY);

                // Handle text input
                int ch = GetCharPressed();
                while (ch > 0) {
                    if ((ch >= 32) && (ch <= 125) && (titleLen < 120)) {
                        titleInput[titleLen] = static_cast<char>(ch);
                        titleInput[titleLen + 1] = '\0';
                        titleLen++;
                    }
                    ch = GetCharPressed();
                }
                if (IsKeyPressed(KEY_BACKSPACE) && titleLen > 0) {
                    titleLen--;
                    titleInput[titleLen] = '\0';
                }

                // Category Buttons
                DrawText("Category:", static_cast<int>(formRec.x + 20), static_cast<int>(formRec.y + 112), 12, gui::TEXT_MUTED);
                const char* cats[] = { "Academic", "Personal", "Work", "Emergency" };
                for (int ci = 0; ci < 4; ++ci) {
                    Rectangle catBtn = { formRec.x + 90 + (ci * 88.0f), formRec.y + 108.0f, 80.0f, 26.0f };
                    if (gui::DrawButton(catBtn, cats[ci], newCatIdx == ci, { 25, 35, 55, 255 })) {
                        newCatIdx = ci;
                    }
                }

                // Priority Buttons
                DrawText("Priority:", static_cast<int>(formRec.x + 470), static_cast<int>(formRec.y + 112), 12, gui::TEXT_MUTED);
                const char* pris[] = { "Low", "Med", "High" };
                for (int pi = 0; pi < 3; ++pi) {
                    Rectangle priBtn = { formRec.x + 530 + (pi * 65.0f), formRec.y + 108.0f, 58.0f, 26.0f };
                    if (gui::DrawButton(priBtn, pris[pi], newPriIdx == pi, { 25, 35, 55, 255 })) {
                        newPriIdx = pi;
                    }
                }

                // Duration Selector
                DrawText("Duration:", static_cast<int>(formRec.x + 20), static_cast<int>(formRec.y + 152), 12, gui::TEXT_MUTED);
                int durPresets[] = { 15, 30, 45, 60, 90, 120 };
                for (int di = 0; di < 6; ++di) {
                    std::string dLabel = std::to_string(durPresets[di]) + "m";
                    Rectangle durBtn = { formRec.x + 90 + (di * 58.0f), formRec.y + 148.0f, 52.0f, 26.0f };
                    if (gui::DrawButton(durBtn, dLabel.c_str(), newDuration == durPresets[di], { 25, 35, 55, 255 })) {
                        newDuration = durPresets[di];
                    }
                }

                // Submit Button
                Rectangle submitBtn = { formRec.x + formRec.width - 150, formRec.y + 148.0f, 130.0f, 36.0f };
                if (gui::DrawButton(submitBtn, "+ Save Task", false, gui::ACCENT_GREEN, gui::BG_DARK)) {
                    if (titleLen > 0) {
                        TaskCategory cat = (newCatIdx == 3 ? TaskCategory::EMERGENCY : (newCatIdx == 2 ? TaskCategory::WORK : (newCatIdx == 1 ? TaskCategory::PERSONAL : TaskCategory::ACADEMIC)));
                        Priority pri = (newPriIdx == 2 ? Priority::HIGH : (newPriIdx == 1 ? Priority::MEDIUM : Priority::LOW));
                        EnergyLevel eng = (newEnergyIdx == 2 ? EnergyLevel::HIGH : (newEnergyIdx == 1 ? EnergyLevel::MEDIUM : EnergyLevel::LOW));

                        Task newTask(storage.nextId(), titleInput, cat, pri, newDuration, std::nullopt, eng, newLaptopReq);
                        storage.addTask(std::move(newTask));
                        showAddModal = false;
                        statusNotice = "New task created and saved to data/tasks.csv!";
                    }
                }
            }

            // Task List
            float listY = showAddModal ? mainY + 310.0f : mainY + 80.0f;

            if (storage.tasks().empty()) {
                DrawText("No tasks registered in the system yet. Click '+ Create Task' above!", static_cast<int>(mainX + 40), static_cast<int>(listY + 40), 14, gui::ACCENT_AMBER);
            } else {
                float rowY = listY;
                for (const auto& t : storage.tasks()) {
                    if (rowY + 68.0f > mainY + mainH - 20.0f) break; // Viewport limit

                    Rectangle rowRec = { mainX + 24, rowY, mainW - 48, 64 };
                    bool isCompleted = (t.status() == TaskStatus::COMPLETED);
                    Color rBg = isCompleted ? Color{ 14, 20, 30, 200 } : Color{ 16, 24, 40, 255 };
                    gui::DrawCard(rowRec, rBg, isCompleted ? Color{ 25, 40, 55, 255 } : gui::PANEL_BORDER, 0.05f);

                    // Status indicator line
                    Color stCol = isCompleted ? gui::ACCENT_GREEN : (t.priority() == Priority::HIGH ? gui::ACCENT_RED : gui::ACCENT_AMBER);
                    DrawRectangle(static_cast<int>(rowRec.x + 2), static_cast<int>(rowRec.y + 6), 4, static_cast<int>(rowRec.height - 12), stCol);

                    // Task ID & Title
                    std::string idStr = "#" + std::to_string(t.id());
                    DrawText(idStr.c_str(), static_cast<int>(rowRec.x + 16), static_cast<int>(rowRec.y + 14), 14, gui::ACCENT_CYAN);

                    std::string tTitle = t.title();
                    if (tTitle.size() > 38) tTitle = tTitle.substr(0, 35) + "...";
                    DrawText(tTitle.c_str(), static_cast<int>(rowRec.x + 55), static_cast<int>(rowRec.y + 14), 15, isCompleted ? gui::TEXT_MUTED : gui::TEXT_PRIMARY);

                    // Sub meta info
                    std::string subInfo = toString(t.category()) + "  |  " + toString(t.priority()) + " Pri  |  " +
                                          std::to_string(t.duration()) + " min  |  Energy: " + toString(t.energyRequired());
                    if (!t.dependsOn().empty()) {
                        subInfo += "  |  Prereqs: [";
                        for (size_t di = 0; di < t.dependsOn().size(); ++di) {
                            if (di > 0) subInfo += ", ";
                            subInfo += "#" + std::to_string(t.dependsOn()[di]);
                        }
                        subInfo += "]";
                    }
                    DrawText(subInfo.c_str(), static_cast<int>(rowRec.x + 55), static_cast<int>(rowRec.y + 36), 12, gui::TEXT_MUTED);

                    // Toggle Complete Button
                    Rectangle togBtn = { rowRec.x + rowRec.width - 195, rowRec.y + 16, 105, 32 };
                    const char* togLabel = isCompleted ? "Reopen" : "Done";
                    if (gui::DrawButton(togBtn, togLabel, false, isCompleted ? Color{ 25, 40, 60, 255 } : gui::ACCENT_GREEN, isCompleted ? gui::TEXT_PRIMARY : gui::BG_DARK)) {
                        storage.toggleComplete(t.id());
                        statusNotice = "Toggled status for Task #" + std::to_string(t.id());
                    }

                    // Delete Button
                    Rectangle delBtn = { rowRec.x + rowRec.width - 78, rowRec.y + 16, 64, 32 };
                    if (gui::DrawButton(delBtn, "Del", false, { 45, 20, 20, 255 }, gui::ACCENT_RED)) {
                        storage.deleteTask(t.id());
                        statusNotice = "Deleted Task #" + std::to_string(t.id());
                    }

                    rowY += 74.0f;
                }
            }

        } else if (currentTab == 2) {
            // ----------------------------------------------------------------
            // TAB 2: 🔮 WHAT-IF SCENARIO SIMULATOR
            // ----------------------------------------------------------------
            Rectangle simCard = { mainX, mainY, mainW, mainH };
            gui::DrawCard(simCard);

            DrawText("WHAT-IF COUNTERFACTUAL SCENARIO SIMULATOR", static_cast<int>(mainX + 24), static_cast<int>(mainY + 20), 16, gui::ACCENT_CYAN);
            DrawText("Simulate hypothetical changes to stamina, deadlines, or task sequences before committing.", static_cast<int>(mainX + 24), static_cast<int>(mainY + 44), 12, gui::TEXT_MUTED);
            DrawLine(mainX + 20, mainY + 68, mainX + mainW - 20, mainY + 68, gui::PANEL_BORDER);

            // Scenario 1: Rest & Recovery
            Rectangle sc1 = { mainX + 24, mainY + 85, (mainW - 64) / 2.0f, 280 };
            gui::DrawCard(sc1, { 14, 22, 36, 255 }, gui::PANEL_BORDER, 0.05f);
            DrawText("SCENARIO 1: REST & STAMINA RESTORATION", static_cast<int>(sc1.x + 20), static_cast<int>(sc1.y + 16), 13, gui::ACCENT_GREEN);

            Rectangle simS1 = { sc1.x + 20, sc1.y + 60, sc1.width - 40, 10 };
            gui::DrawSlider(simS1, simEnergy, 10, 100, "Hypothetical Energy After Rest", "%", gui::ACCENT_GREEN);

            Rectangle simS2 = { sc1.x + 20, sc1.y + 110, sc1.width - 40, 10 };
            gui::DrawSlider(simS2, simTime, 15, 240, "Hypothetical Focus Time", "m", gui::ACCENT_CYAN);

            UserState simulatedUser = userState;
            simulatedUser.setEnergy(simEnergy);
            simulatedUser.setAvailableTime(simTime);
            simulatedUser.setStress(15); // Rest reduces stress

            SimulationOutcome out1 = engine.simulateStateChange(storage.tasks(), userState, simulatedUser);

            DrawText("Simulated Decision Outcome:", static_cast<int>(sc1.x + 20), static_cast<int>(sc1.y + 155), 12, gui::TEXT_MUTED);
            if (out1.recommendation.hasRecommendation) {
                std::string sRec = ">> Top Choice: #" + std::to_string(out1.recommendation.topTask.task->id()) + " \"" + out1.recommendation.topTask.task->title() + "\"";
                if (sRec.size() > 42) sRec = sRec.substr(0, 39) + "...";
                DrawText(sRec.c_str(), static_cast<int>(sc1.x + 20), static_cast<int>(sc1.y + 175), 13, gui::ACCENT_CYAN);
            }
            for (size_t ni = 0; ni < out1.notes.size() && ni < 2; ++ni) {
                DrawText(out1.notes[ni].c_str(), static_cast<int>(sc1.x + 20), static_cast<int>(sc1.y + 205 + (ni * 20)), 11, gui::TEXT_PRIMARY);
            }

            // Scenario 2: Postpone Deadline
            Rectangle sc2 = { sc1.x + sc1.width + 16, mainY + 85, sc1.width, 280 };
            gui::DrawCard(sc2, { 14, 22, 36, 255 }, gui::PANEL_BORDER, 0.05f);
            DrawText("SCENARIO 2: POSTPONE TOP TASK DEADLINE", static_cast<int>(sc2.x + 20), static_cast<int>(sc2.y + 16), 13, gui::ACCENT_AMBER);

            Rectangle simS3 = { sc2.x + 20, sc2.y + 60, sc2.width - 40, 10 };
            gui::DrawSlider(simS3, simDelayHours, 1, 72, "Deadline Postponement", " hours", gui::ACCENT_AMBER);

            if (rec.hasRecommendation) {
                SimulationOutcome out2 = engine.simulateDelayTask(storage.tasks(), userState, rec.topTask.task->id(), simDelayHours);
                DrawText("Simulated Outcome on Schedule Pressure:", static_cast<int>(sc2.x + 20), static_cast<int>(sc2.y + 115), 12, gui::TEXT_MUTED);
                if (out2.recommendation.hasRecommendation) {
                    std::string sRec = ">> Shifted Top Choice: #" + std::to_string(out2.recommendation.topTask.task->id()) + " \"" + out2.recommendation.topTask.task->title() + "\"";
                    if (sRec.size() > 42) sRec = sRec.substr(0, 39) + "...";
                    DrawText(sRec.c_str(), static_cast<int>(sc2.x + 20), static_cast<int>(sc2.y + 138), 13, gui::ACCENT_CYAN);
                }
                for (size_t ni = 0; ni < out2.notes.size() && ni < 3; ++ni) {
                    DrawText(out2.notes[ni].c_str(), static_cast<int>(sc2.x + 20), static_cast<int>(sc2.y + 175 + (ni * 20)), 11, gui::TEXT_PRIMARY);
                }
            } else {
                DrawText("No task currently recommended to delay.", static_cast<int>(sc2.x + 20), static_cast<int>(sc2.y + 120), 12, gui::TEXT_MUTED);
            }

            // Scenario 3: Complete First
            Rectangle sc3 = { mainX + 24, mainY + 385, mainW - 48, 300 };
            gui::DrawCard(sc3, { 14, 22, 36, 255 }, gui::PANEL_BORDER, 0.05f);
            DrawText("SCENARIO 3: SPRINT COMPLETION & SUBSEQUENT ACTION PLANNING", static_cast<int>(sc3.x + 20), static_cast<int>(sc3.y + 16), 13, gui::ACCENT_CYAN);

            if (rec.hasRecommendation) {
                SimulationOutcome out3 = engine.simulateCompleteFirst(storage.tasks(), userState, rec.topTask.task->id());
                int sy = static_cast<int>(sc3.y + 55);
                for (const auto& note : out3.notes) {
                    DrawText(note.c_str(), static_cast<int>(sc3.x + 20), sy, 13, gui::TEXT_PRIMARY);
                    sy += 28;
                }
                if (out3.recommendation.hasRecommendation) {
                    std::string nxt = ">> Projected Follow-Up Step: Task #" + std::to_string(out3.recommendation.topTask.task->id()) +
                                      " \"" + out3.recommendation.topTask.task->title() + "\" (Score: " +
                                      std::to_string(static_cast<int>(out3.recommendation.topTask.score)) + "/100)";
                    DrawText(nxt.c_str(), static_cast<int>(sc3.x + 20), sy + 10, 14, gui::ACCENT_GREEN);
                }
            } else {
                DrawText("No pending task eligible for sequence simulation.", static_cast<int>(sc3.x + 20), static_cast<int>(sc3.y + 60), 13, gui::TEXT_MUTED);
            }

        } else if (currentTab == 3) {
            // ----------------------------------------------------------------
            // TAB 3: ⚠️ BOTTLENECK & CONFLICT DETECTION
            // ----------------------------------------------------------------
            Rectangle botCard = { mainX, mainY, mainW, mainH };
            gui::DrawCard(botCard);

            DrawText("SYSTEM CONFLICT, PREREQUISITE & DEADLOCK DETECTOR", static_cast<int>(mainX + 24), static_cast<int>(mainY + 20), 16, gui::ACCENT_RED);
            DrawLine(mainX + 20, mainY + 54, mainX + mainW - 20, mainY + 54, gui::PANEL_BORDER);

            if (conflicts.empty()) {
                Rectangle okBox = { mainX + 40, mainY + 80, mainW - 80, 120 };
                gui::DrawCard(okBox, { 14, 30, 24, 255 }, gui::ACCENT_GREEN, 0.06f);
                DrawText("[OK] ZERO ACTIVE CONFLICTS DETECTED", static_cast<int>(okBox.x + 24), static_cast<int>(okBox.y + 24), 16, gui::ACCENT_GREEN);
                DrawText("All task prerequisites are satisfied and schedule deadlines are viable.", static_cast<int>(okBox.x + 24), static_cast<int>(okBox.y + 54), 13, gui::TEXT_PRIMARY);
            } else {
                float cy = mainY + 80.0f;
                for (const auto& c : conflicts) {
                    Rectangle cRec = { mainX + 30, cy, mainW - 60, 95 };
                    bool isCrit = (c.severity == "CRITICAL");
                    gui::DrawCard(cRec, isCrit ? Color{ 35, 18, 20, 255 } : Color{ 35, 30, 16, 255 }, isCrit ? gui::ACCENT_RED : gui::ACCENT_AMBER, 0.05f);

                    std::string header = "[" + c.severity + "] " + c.type;
                    DrawText(header.c_str(), static_cast<int>(cRec.x + 16), static_cast<int>(cRec.y + 14), 13, isCrit ? gui::ACCENT_RED : gui::ACCENT_AMBER);

                    if (c.message.size() > 88) {
                        size_t splitPos = c.message.rfind(' ', 88);
                        if (splitPos == std::string::npos) splitPos = 88;
                        std::string line1 = c.message.substr(0, splitPos);
                        std::string line2 = c.message.substr(splitPos + 1);
                        DrawText(line1.c_str(), static_cast<int>(cRec.x + 16), static_cast<int>(cRec.y + 38), 13, gui::TEXT_PRIMARY);
                        DrawText(line2.c_str(), static_cast<int>(cRec.x + 16), static_cast<int>(cRec.y + 60), 13, gui::TEXT_PRIMARY);
                    } else {
                        DrawText(c.message.c_str(), static_cast<int>(cRec.x + 16), static_cast<int>(cRec.y + 38), 13, gui::TEXT_PRIMARY);
                    }

                    cy += 110.0f;
                }
            }

        } else if (currentTab == 4) {
            // ----------------------------------------------------------------
            // TAB 4: 📜 DECISION AUDIT LOG
            // ----------------------------------------------------------------
            Rectangle histCard = { mainX, mainY, mainW, mainH };
            gui::DrawCard(histCard);

            DrawText("PAST DECISION AUDIT TRAIL", static_cast<int>(mainX + 24), static_cast<int>(mainY + 20), 16, gui::ACCENT_CYAN);
            DrawLine(mainX + 20, mainY + 54, mainX + mainW - 20, mainY + 54, gui::PANEL_BORDER);

            auto history = storage.loadHistory();
            if (history.empty()) {
                DrawText("No decisions recorded yet. Run 'Log Decision' on the Decision HUD!", static_cast<int>(mainX + 40), static_cast<int>(mainY + 80), 14, gui::TEXT_MUTED);
            } else {
                // Table header
                float ty = mainY + 75.0f;
                DrawText("TIMESTAMP", static_cast<int>(mainX + 30), static_cast<int>(ty), 12, gui::TEXT_MUTED);
                DrawText("TASK", static_cast<int>(mainX + 200), static_cast<int>(ty), 12, gui::TEXT_MUTED);
                DrawText("TITLE", static_cast<int>(mainX + 270), static_cast<int>(ty), 12, gui::TEXT_MUTED);
                DrawText("SCORE", static_cast<int>(mainX + 680), static_cast<int>(ty), 12, gui::TEXT_MUTED);
                DrawText("RISK LEVEL", static_cast<int>(mainX + 780), static_cast<int>(ty), 12, gui::TEXT_MUTED);
                DrawLine(mainX + 20, ty + 20, mainX + mainW - 20, ty + 20, gui::PANEL_BORDER);

                ty += 32.0f;
                for (int hi = static_cast<int>(history.size()) - 1; hi >= 0; --hi) {
                    if (ty + 30.0f > mainY + mainH - 20.0f) break;

                    const auto& h = history[hi];
                    DrawText(h.timestamp.c_str(), static_cast<int>(mainX + 30), static_cast<int>(ty), 12, gui::TEXT_PRIMARY);

                    std::string idStr = "#" + std::to_string(h.taskId);
                    DrawText(idStr.c_str(), static_cast<int>(mainX + 200), static_cast<int>(ty), 12, gui::ACCENT_CYAN);

                    std::string titleStr = h.title;
                    if (titleStr.size() > 36) titleStr = titleStr.substr(0, 33) + "...";
                    DrawText(titleStr.c_str(), static_cast<int>(mainX + 270), static_cast<int>(ty), 12, gui::TEXT_PRIMARY);

                    std::ostringstream scStr;
                    scStr << std::fixed << std::setprecision(1) << h.score;
                    DrawText(scStr.str().c_str(), static_cast<int>(mainX + 680), static_cast<int>(ty), 12, gui::ACCENT_GREEN);

                    DrawText(h.risk.c_str(), static_cast<int>(mainX + 780), static_cast<int>(ty), 12, h.risk == "CRITICAL" ? gui::ACCENT_RED : gui::ACCENT_AMBER);

                    ty += 28.0f;
                }
            }
        }

        EndDrawing();

        if (testMode) {
            frameCounter++;
            if (frameCounter >= 15) {
                TakeScreenshot("data/gui_preview.png");
                break;
            }
        }
    }

    storage.save();
    CloseWindow();
}

} // namespace jarvis

// ============================================================================
// MAIN FUNCTION ENTRY POINT
// ============================================================================

int main(int argc, char* argv[]) {
    bool forceCli = false;
    bool testGui = false;
    int testTab = 0;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--cli" || arg == "-c") {
            forceCli = true;
        } else if (arg == "--test-gui") {
            testGui = true;
        } else if (arg == "--tab" && i + 1 < argc) {
            testTab = std::stoi(argv[++i]);
        }
    }

    if (forceCli) {
        jarvis::JarvisApp app;
        app.run();
        return 0;
    }

    // Launch High-Tech Raylib Graphical UI by default
    jarvis::UserState userState(80, 20, 120, 95);
    jarvis::Storage storage("data");
    jarvis::DecisionEngine engine;

    jarvis::JarvisGUI::run(storage, userState, engine, testGui, testTab);
    return 0;
}
