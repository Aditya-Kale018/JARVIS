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
#include <curl/curl.h>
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
#include <set>
#include <sstream>
#include <stdexcept>
#include <unistd.h>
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
// SECTION 7: DEADLINE & EMAIL ALERT SERVICE IMPLEMENTATION
// ============================================================================

namespace {
std::string currentTimestamp() {
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm tmv{};
#if defined(_WIN32)
    localtime_s(&tmv, &t);
#else
    localtime_r(&t, &tmv);
#endif
    char buf[64];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tmv);
    return std::string(buf);
}

std::string formatDateTime(TimePoint tp) {
    std::time_t t = std::chrono::system_clock::to_time_t(tp);
    std::tm tmv{};
#if defined(_WIN32)
    localtime_s(&tmv, &t);
#else
    localtime_r(&t, &tmv);
#endif
    char buf[64];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", &tmv);
    return std::string(buf);
}
} // namespace

std::vector<DeadlineAlert> AlertService::checkDeadlines(const std::vector<Task>& tasks, TimePoint now) {
    std::vector<DeadlineAlert> alerts;
    for (const auto& t : tasks) {
        if (t.status() != TaskStatus::PENDING || !t.deadline().has_value()) {
            continue;
        }

        auto diff = *t.deadline() - now;
        int hours = static_cast<int>(std::chrono::duration_cast<std::chrono::hours>(diff).count());

        DeadlineAlert alert;
        alert.taskId = t.id();
        alert.taskTitle = t.title();
        alert.priority = t.priority();
        alert.hoursLeft = hours;
        alert.deadlineFormatted = formatDateTime(*t.deadline());

        if (hours < 0) {
            alert.urgencyLevel = "OVERDUE";
            alert.isOverdue = true;
        } else if (hours <= 24) {
            alert.urgencyLevel = "CRITICAL (<24h)";
            alert.isOverdue = false;
        } else if (hours <= 72) {
            alert.urgencyLevel = "APPROACHING (<72h)";
            alert.isOverdue = false;
        } else {
            alert.urgencyLevel = "SCHEDULED (>72h)";
            alert.isOverdue = false;
        }
        alerts.push_back(alert);
    }

    std::sort(alerts.begin(), alerts.end(), [](const DeadlineAlert& a, const DeadlineAlert& b) {
        if (a.isOverdue != b.isOverdue) return a.isOverdue > b.isOverdue;
        return a.hoursLeft < b.hoursLeft;
    });

    return alerts;
}

void AlertService::sendDesktopNotification(const std::string& title, const std::string& message) {
#ifdef __APPLE__
    std::string safeTitle = title;
    std::string safeMsg = message;
    for (char& c : safeTitle) { if (c == '"' || c == '\'' || c == '`') c = ' '; }
    for (char& c : safeMsg) { if (c == '"' || c == '\'' || c == '`') c = ' '; }

    std::string script = "osascript -e 'display notification \"" + safeMsg +
                         "\" with title \"J.A.R.V.I.S.\" subtitle \"" + safeTitle +
                         "\" sound name \"Ping\"' >/dev/null 2>&1 &";
    std::system(script.c_str());
#endif
}

void AlertService::logAlert(const AlertLogRecord& record) {
    try {
        std::filesystem::create_directories("data");
        std::ofstream out("data/alerts.log", std::ios::app);
        if (out.is_open()) {
            out << "[" << record.timestamp << "] "
                << "[" << record.alertType << "] "
                << "Task #" << record.taskId << " "
                << "-> " << record.recipient << ": "
                << record.status << " - "
                << record.message << "\n";
        }
    } catch (...) {}
}

std::vector<AlertLogRecord> AlertService::loadAlertLogs() {
    std::vector<AlertLogRecord> records;
    std::ifstream in("data/alerts.log");
    if (!in.is_open()) return records;

    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        AlertLogRecord rec;
        auto close1 = line.find(']');
        if (close1 != std::string::npos && line.front() == '[') {
            rec.timestamp = line.substr(1, close1 - 1);
            auto open2 = line.find('[', close1);
            auto close2 = line.find(']', open2);
            if (open2 != std::string::npos && close2 != std::string::npos) {
                rec.alertType = line.substr(open2 + 1, close2 - open2 - 1);
                auto arrow = line.find("-> ", close2);
                auto colon = line.find(": ", arrow != std::string::npos ? arrow : close2);
                if (arrow != std::string::npos && colon != std::string::npos) {
                    rec.recipient = line.substr(arrow + 3, colon - (arrow + 3));
                    auto dash = line.find(" - ", colon);
                    if (dash != std::string::npos) {
                        rec.status = line.substr(colon + 2, dash - (colon + 2));
                        rec.message = line.substr(dash + 3);
                    } else {
                        rec.status = line.substr(colon + 2);
                    }
                }
            }
        }
        if (rec.timestamp.empty()) {
            rec.timestamp = "Recent";
            rec.message = line;
            rec.status = "LOGGED";
        }
        records.push_back(rec);
    }
    return records;
}

struct UploadStatus {
    size_t bytesRead = 0;
    std::string payload;
};

static size_t payloadSource(char* ptr, size_t size, size_t nmemb, void* userp) {
    UploadStatus* uploadCtx = static_cast<UploadStatus*>(userp);
    size_t room = size * nmemb;
    if (room < 1) return 0;

    if (uploadCtx->bytesRead < uploadCtx->payload.size()) {
        size_t len = uploadCtx->payload.size() - uploadCtx->bytesRead;
        if (len > room) len = room;
        std::memcpy(ptr, uploadCtx->payload.c_str() + uploadCtx->bytesRead, len);
        uploadCtx->bytesRead += len;
        return len;
    }
    return 0;
}

bool AlertService::sendEmailAlert(const EmailConfig& config, const DeadlineAlert& alert, std::string* errorOut) {
    std::string nowStr = currentTimestamp();
    std::string subj = "[JARVIS ALERT] " + alert.urgencyLevel + ": " + alert.taskTitle;
    std::ostringstream emailBody;
    emailBody << "From: jarvis-system@local.ai\r\n"
              << "To: <" << config.recipientEmail << ">\r\n"
              << "Subject: " << subj << "\r\n"
              << "Content-Type: text/plain; charset=utf-8\r\n\r\n"
              << "Hello,\r\n\r\n"
              << "This is an automated priority dispatch from the J.A.R.V.I.S. Decision Engine.\r\n\r\n"
              << "TASK NOTICE:\r\n"
              << "  Task ID   : #" << alert.taskId << "\r\n"
              << "  Title     : " << alert.taskTitle << "\r\n"
              << "  Urgency   : " << alert.urgencyLevel << "\r\n"
              << "  Deadline  : " << alert.deadlineFormatted << " (" << alert.hoursLeft << " hours remaining)\r\n"
              << "  Priority  : " << toString(alert.priority) << "\r\n\r\n"
              << "RECOMMENDED ACTION:\r\n"
              << "  Please review your Executive HUD to re-balance workloads and prevent burnout.\r\n\r\n"
              << "--\r\n"
              << "J.A.R.V.I.S. Cognitive Assistant & Burnout Prevention Engine\r\n";

    sendDesktopNotification("Deadline: " + alert.urgencyLevel,
                            "#" + std::to_string(alert.taskId) + " \"" + alert.taskTitle + "\" (" + std::to_string(alert.hoursLeft) + "h remaining)");

    if (config.simulationMode || config.smtpUser.empty()) {
        AlertLogRecord rec;
        rec.timestamp = nowStr;
        rec.alertType = "EMAIL_ALERT";
        rec.taskId = alert.taskId;
        rec.recipient = config.recipientEmail;
        rec.status = "DELIVERED (SIMULATED)";
        rec.message = alert.urgencyLevel + " notification dispatched for \"" + alert.taskTitle + "\"";
        logAlert(rec);

        if (errorOut) {
            *errorOut = "Email alert simulated & dispatched to " + config.recipientEmail + " + Desktop Notification!";
        }
        return true;
    }

    CURL* curl = curl_easy_init();
    if (!curl) {
        if (errorOut) *errorOut = "Failed to initialize libcurl";
        return false;
    }

    UploadStatus uploadCtx;
    uploadCtx.payload = emailBody.str();
    uploadCtx.bytesRead = 0;

    std::string url = "smtp://" + config.smtpServer + ":" + std::to_string(config.smtpPort);
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    if (!config.smtpUser.empty()) {
        curl_easy_setopt(curl, CURLOPT_USERNAME, config.smtpUser.c_str());
        curl_easy_setopt(curl, CURLOPT_PASSWORD, config.smtpPassword.c_str());
    }
    curl_easy_setopt(curl, CURLOPT_MAIL_FROM, "<jarvis-system@local.ai>");
    struct curl_slist* recipients = nullptr;
    recipients = curl_slist_append(recipients, config.recipientEmail.c_str());
    curl_easy_setopt(curl, CURLOPT_MAIL_RCPT, recipients);
    curl_easy_setopt(curl, CURLOPT_READFUNCTION, payloadSource);
    curl_easy_setopt(curl, CURLOPT_READDATA, &uploadCtx);
    curl_easy_setopt(curl, CURLOPT_UPLOAD, 1L);
    curl_easy_setopt(curl, CURLOPT_USE_SSL, (long)CURLUSESSL_TRY);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);

    CURLcode res = curl_easy_perform(curl);
    curl_slist_free_all(recipients);
    curl_easy_cleanup(curl);

    AlertLogRecord rec;
    rec.timestamp = nowStr;
    rec.alertType = "EMAIL_SMTP";
    rec.taskId = alert.taskId;
    rec.recipient = config.recipientEmail;

    if (res == CURLE_OK) {
        rec.status = "SENT_SMTP_OK";
        rec.message = "Successfully transmitted via " + config.smtpServer;
        logAlert(rec);
        if (errorOut) *errorOut = "Email transmitted successfully to " + config.recipientEmail;
        return true;
    } else {
        rec.status = "SMTP_FAILED";
        rec.message = curl_easy_strerror(res);
        logAlert(rec);
        if (errorOut) *errorOut = std::string("SMTP delivery error: ") + curl_easy_strerror(res);
        return false;
    }
}

int AlertService::broadcastAllAlerts(const EmailConfig& config, const std::vector<DeadlineAlert>& alerts, std::string* statusOut) {
    int sentCount = 0;
    for (const auto& a : alerts) {
        if (a.isOverdue || a.hoursLeft <= 72) {
            std::string err;
            if (sendEmailAlert(config, a, &err)) {
                sentCount++;
            }
        }
    }
    if (statusOut) {
        *statusOut = "Broadcast complete: " + std::to_string(sentCount) + " alerts dispatched to " + config.recipientEmail;
    }
    return sentCount;
}

// ============================================================================
// SECTION 6B: REALTIME TELEMETRY & INDIRECT SENSOR INFERENCE ENGINE
// ============================================================================

SystemTelemetry TelemetryService::sample(int urgentDeadlineCount, int overdueCount, double sessionMinutes) {
    SystemTelemetry t;

    // 1. Hardware Battery State via macOS pmset
#ifdef __APPLE__
    FILE* pipe = popen("pmset -g batt 2>/dev/null", "r");
    if (pipe) {
        char buffer[256];
        std::string result;
        while (fgets(buffer, sizeof(buffer), pipe) != nullptr) {
            result += buffer;
        }
        pclose(pipe);

        if (result.find("Battery Power") != std::string::npos) {
            t.onBattery = true;
            t.batterySource = "Battery Power";
        } else if (result.find("AC Power") != std::string::npos) {
            t.isCharging = true;
            t.batterySource = "AC Adapter";
        }

        size_t pctPos = result.find('%');
        if (pctPos != std::string::npos && pctPos > 0) {
            size_t start = pctPos - 1;
            while (start > 0 && isdigit(result[start - 1])) start--;
            try {
                t.batteryPercent = std::clamp(std::stoi(result.substr(start, pctPos - start)), 1, 100);
            } catch (...) {}
        }

        size_t remPos = result.find("remaining");
        if (remPos != std::string::npos) {
            size_t colonPos = result.rfind(':', remPos);
            if (colonPos != std::string::npos && colonPos >= 2) {
                try {
                    int h = std::stoi(result.substr(colonPos - 2, 2));
                    int m = std::stoi(result.substr(colonPos + 1, 2));
                    t.batteryMinutesLeft = h * 60 + m;
                } catch (...) {}
            }
        }
    }
#endif

    // 2. System CPU Load Average (POSIX getloadavg)
    double load[3] = { 0.0, 0.0, 0.0 };
    if (getloadavg(load, 3) != -1) {
        t.cpuLoad1m = load[0];
    }

    // 3. Circadian Energy Modeling (Time of Day & Session Fatigue)
    std::time_t now = std::time(nullptr);
    std::tm tmv{};
#if defined(_WIN32)
    localtime_s(&tmv, &now);
#else
    localtime_r(&now, &tmv);
#endif
    double hour = tmv.tm_hour + (tmv.tm_min / 60.0);

    double baseEnergy = 80.0;
    if (hour >= 8.0 && hour < 12.0) {
        baseEnergy = 88.0 + (hour - 8.0) * 1.5;
        t.energyBasis = "Circadian Peak (Morning Window)";
    } else if (hour >= 12.0 && hour < 14.0) {
        baseEnergy = 72.0 - (hour - 12.0) * 4.0;
        t.energyBasis = "Circadian Post-Lunch Dip";
    } else if (hour >= 14.0 && hour < 18.0) {
        baseEnergy = 78.0 + (hour - 14.0) * 1.0;
        t.energyBasis = "Circadian Afternoon Focus";
    } else if (hour >= 18.0 && hour < 22.0) {
        baseEnergy = 70.0 - (hour - 18.0) * 3.5;
        t.energyBasis = "Circadian Evening Wind-down";
    } else {
        baseEnergy = 45.0 - (hour < 8.0 ? (8.0 - hour) * 3.0 : (hour - 22.0) * 5.0);
        t.energyBasis = "Circadian Night / Sleep Deprivation";
    }

    // Deduct fatigue from active continuous session
    double sessionFatigue = std::min(25.0, (sessionMinutes / 45.0) * 6.0);
    baseEnergy -= sessionFatigue;

    // Battery anxiety factor if discharging and below 20%
    if (t.onBattery && t.batteryPercent < 20) {
        baseEnergy -= 12.0;
    }
    t.inferredEnergy = std::clamp(static_cast<int>(std::round(baseEnergy)), 10, 100);

    // 4. Indirect Cognitive Stress Modeling
    // Inferred from: Acute deadline pressure + Overdue penalty + CPU system load + Session strain
    double stress = 15.0; // Baseline calm
    stress += overdueCount * 25.0;       // Overdue tasks spike acute stress
    stress += urgentDeadlineCount * 12.0; // Deadlines <24h add pressure

    if (t.cpuLoad1m > 2.0) {
        stress += std::min(22.0, (t.cpuLoad1m - 2.0) * 5.0); // System load stress
    }

    if (t.onBattery && t.batteryPercent <= 20) {
        stress += (20 - t.batteryPercent) * 1.2;
    }

    stress += std::min(20.0, (sessionMinutes / 60.0) * 8.0);
    t.inferredStress = std::clamp(static_cast<int>(std::round(stress)), 5, 95);

    std::ostringstream ss;
    ss << urgentDeadlineCount << " urgent deadlines, " 
       << std::fixed << std::setprecision(1) << t.cpuLoad1m << " CPU load, "
       << static_cast<int>(sessionMinutes) << "m session";
    t.stressBasis = ss.str();

    // 5. Inferred Available Focus Window
    int focus = 90;
    if (t.inferredEnergy > 80 && t.inferredStress < 40) {
        focus = 120;
    } else if (t.inferredEnergy < 50 || t.inferredStress > 65) {
        focus = 45;
    }
    if (t.onBattery && t.batteryMinutesLeft > 0 && t.batteryMinutesLeft < focus) {
        focus = t.batteryMinutesLeft;
    }
    t.inferredFocusWindow = focus;

    return t;
}

// ============================================================================
// SECTION 8: RAYLIB GRAPHICAL USER INTERFACE (JarvisGUI)
// High-Definition Typography, Soft Depth Shadows & Modern SaaS Design
// ============================================================================

namespace gui {

// Modern Professional Light Enterprise SaaS Palette (Linear / Stripe / Tailwind)
const Color CANVAS_BG        = { 248, 250, 252, 255 }; // #F8FAFC Crisp light background
const Color CARD_BG          = { 255, 255, 255, 255 }; // #FFFFFF Pure white card surface
const Color CARD_BORDER      = { 226, 232, 240, 255 }; // #E2E8F0 Subtle clean divider
const Color CARD_BORDER_HIGH = { 203, 213, 225, 255 }; // #CBD5E1 Prominent stroke
const Color SUBPANEL_BG      = { 241, 245, 249, 255 }; // #F1F5F9 Nested container / input
const Color HOVER_TINT       = { 235, 240, 248, 255 }; // Soft hover state
const Color HOVER_ROW        = { 241, 245, 254, 255 }; // Table row hover highlight

// Typography Colors
const Color TEXT_PRIMARY     = { 15, 23, 42, 255 };    // #0F172A Slate 900
const Color TEXT_SECONDARY   = { 71, 85, 105, 255 };   // #475569 Slate 600
const Color TEXT_MUTED       = { 148, 163, 184, 255 }; // #94A3B8 Slate 400
const Color TEXT_WHITE       = { 255, 255, 255, 255 }; // Pure white text for buttons

// Brand Accent Colors
const Color BRAND_INDIGO     = { 79, 70, 229, 255 };   // #4F46E5 Royal Indigo
const Color BRAND_INDIGO_BG  = { 238, 242, 255, 255 }; // #EEF2FF Soft Indigo Tint
const Color BRAND_HOVER      = { 67, 56, 202, 255 };   // #4338CA Deep Indigo Hover

// Semantic Colors
const Color COLOR_GREEN      = { 16, 185, 129, 255 };  // #10B981 Emerald
const Color COLOR_GREEN_BG   = { 236, 253, 245, 255 }; // #ECFDF5 Soft Emerald
const Color COLOR_AMBER      = { 245, 158, 11, 255 };  // #F59E0B Amber
const Color COLOR_AMBER_BG   = { 254, 243, 199, 255 }; // #FEF3C7 Soft Amber
const Color COLOR_RED        = { 239, 68, 68, 255 };   // #EF4444 Crimson
const Color COLOR_RED_BG     = { 254, 226, 226, 255 }; // #FEE2E2 Soft Crimson
const Color COLOR_SKY        = { 14, 165, 233, 255 };  // #0EA5E9 Sky Blue
const Color COLOR_SKY_BG     = { 240, 249, 255, 255 }; // #F0F9FF Soft Sky

// Font Manager for High-Resolution Vector Typography
struct FontManager {
    Font regularSm{};  // Crisp 24px base for small body text (10px - 15px)
    Font regularLg{};  // Crisp 44px base for titles/headers (>15px)
    Font boldSm{};     // Crisp 26px base for small bold text (10px - 15px)
    Font boldLg{};     // Crisp 48px base for headers/KPIs (>15px)
    bool loaded = false;
};

static FontManager gFonts;

void InitFonts() {
    const char* regularCandidates[] = {
        "data/fonts/AppFont-Regular.ttf",
        "/System/Library/Fonts/Supplemental/Arial.ttf",
        "/System/Library/Fonts/Geneva.ttf"
    };

    const char* boldCandidates[] = {
        "data/fonts/AppFont-Bold.ttf",
        "/System/Library/Fonts/Supplemental/Arial Bold.ttf",
        "/System/Library/Fonts/Geneva.ttf"
    };

    std::string regPath;
    for (const char* p : regularCandidates) {
        if (std::filesystem::exists(p)) { regPath = p; break; }
    }

    std::string bldPath;
    for (const char* p : boldCandidates) {
        if (std::filesystem::exists(p)) { bldPath = p; break; }
    }

    if (!regPath.empty()) {
        // Load small font (24px) with Mipmaps and Trilinear filtering for zero blockiness on small text
        gFonts.regularSm = LoadFontEx(regPath.c_str(), 24, nullptr, 250);
        GenTextureMipmaps(&gFonts.regularSm.texture);
        SetTextureFilter(gFonts.regularSm.texture, TEXTURE_FILTER_TRILINEAR);

        // Load large font (44px) with Mipmaps and Trilinear filtering for smooth titles
        gFonts.regularLg = LoadFontEx(regPath.c_str(), 44, nullptr, 250);
        GenTextureMipmaps(&gFonts.regularLg.texture);
        SetTextureFilter(gFonts.regularLg.texture, TEXTURE_FILTER_TRILINEAR);
    } else {
        gFonts.regularSm = GetFontDefault();
        gFonts.regularLg = GetFontDefault();
    }

    if (!bldPath.empty()) {
        // Load small bold font (26px) with Mipmaps & Trilinear
        gFonts.boldSm = LoadFontEx(bldPath.c_str(), 26, nullptr, 250);
        GenTextureMipmaps(&gFonts.boldSm.texture);
        SetTextureFilter(gFonts.boldSm.texture, TEXTURE_FILTER_TRILINEAR);

        // Load large bold font (48px) with Mipmaps & Trilinear
        gFonts.boldLg = LoadFontEx(bldPath.c_str(), 48, nullptr, 250);
        GenTextureMipmaps(&gFonts.boldLg.texture);
        SetTextureFilter(gFonts.boldLg.texture, TEXTURE_FILTER_TRILINEAR);
    } else {
        gFonts.boldSm = gFonts.regularSm;
        gFonts.boldLg = gFonts.regularLg;
    }

    gFonts.loaded = true;
}

void UnloadFonts() {
    if (gFonts.loaded) {
        if (gFonts.regularSm.texture.id != GetFontDefault().texture.id) UnloadFont(gFonts.regularSm);
        if (gFonts.regularLg.texture.id != GetFontDefault().texture.id && gFonts.regularLg.texture.id != gFonts.regularSm.texture.id) UnloadFont(gFonts.regularLg);
        if (gFonts.boldSm.texture.id != GetFontDefault().texture.id && gFonts.boldSm.texture.id != gFonts.regularSm.texture.id) UnloadFont(gFonts.boldSm);
        if (gFonts.boldLg.texture.id != GetFontDefault().texture.id && gFonts.boldLg.texture.id != gFonts.regularLg.texture.id) UnloadFont(gFonts.boldLg);
        gFonts.loaded = false;
    }
}

void DrawTextRegular(const char* text, float x, float y, float fontSize, Color tint, float spacing = 0.4f) {
    if (gFonts.loaded) {
        const Font& f = (fontSize <= 15.0f) ? gFonts.regularSm : gFonts.regularLg;
        DrawTextEx(f, text, { x, y }, fontSize, spacing, tint);
    } else {
        DrawText(text, static_cast<int>(x), static_cast<int>(y), static_cast<int>(fontSize), tint);
    }
}

void DrawTextBold(const char* text, float x, float y, float fontSize, Color tint, float spacing = 0.4f) {
    if (gFonts.loaded) {
        const Font& f = (fontSize <= 15.0f) ? gFonts.boldSm : gFonts.boldLg;
        DrawTextEx(f, text, { x, y }, fontSize, spacing, tint);
    } else {
        DrawText(text, static_cast<int>(x), static_cast<int>(y), static_cast<int>(fontSize), tint);
    }
}

float MeasureTextRegular(const char* text, float fontSize, float spacing = 0.4f) {
    if (gFonts.loaded) {
        const Font& f = (fontSize <= 15.0f) ? gFonts.regularSm : gFonts.regularLg;
        return MeasureTextEx(f, text, fontSize, spacing).x;
    }
    return static_cast<float>(MeasureText(text, static_cast<int>(fontSize)));
}

float MeasureTextBold(const char* text, float fontSize, float spacing = 0.4f) {
    if (gFonts.loaded) {
        const Font& f = (fontSize <= 15.0f) ? gFonts.boldSm : gFonts.boldLg;
        return MeasureTextEx(f, text, fontSize, spacing).x;
    }
    return static_cast<float>(MeasureText(text, static_cast<int>(fontSize)));
}

// Modern Card with Subtle Ambient Drop Shadow (Layered Elevation)
void DrawCard(Rectangle rec, Color bg = CARD_BG, Color border = CARD_BORDER, float roundness = 0.03f, bool shadow = true) {
    if (shadow) {
        // Soft dual-layer ambient shadow for physical floating elevation
        DrawRectangleRounded({ rec.x, rec.y + 3.0f, rec.width, rec.height }, roundness, 8, ColorAlpha({ 15, 23, 42, 255 }, 0.035f));
        DrawRectangleRounded({ rec.x, rec.y + 1.5f, rec.width, rec.height }, roundness, 8, ColorAlpha({ 15, 23, 42, 255 }, 0.045f));
    }
    DrawRectangleRounded(rec, roundness, 8, bg);
    DrawRectangleRoundedLinesEx(rec, roundness, 8, 1.1f, border);
}

bool DrawButton(Rectangle rec, const char* text, bool active, Color normalBg, Color textCol = TEXT_PRIMARY, float fontSize = 13.0f, bool shadow = false) {
    Vector2 mouse = GetMousePosition();
    bool hovered = CheckCollisionPointRec(mouse, rec);
    bool pressed = hovered && IsMouseButtonDown(MOUSE_BUTTON_LEFT);

    Color bg = active ? (hovered ? BRAND_HOVER : BRAND_INDIGO) : (hovered ? HOVER_TINT : normalBg);
    Color fg = active ? TEXT_WHITE : textCol;

    if (shadow && !active) {
        DrawRectangleRounded({ rec.x, rec.y + 2.0f, rec.width, rec.height }, 0.16f, 6, ColorAlpha({ 15, 23, 42, 255 }, 0.04f));
    }

    Rectangle drawRec = pressed ? Rectangle{ rec.x, rec.y + 1.0f, rec.width, rec.height } : rec;
    DrawRectangleRounded(drawRec, 0.16f, 6, bg);
    DrawRectangleRoundedLinesEx(drawRec, 0.16f, 6, 1.0f, active ? BRAND_INDIGO : CARD_BORDER);

    float textW = MeasureTextBold(text, fontSize);
    DrawTextBold(text, drawRec.x + (drawRec.width - textW) / 2.0f, drawRec.y + (drawRec.height - fontSize) / 2.0f - 1.0f, fontSize, fg);
    return hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

void DrawPill(Rectangle rec, const char* text, Color bg, Color fg, float fontSize = 11.0f) {
    DrawRectangleRounded(rec, 0.45f, 6, bg);
    float textW = MeasureTextBold(text, fontSize);
    DrawTextBold(text, rec.x + (rec.width - textW) / 2.0f, rec.y + (rec.height - fontSize) / 2.0f - 1.0f, fontSize, fg);
}

void DrawProgressBar(Rectangle rec, float percent, Color fill, Color bg = SUBPANEL_BG) {
    DrawRectangleRounded(rec, 0.35f, 6, bg);
    DrawRectangleRoundedLinesEx(rec, 0.35f, 6, 1.0f, CARD_BORDER);

    float p = std::clamp(percent, 0.0f, 100.0f);
    if (p > 0.0f) {
        Rectangle fillRec = { rec.x + 2, rec.y + 2, (rec.width - 4) * (p / 100.0f), rec.height - 4 };
        DrawRectangleRounded(fillRec, 0.35f, 6, fill);
    }
}

void DrawSlider(Rectangle rec, int& val, int minVal, int maxVal, const char* label, const char* suffix, Color fillCol) {
    DrawTextBold(label, rec.x, rec.y - 18, 12.0f, TEXT_SECONDARY);

    std::string valStr = std::to_string(val) + suffix;
    float valW = MeasureTextBold(valStr.c_str(), 12.0f);
    DrawTextBold(valStr.c_str(), rec.x + rec.width - valW, rec.y - 18, 12.0f, fillCol);

    Vector2 mouse = GetMousePosition();
    bool hovered = CheckCollisionPointRec(mouse, rec);

    if (hovered && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        float ratio = std::clamp((mouse.x - rec.x) / rec.width, 0.0f, 1.0f);
        val = static_cast<int>(minVal + ratio * (maxVal - minVal));
    }

    float p = (val - minVal) * 100.0f / (maxVal - minVal);
    DrawProgressBar(rec, p, fillCol);

    float knobX = rec.x + (rec.width * (p / 100.0f));
    DrawCircle(static_cast<int>(knobX), static_cast<int>(rec.y + rec.height / 2 + 1), 7.5f, ColorAlpha({ 15, 23, 42, 255 }, 0.15f));
    DrawCircle(static_cast<int>(knobX), static_cast<int>(rec.y + rec.height / 2), 7.0f, CARD_BG);
    DrawCircleLines(static_cast<int>(knobX), static_cast<int>(rec.y + rec.height / 2), 7.0f, CARD_BORDER_HIGH);
    DrawCircle(static_cast<int>(knobX), static_cast<int>(rec.y + rec.height / 2), 4.0f, fillCol);
}

void DrawStatCard(Rectangle rec, const char* title, const char* valueStr, const char* subtitle, Color accentColor, const char* badgeText, Color badgeBg, Color badgeFg) {
    DrawCard(rec, CARD_BG, CARD_BORDER, 0.04f, true);

    // Left vertical accent stripe
    Rectangle stripeRec = { rec.x + 2.0f, rec.y + 14.0f, 4.0f, rec.height - 28.0f };
    DrawRectangleRounded(stripeRec, 0.5f, 4, accentColor);

    DrawTextBold(title, rec.x + 18.0f, rec.y + 14.0f, 11.0f, TEXT_MUTED);

    if (badgeText && std::strlen(badgeText) > 0) {
        float bW = MeasureTextBold(badgeText, 10.0f) + 16.0f;
        Rectangle bRec = { rec.x + rec.width - bW - 14.0f, rec.y + 12.0f, bW, 20.0f };
        DrawPill(bRec, badgeText, badgeBg, badgeFg, 10.0f);
    }

    DrawTextBold(valueStr, rec.x + 18.0f, rec.y + 32.0f, 23.0f, TEXT_PRIMARY);
    DrawTextRegular(subtitle, rec.x + 18.0f, rec.y + 64.0f, 11.5f, accentColor);
}

} // namespace gui

void JarvisGUI::run(Storage& storage, UserState& userState, DecisionEngine& engine, bool testMode, int initialTab) {
    const int screenWidth = 1440;
    const int screenHeight = 900;

    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(screenWidth, screenHeight, "J.A.R.V.I.S. - Enterprise Decision & Alert System");
    SetTargetFPS(60);
    SetExitKey(KEY_NULL);

    // Load High-Resolution Vector Typography
    gui::InitFonts();

    int currentTab = std::clamp(initialTab, 0, 5); // 0: HUD, 1: Tasks, 2: Deadlines & Alerts, 3: Simulator, 4: Bottlenecks, 5: Audit Log
    std::string statusNotice = "System operational. Engine synchronized with real-time state.";
    int frameCounter = 0;

    // Email Configuration State
    EmailConfig emailConfig;
    emailConfig.recipientEmail = "aditya.kale@example.com";
    emailConfig.simulationMode = true; // Safe enterprise simulation mode with desktop notifications

    char emailInput[128] = "aditya.kale@example.com";
    bool emailInputActive = false;

    // New task modal fields
    bool showAddModal = false;
    char titleInput[128] = "Prepare Final Project Demo";
    int newCatIdx = 0; // 0: Academic, 1: Personal, 2: Work, 3: Emergency
    int newPriIdx = 2; // 0: Low, 1: Med, 2: High
    int newDuration = 60;
    int newDeadlineHours = 24;
    int newEnergyIdx = 2; // 0: Low, 1: Med, 2: High
    bool titleInputActive = false;

    // Task table filter
    int taskFilter = 0; // 0: All, 1: Pending, 2: Completed

    // Simulation states
    int simEnergy = 90;
    int simDelayHours = 24;
    int simSelectedTaskId = 1;
    bool simActive = false;
    Recommendation simRec;
    double simBurnoutRisk = 0.0;
    std::string simDescription = "Baseline state";

    // Autonomous Alert Engine State (Self-triggering Background Daemon)
    bool autoAlertEnabled = true;
    double lastAutoScanTime = 0.0;
    const double autoScanInterval = 30.0; // Automatically evaluate deadlines every 30 seconds
    std::set<int> autoAlertedTaskIds;     // Prevent duplicate alert spamming in current session
    std::string autoAlertToast = "";      // In-app animated alert notification banner
    float autoAlertToastTimer = 0.0f;     // Toast expiration countdown
    int autoAlertTotalFired = 0;          // Total automated alerts triggered

    // Realtime Indirect Telemetry Engine (Hardware, OS & Contextual Sensing)
    bool autoTelemetryEnabled = true;     // Automatically infer battery, energy, stress, focus window
    double lastTelemetrySampleTime = 0.0;
    const double telemetryInterval = 3.0; // Sample hardware every 3 seconds
    double sessionStartTime = GetTime();
    SystemTelemetry liveTelemetry = TelemetryService::sample(0, 0, 0.0);

    while (!WindowShouldClose()) {
        // Realtime Hardware & Contextual Telemetry Sampling
        double curTimeSec = GetTime();
        double activeSessionMinutes = (curTimeSec - sessionStartTime) / 60.0;

        auto preAlerts = AlertService::checkDeadlines(storage.tasks(), userState.currentTime());
        int preUrgent = 0, preOverdue = 0;
        for (const auto& a : preAlerts) {
            if (a.isOverdue) preOverdue++;
            else if (a.hoursLeft <= 24) preUrgent++;
        }

        if (autoTelemetryEnabled && (curTimeSec - lastTelemetrySampleTime >= telemetryInterval || frameCounter == 1)) {
            lastTelemetrySampleTime = curTimeSec;
            liveTelemetry = TelemetryService::sample(preUrgent, preOverdue, activeSessionMinutes);

            // Automatically synchronize inferred metrics into UserState
            userState.setBatteryPercent(liveTelemetry.batteryPercent);
            userState.setEnergy(liveTelemetry.inferredEnergy);
            userState.setStress(liveTelemetry.inferredStress);
            userState.setAvailableTime(liveTelemetry.inferredFocusWindow);
        }

        TimePoint now = userState.currentTime();
        Recommendation rec = engine.evaluate(storage.tasks(), userState);
        WorkloadReport workload = engine.analyzeWorkload(storage.tasks(), userState);
        auto conflicts = engine.detectConflicts(storage.tasks(), userState);
        auto deadlineAlerts = AlertService::checkDeadlines(storage.tasks(), now);

        // Biometric burnout calculation
        double burnoutRiskScore = std::clamp((userState.stress() * 0.6) + ((100 - userState.energy()) * 0.4), 0.0, 100.0);
        std::string burnoutRiskLabel = burnoutRiskScore >= 70.0 ? "CRITICAL" : (burnoutRiskScore >= 40.0 ? "ELEVATED" : "LOW");

        // Count urgency
        int overdueCount = 0;
        int criticalCount = 0;
        int approachingCount = 0;
        for (const auto& a : deadlineAlerts) {
            if (a.isOverdue) overdueCount++;
            else if (a.hoursLeft <= 24) criticalCount++;
            else if (a.hoursLeft <= 72) approachingCount++;
        }

        // ====================================================================
        // AUTONOMOUS ALERT ENGINE (SELF-TRIGGERING DEADLINE MONITOR)
        // ====================================================================
        /* curTimeSec already sampled */
        if (autoAlertEnabled && (curTimeSec - lastAutoScanTime >= autoScanInterval || frameCounter == 5)) {
            lastAutoScanTime = curTimeSec;
            for (const auto& alert : deadlineAlerts) {
                // Automatically dispatch notifications for any Critical (<24h) or Overdue task
                if ((alert.isOverdue || alert.hoursLeft <= 24) &&
                    autoAlertedTaskIds.find(alert.taskId) == autoAlertedTaskIds.end()) {
                    
                    autoAlertedTaskIds.insert(alert.taskId);
                    autoAlertTotalFired++;

                    // 1. Dispatch Desktop Notification (macOS banner + Ping sound) & Email
                    std::string err;
                    AlertService::sendEmailAlert(emailConfig, alert, &err);

                    // 2. Log autonomous dispatch
                    std::ofstream logFile("data/alerts.log", std::ios::app);
                    if (logFile.is_open()) {
                        auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
                        std::tm tmv{};
#if defined(_WIN32)
                        localtime_s(&tmv, &now);
#else
                        localtime_r(&now, &tmv);
#endif
                        char buf[64];
                        std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tmv);
                        logFile << "[" << buf << "] [AUTONOMOUS_DAEMON] Task #" << alert.taskId 
                                << " -> " << emailConfig.recipientEmail << ": AUTO-DISPATCHED (" 
                                << alert.urgencyLevel << ") for \"" << alert.taskTitle << "\"\n";
                    }

                    // 3. Trigger In-App Autonomous Alert Banner Toast
                    autoAlertToast = "[AUTO-ALERT] Desktop & Email notification sent for Task #" +
                                     std::to_string(alert.taskId) + " (\"" + alert.taskTitle + "\")";
                    autoAlertToastTimer = 7.0f;
                    statusNotice = autoAlertToast;
                }
            }
        }

        if (autoAlertToastTimer > 0.0f) {
            autoAlertToastTimer -= GetFrameTime();
        }

        // Handle keyboard input for active text fields
        if (emailInputActive) {
            int key = GetCharPressed();
            while (key > 0) {
                size_t len = std::strlen(emailInput);
                if (len < sizeof(emailInput) - 1 && key >= 32 && key <= 126) {
                    emailInput[len] = static_cast<char>(key);
                    emailInput[len + 1] = '\0';
                    emailConfig.recipientEmail = emailInput;
                }
                key = GetCharPressed();
            }
            if (IsKeyPressed(KEY_BACKSPACE)) {
                size_t len = std::strlen(emailInput);
                if (len > 0) {
                    emailInput[len - 1] = '\0';
                    emailConfig.recipientEmail = emailInput;
                }
            }
            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_ESCAPE)) {
                emailInputActive = false;
            }
        }

        if (titleInputActive) {
            int key = GetCharPressed();
            while (key > 0) {
                size_t len = std::strlen(titleInput);
                if (len < sizeof(titleInput) - 1 && key >= 32 && key <= 126) {
                    titleInput[len] = static_cast<char>(key);
                    titleInput[len + 1] = '\0';
                }
                key = GetCharPressed();
            }
            if (IsKeyPressed(KEY_BACKSPACE)) {
                size_t len = std::strlen(titleInput);
                if (len > 0) titleInput[len - 1] = '\0';
            }
            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_ESCAPE)) {
                titleInputActive = false;
            }
        }

        BeginDrawing();
        ClearBackground(gui::CANVAS_BG);

        // ====================================================================
        // TOP NAVIGATION BAR (White Elevated Bar with SaaS Segmented Tabs)
        // ====================================================================
        DrawRectangle(0, 0, screenWidth, 60, gui::CARD_BG);
        // Soft drop shadow beneath navigation bar
        DrawRectangle(0, 60, screenWidth, 3, ColorAlpha({ 15, 23, 42, 255 }, 0.04f));
        DrawLine(0, 60, screenWidth, 60, gui::CARD_BORDER);

        // Brand Logo & Subtitle
        gui::DrawTextBold("J.A.R.V.I.S.", 22, 12, 22.0f, gui::BRAND_INDIGO);
        gui::DrawTextBold("ENTERPRISE DECISION PLATFORM", 22, 38, 9.5f, gui::TEXT_MUTED);

        // Navigation Tabs (6 Segmented Tabs)
        const char* tabNames[] = {
            "Executive HUD",
            "Task Inventory",
            "Deadlines & Alerts",
            "What-If Simulator",
            "Bottlenecks",
            "Audit Trail"
        };

        float navX = 260.0f;
        for (int i = 0; i < 6; ++i) {
            Rectangle tabR = { navX + (i * 148.0f), 14.0f, 140.0f, 32.0f };
            if (gui::DrawButton(tabR, tabNames[i], currentTab == i, gui::CARD_BG, gui::TEXT_SECONDARY, 12.0f)) {
                currentTab = i;
            }
            // Add red alert indicator badge to tab 2 if critical tasks exist
            if (i == 2 && (overdueCount > 0 || criticalCount > 0)) {
                Rectangle badgeR = { tabR.x + tabR.width - 24, tabR.y + 6, 18.0f, 18.0f };
                gui::DrawPill(badgeR, "!", gui::COLOR_RED, gui::TEXT_WHITE, 10.0f);
            }
        }

        // Live status pill on top right with animated pulse
        Rectangle liveRec = { screenWidth - 116.0f, 17.0f, 96.0f, 26.0f };
        gui::DrawPill(liveRec, "ONLINE", gui::COLOR_GREEN_BG, gui::COLOR_GREEN, 11.0f);
        
        float pulse = (std::sin(static_cast<float>(GetTime()) * 3.5f) + 1.0f) * 0.5f;
        DrawCircle(screenWidth - 104, 30, 4.0f + pulse * 2.5f, ColorAlpha(gui::COLOR_GREEN, 0.25f));
        DrawCircle(screenWidth - 104, 30, 4.0f, gui::COLOR_GREEN);

        // ====================================================================
        // DEADLINE ALERT RIBBON (Below Top Navbar)
        // ====================================================================
        Rectangle ribbonRec = { 0, 60.0f, static_cast<float>(screenWidth), 34.0f };
        if (overdueCount > 0 || criticalCount > 0) {
            DrawRectangleRec(ribbonRec, gui::COLOR_RED_BG);
            DrawLine(0, 94, screenWidth, 94, gui::COLOR_RED);

            Rectangle warnPill = { 20.0f, 65.0f, 75.0f, 22.0f };
            gui::DrawPill(warnPill, "URGENT", gui::COLOR_RED, gui::TEXT_WHITE, 10.0f);

            std::string alertText = "Deadline Radar Notice: " + std::to_string(overdueCount + criticalCount) +
                                    " task(s) require immediate action before deadline expiration!";
            gui::DrawTextBold(alertText.c_str(), 105, 69, 12.0f, gui::COLOR_RED);

            // Autonomous Daemon Radar Status
            int nextScanSec = std::max(0, static_cast<int>(autoScanInterval - (curTimeSec - lastAutoScanTime)));
            std::string autoInfo = "[AUTO] Monitor Active (" + std::to_string(nextScanSec) + "s | Sent: " + std::to_string(autoAlertTotalFired) + ")";
            gui::DrawTextBold(autoInfo.c_str(), screenWidth - 520.0f, 69.0f, 11.0f, gui::COLOR_RED);

            Rectangle bcastBtn = { screenWidth - 230.0f, 64.0f, 210.0f, 26.0f };
            if (gui::DrawButton(bcastBtn, "Broadcast Email & Desktop Alerts", false, gui::COLOR_RED, gui::TEXT_WHITE, 11.0f)) {
                std::string res;
                AlertService::broadcastAllAlerts(emailConfig, deadlineAlerts, &res);
                statusNotice = res;
            }
        } else {
            DrawRectangleRec(ribbonRec, gui::COLOR_GREEN_BG);
            DrawLine(0, 94, screenWidth, 94, gui::COLOR_GREEN);

            Rectangle okPill = { 20.0f, 65.0f, 65.0f, 22.0f };
            gui::DrawPill(okPill, "SAFE", gui::COLOR_GREEN, gui::TEXT_WHITE, 10.0f);

            gui::DrawTextBold("Workload stable. No critical task expirations within the next 24 hours.", 95, 69, 12.0f, gui::COLOR_GREEN);

            Rectangle testBtn = { screenWidth - 180.0f, 64.0f, 160.0f, 26.0f };
            if (gui::DrawButton(testBtn, "Send Test Email Alert", false, gui::COLOR_GREEN, gui::TEXT_WHITE, 11.0f)) {
                DeadlineAlert testAlert;
                testAlert.taskId = 999;
                testAlert.taskTitle = "Quarterly System Review";
                testAlert.priority = Priority::HIGH;
                testAlert.hoursLeft = 8;
                testAlert.deadlineFormatted = "Today at 18:00";
                testAlert.urgencyLevel = "TEST NOTIFICATION";
                std::string res;
                AlertService::sendEmailAlert(emailConfig, testAlert, &res);
                statusNotice = res;
            }
        }

        // ====================================================================
        // LEFT SIDEBAR: REALTIME TELEMETRY & INDIRECT CONTEXT SENSORS
        // ====================================================================
        Rectangle sideRec = { 20.0f, 106.0f, 290.0f, 760.0f };
        gui::DrawCard(sideRec, gui::CARD_BG, gui::CARD_BORDER, 0.035f, true);

        gui::DrawTextBold("AUTONOMOUS TELEMETRY", 34, 120, 13.0f, gui::BRAND_INDIGO);
        gui::DrawTextRegular("Indirect real-time hardware & state sensing", 34, 136, 10.5f, gui::TEXT_MUTED);
        DrawLine(34, 150, 290, 150, gui::CARD_BORDER);

        // Sensor Mode Switcher (Auto-Infer vs Manual Override)
        Rectangle modeBtn = { 34.0f, 158.0f, 262.0f, 26.0f };
        std::string modeLabel = autoTelemetryEnabled ? "Telemetry: [AUTO-INFER ON]" : "Telemetry: [MANUAL OVERRIDE]";
        if (gui::DrawButton(modeBtn, modeLabel.c_str(), false, autoTelemetryEnabled ? gui::COLOR_GREEN_BG : gui::SUBPANEL_BG, autoTelemetryEnabled ? gui::COLOR_GREEN : gui::TEXT_SECONDARY, 10.5f)) {
            autoTelemetryEnabled = !autoTelemetryEnabled;
            statusNotice = autoTelemetryEnabled ? "Auto-Infer Enabled: Taking real-time inputs from hardware & context." : "Manual Override Enabled: Sliders unlocked.";
        }

        int curEnergy = userState.energy();
        int curStress = userState.stress();
        int curTime = userState.availableTime();
        int curBattery = userState.batteryPercent();

        // 1. Device Battery (Live macOS Hardware pmset)
        Rectangle s4 = { 36.0f, 214.0f, 250.0f, 8.0f };
        Color batteryColor = curBattery >= 30 ? gui::COLOR_GREEN : gui::COLOR_RED;
        if (!autoTelemetryEnabled) {
            gui::DrawSlider(s4, curBattery, 0, 100, "Hardware Battery", "%", batteryColor);
            userState.setBatteryPercent(curBattery);
        } else {
            gui::DrawProgressBar(s4, static_cast<float>(curBattery), batteryColor);
            gui::DrawTextBold("Hardware Battery", 36, 196, 12.0f, gui::TEXT_PRIMARY);
            std::string battVal = std::to_string(curBattery) + "% (" + liveTelemetry.batterySource + ")";
            gui::DrawTextBold(battVal.c_str(), 165, 196, 10.5f, batteryColor);
            if (liveTelemetry.batteryMinutesLeft > 0) {
                std::string timeRem = std::to_string(liveTelemetry.batteryMinutesLeft / 60) + "h " +
                                      std::to_string(liveTelemetry.batteryMinutesLeft % 60) + "m remaining";
                gui::DrawTextRegular(timeRem.c_str(), 36, 226, 9.5f, gui::TEXT_MUTED);
            }
        }

        // 2. Cognitive Stress (Inferred from deadlines + CPU load + session)
        Rectangle s2 = { 36.0f, 268.0f, 250.0f, 8.0f };
        Color stressColor = curStress <= 35 ? gui::COLOR_GREEN : (curStress <= 65 ? gui::COLOR_AMBER : gui::COLOR_RED);
        if (!autoTelemetryEnabled) {
            gui::DrawSlider(s2, curStress, 0, 100, "Cognitive Stress", "%", stressColor);
            userState.setStress(curStress);
        } else {
            gui::DrawProgressBar(s2, static_cast<float>(curStress), stressColor);
            gui::DrawTextBold("Inferred Stress", 36, 250, 12.0f, gui::TEXT_PRIMARY);
            gui::DrawTextBold((std::to_string(curStress) + "%").c_str(), 250, 250, 11.0f, stressColor);
            std::string sDesc = liveTelemetry.stressBasis;
            if (sDesc.size() > 36) sDesc = sDesc.substr(0, 34) + "...";
            gui::DrawTextRegular(sDesc.c_str(), 36, 280, 9.5f, gui::TEXT_MUTED);
        }

        // 3. Energy Stamina (Circadian rhythm & continuous session fatigue)
        Rectangle s1 = { 36.0f, 322.0f, 250.0f, 8.0f };
        Color energyColor = curEnergy >= 65 ? gui::COLOR_GREEN : (curEnergy >= 35 ? gui::COLOR_AMBER : gui::COLOR_RED);
        if (!autoTelemetryEnabled) {
            gui::DrawSlider(s1, curEnergy, 0, 100, "Energy Stamina", "%", energyColor);
            userState.setEnergy(curEnergy);
        } else {
            gui::DrawProgressBar(s1, static_cast<float>(curEnergy), energyColor);
            gui::DrawTextBold("Inferred Energy", 36, 304, 12.0f, gui::TEXT_PRIMARY);
            gui::DrawTextBold((std::to_string(curEnergy) + "%").c_str(), 250, 304, 11.0f, energyColor);
            gui::DrawTextRegular(liveTelemetry.energyBasis.c_str(), 36, 334, 9.5f, gui::TEXT_MUTED);
        }

        // 4. Focus Window (Ultradian rhythm block constrained by battery / schedule)
        Rectangle s3 = { 36.0f, 376.0f, 250.0f, 8.0f };
        if (!autoTelemetryEnabled) {
            gui::DrawSlider(s3, curTime, 15, 480, "Available Focus Window", " min", gui::BRAND_INDIGO);
            userState.setAvailableTime(curTime);
        } else {
            gui::DrawProgressBar(s3, static_cast<float>(std::clamp(curTime * 100.0f / 240.0f, 0.0f, 100.0f)), gui::BRAND_INDIGO);
            gui::DrawTextBold("Available Focus", 36, 358, 12.0f, gui::TEXT_PRIMARY);
            gui::DrawTextBold((std::to_string(curTime) + " min").c_str(), 230, 358, 11.0f, gui::BRAND_INDIGO);
            std::string fDesc = "Ultradian cycle (session: " + std::to_string(static_cast<int>(activeSessionMinutes)) + "m)";
            gui::DrawTextRegular(fDesc.c_str(), 36, 388, 9.5f, gui::TEXT_MUTED);
        }

        // Telemetry Rescan Action Button
        Rectangle rescanBtn = { 34.0f, 408.0f, 262.0f, 24.0f };
        if (gui::DrawButton(rescanBtn, "Rescan Hardware Sensors Now", false, gui::SUBPANEL_BG, gui::BRAND_INDIGO, 10.5f, true)) {
            liveTelemetry = TelemetryService::sample(overdueCount + criticalCount, overdueCount, activeSessionMinutes);
            userState.setBatteryPercent(liveTelemetry.batteryPercent);
            userState.setEnergy(liveTelemetry.inferredEnergy);
            userState.setStress(liveTelemetry.inferredStress);
            userState.setAvailableTime(liveTelemetry.inferredFocusWindow);
            statusNotice = "Hardware telemetry rescanned: Battery " + std::to_string(liveTelemetry.batteryPercent) +
                           "%, Load " + std::to_string(static_cast<int>(liveTelemetry.cpuLoad1m * 10) / 10.0);
        }

        // Biometric Interventions
        gui::DrawTextBold("BIOMETRIC INTERVENTIONS", 36, 442, 10.5f, gui::TEXT_MUTED);
        Rectangle b1 = { 36.0f, 458.0f, 126.0f, 28.0f };
        if (gui::DrawButton(b1, "+15m Break", false, gui::SUBPANEL_BG, gui::TEXT_PRIMARY, 10.5f, true)) {
            userState.setEnergy(std::min(100, userState.energy() + 15));
            userState.setStress(std::max(0, userState.stress() - 10));
            sessionStartTime += 15.0 * 60.0;
            statusNotice = "Logged 15m break. Stamina replenished (+15%).";
        }

        Rectangle b2 = { 170.0f, 458.0f, 126.0f, 28.0f };
        if (gui::DrawButton(b2, "+Deep Focus", false, gui::SUBPANEL_BG, gui::TEXT_PRIMARY, 10.5f, true)) {
            userState.setEnergy(std::max(10, userState.energy() - 15));
            userState.setStress(std::min(100, userState.stress() + 10));
            statusNotice = "Logged deep focus session (energy depleted, stress elevated).";
        }

        // Burnout Risk Card (Nested inside sidebar with ambient elevation)
        Rectangle burnRec = { 30.0f, 460.0f, 264.0f, 200.0f };
        Color burnBg = burnoutRiskScore >= 70.0 ? gui::COLOR_RED_BG : (burnoutRiskScore >= 40.0 ? gui::COLOR_AMBER_BG : gui::COLOR_GREEN_BG);
        Color burnFg = burnoutRiskScore >= 70.0 ? gui::COLOR_RED : (burnoutRiskScore >= 40.0 ? gui::COLOR_AMBER : gui::COLOR_GREEN);
        gui::DrawCard(burnRec, burnBg, burnFg, 0.04f, true);

        gui::DrawTextBold("BURNOUT PREVENTION MONITOR", 42, 474, 11.0f, burnFg);
        std::ostringstream bss;
        bss << std::fixed << std::setprecision(1) << burnoutRiskScore << "%";
        gui::DrawTextBold(bss.str().c_str(), 42, 492, 26.0f, gui::TEXT_PRIMARY);

        Rectangle burnBadge = { 180.0f, 496.0f, 100.0f, 22.0f };
        gui::DrawPill(burnBadge, burnoutRiskLabel.c_str(), burnFg, gui::TEXT_WHITE, 10.0f);

        Rectangle bProg = { 42.0f, 528.0f, 240.0f, 6.0f };
        gui::DrawProgressBar(bProg, static_cast<float>(burnoutRiskScore), burnFg, gui::CARD_BG);

        gui::DrawTextBold("Advisory Recommendation:", 42, 544, 10.5f, gui::TEXT_MUTED);
        std::string advice = burnoutRiskScore >= 70.0 ? "High strain detected! Schedule a break immediately."
                           : (burnoutRiskScore >= 40.0 ? "Moderate strain. Avoid consecutive high-cognitive tasks."
                           : "Energy optimal. Excellent window for complex tasks.");
        gui::DrawTextRegular(advice.c_str(), 42, 560, 10.5f, gui::TEXT_SECONDARY);

        // ====================================================================
        // MAIN CONTENT AREA (Tabbed)
        // ====================================================================
        float mainX = 324.0f;
        float mainY = 106.0f;
        float mainW = static_cast<float>(screenWidth) - mainX - 20.0f;
        float mainH = 760.0f;

        Vector2 mousePos = GetMousePosition();

        if (currentTab == 0) {
            // ----------------------------------------------------------------
            // TAB 0: EXECUTIVE HUD
            // ----------------------------------------------------------------
            // 4 KPI Stat Cards
            float cardW = (mainW - 36.0f) / 4.0f;
            float statH = 92.0f;

            std::string burnStr = std::to_string(static_cast<int>(burnoutRiskScore)) + "%";
            gui::DrawStatCard({ mainX, mainY, cardW, statH }, "BURNOUT RISK", burnStr.c_str(),
                              burnoutRiskLabel == "LOW" ? "Optimal Zone" : "Take Precautions",
                              burnoutRiskLabel == "LOW" ? gui::COLOR_GREEN : gui::COLOR_RED,
                              burnoutRiskLabel.c_str(),
                              burnoutRiskLabel == "LOW" ? gui::COLOR_GREEN_BG : gui::COLOR_RED_BG,
                              burnoutRiskLabel == "LOW" ? gui::COLOR_GREEN : gui::COLOR_RED);

            std::string pendStr = std::to_string(workload.totalPendingMinutes / 60) + "h " + std::to_string(workload.totalPendingMinutes % 60) + "m";
            std::string availSub = std::to_string(workload.availableMinutes) + "m available";
            gui::DrawStatCard({ mainX + cardW + 12.0f, mainY, cardW, statH }, "ACTIVE WORKLOAD", pendStr.c_str(),
                              availSub.c_str(),
                              gui::BRAND_INDIGO, toString(workload.status).c_str(), gui::BRAND_INDIGO_BG, gui::BRAND_INDIGO);

            std::string urgStr = std::to_string(overdueCount + criticalCount);
            gui::DrawStatCard({ mainX + (cardW + 12.0f) * 2, mainY, cardW, statH }, "URGENT DEADLINES", urgStr.c_str(),
                              criticalCount > 0 ? "Due within 24h" : "No urgent deadlines",
                              criticalCount > 0 ? gui::COLOR_RED : gui::COLOR_GREEN,
                              criticalCount > 0 ? "ACTION REQ" : "SAFE",
                              criticalCount > 0 ? gui::COLOR_RED_BG : gui::COLOR_GREEN_BG,
                              criticalCount > 0 ? gui::COLOR_RED : gui::COLOR_GREEN);

            double topScoreVal = rec.topTask.task ? rec.topTask.score : 0.0;
            std::ostringstream scoreSs;
            scoreSs << std::fixed << std::setprecision(1) << topScoreVal;
            gui::DrawStatCard({ mainX + (cardW + 12.0f) * 3, mainY, cardW, statH }, "DECISION SCORE", scoreSs.str().c_str(),
                              "Evaluated across rules", gui::COLOR_GREEN, "ALIGNED", gui::COLOR_GREEN_BG, gui::COLOR_GREEN);

            // Primary Recommendation Showcase Card with Left Accent Border & Shadows
            Rectangle heroRec = { mainX, mainY + statH + 14.0f, mainW, 312.0f };
            gui::DrawCard(heroRec, gui::CARD_BG, gui::CARD_BORDER, 0.035f, true);

            // Left vertical indigo branding stripe
            Rectangle heroStripe = { heroRec.x + 2.0f, heroRec.y + 12.0f, 4.0f, heroRec.height - 24.0f };
            DrawRectangleRounded(heroStripe, 0.5f, 4, gui::BRAND_INDIGO);

            Rectangle topTag = { mainX + 24.0f, heroRec.y + 16.0f, 155.0f, 20.0f };
            gui::DrawPill(topTag, "RECOMMENDED ACTION", gui::BRAND_INDIGO_BG, gui::BRAND_INDIGO, 10.0f);

            if (rec.hasRecommendation && rec.topTask.task) {
                const Task* t = rec.topTask.task;
                std::string titleStr = "#" + std::to_string(t->id()) + "  " + t->title();
                gui::DrawTextBold(titleStr.c_str(), mainX + 24, heroRec.y + 42, 19.0f, gui::TEXT_PRIMARY);

                // Pills: Category, Priority, Duration, Energy, Deadline
                float pillX = mainX + 24.0f;
                float pillY = heroRec.y + 72.0f;

                Rectangle p1 = { pillX, pillY, 95.0f, 22.0f };
                gui::DrawPill(p1, toString(t->category()).c_str(), gui::SUBPANEL_BG, gui::TEXT_SECONDARY, 10.5f);

                Rectangle p2 = { pillX + 105.0f, pillY, 90.0f, 22.0f };
                Color priColor = t->priority() == Priority::HIGH ? gui::COLOR_RED : (t->priority() == Priority::MEDIUM ? gui::COLOR_AMBER : gui::TEXT_MUTED);
                Color priBg = t->priority() == Priority::HIGH ? gui::COLOR_RED_BG : (t->priority() == Priority::MEDIUM ? gui::COLOR_AMBER_BG : gui::SUBPANEL_BG);
                gui::DrawPill(p2, toString(t->priority()).c_str(), priBg, priColor, 10.5f);

                Rectangle p3 = { pillX + 205.0f, pillY, 80.0f, 22.0f };
                std::string durStr = std::to_string(t->duration()) + " min";
                gui::DrawPill(p3, durStr.c_str(), gui::SUBPANEL_BG, gui::TEXT_SECONDARY, 10.5f);

                Rectangle p4 = { pillX + 295.0f, pillY, 95.0f, 22.0f };
                gui::DrawPill(p4, ("Energy: " + toString(t->energyRequired())).c_str(), gui::BRAND_INDIGO_BG, gui::BRAND_INDIGO, 10.5f);

                if (t->deadline().has_value()) {
                    auto hours = std::chrono::duration_cast<std::chrono::hours>(*t->deadline() - now).count();
                    Rectangle p5 = { pillX + 400.0f, pillY, 130.0f, 22.0f };
                    std::string dlBadge = std::to_string(hours) + "h until deadline";
                    gui::DrawPill(p5, dlBadge.c_str(), hours <= 24 ? gui::COLOR_RED_BG : gui::COLOR_GREEN_BG, hours <= 24 ? gui::COLOR_RED : gui::COLOR_GREEN, 10.5f);
                }

                // Dynamic Score Bar
                gui::DrawTextBold("Engine Alignment Score:", mainX + 24, heroRec.y + 108, 11.5f, gui::TEXT_MUTED);
                std::string scLabel = scoreSs.str() + " / 100";
                gui::DrawTextBold(scLabel.c_str(), mainX + 175, heroRec.y + 108, 12.0f, gui::COLOR_GREEN);

                Rectangle scoreBar = { mainX + 24.0f, heroRec.y + 126.0f, mainW - 48.0f, 8.0f };
                gui::DrawProgressBar(scoreBar, static_cast<float>(topScoreVal), gui::COLOR_GREEN);

                // Multi-Criteria Rule Contributions with Micro-Progress Bars
                float chipX = mainX + 24.0f;
                float chipY = heroRec.y + 144.0f;
                float chipW = (mainW - 72.0f) / 4.0f;

                for (size_t ri = 0; ri < rec.topTask.breakdown.size() && ri < 4; ++ri) {
                    const auto& [ruleName, scoreVal] = rec.topTask.breakdown[ri];
                    Rectangle chipR = { chipX + ri * (chipW + 8.0f), chipY, chipW, 48.0f };
                    gui::DrawCard(chipR, gui::SUBPANEL_BG, gui::CARD_BORDER, 0.04f, false);

                    gui::DrawTextBold(ruleName.c_str(), chipR.x + 10, chipR.y + 6, 10.5f, gui::TEXT_MUTED);
                    std::string sVal = std::to_string(static_cast<int>(scoreVal)) + " pts";
                    gui::DrawTextBold(sVal.c_str(), chipR.x + 10, chipR.y + 22, 13.0f, gui::TEXT_PRIMARY);

                    // Micro progress meter
                    Rectangle microBar = { chipR.x + 10.0f, chipR.y + 39.0f, chipR.width - 20.0f, 3.0f };
                    gui::DrawProgressBar(microBar, static_cast<float>(scoreVal), gui::BRAND_INDIGO, gui::CARD_BG);
                }

                // Explanation Box
                Rectangle expR = { mainX + 24.0f, heroRec.y + 202.0f, mainW - 48.0f, 44.0f };
                gui::DrawCard(expR, gui::SUBPANEL_BG, gui::CARD_BORDER, 0.04f, false);
                gui::DrawTextBold("Reasoning: ", expR.x + 12, expR.y + 8, 11.5f, gui::BRAND_INDIGO);
                gui::DrawTextRegular(rec.reasoning.c_str(), expR.x + 85, expR.y + 8, 11.5f, gui::TEXT_SECONDARY);

                // Action Buttons
                Rectangle actComplete = { mainX + 24.0f, heroRec.y + 258.0f, 220.0f, 36.0f };
                if (gui::DrawButton(actComplete, "Mark Complete & Log", false, gui::BRAND_INDIGO, gui::TEXT_WHITE, 12.0f, true)) {
                    Task* mutTask = storage.findByIdMutable(t->id());
                    if (mutTask) {
                        mutTask->markCompleted();
                        storage.appendHistory({ currentTimestamp(), t->id(), t->title(), topScoreVal, burnoutRiskLabel });
                        storage.save();
                        statusNotice = "Completed Task #" + std::to_string(t->id()) + " and updated audit history.";
                    }
                }

                Rectangle actEmail = { mainX + 254.0f, heroRec.y + 258.0f, 220.0f, 36.0f };
                if (gui::DrawButton(actEmail, "Send Deadline Email Alert", false, gui::SUBPANEL_BG, gui::BRAND_INDIGO, 12.0f, true)) {
                    DeadlineAlert da;
                    da.taskId = t->id();
                    da.taskTitle = t->title();
                    da.priority = t->priority();
                    da.hoursLeft = t->deadline().has_value() ? static_cast<int>(std::chrono::duration_cast<std::chrono::hours>(*t->deadline() - now).count()) : 24;
                    da.deadlineFormatted = t->deadline().has_value() ? formatDateTime(*t->deadline()) : "Upcoming";
                    da.urgencyLevel = da.hoursLeft <= 24 ? "CRITICAL" : "NORMAL";
                    std::string err;
                    AlertService::sendEmailAlert(emailConfig, da, &err);
                    statusNotice = err;
                }
            } else {
                gui::DrawTextBold("All tasks completed! Your schedule is clear. Great work!", mainX + 24, heroRec.y + 60, 16.0f, gui::COLOR_GREEN);
            }

            // Priority Queue Preview Table (Bottom Half)
            Rectangle queueRec = { mainX, heroRec.y + heroRec.height + 14.0f, mainW, mainH - (statH + heroRec.height + 42.0f) };
            gui::DrawCard(queueRec, gui::CARD_BG, gui::CARD_BORDER, 0.035f, true);

            gui::DrawTextBold("UPCOMING PRIORITY QUEUE", mainX + 24, queueRec.y + 16, 12.0f, gui::BRAND_INDIGO);

            // Table Headers
            float qy = queueRec.y + 40.0f;
            gui::DrawTextBold("ID", mainX + 24, qy, 11.0f, gui::TEXT_MUTED);
            gui::DrawTextBold("TITLE", mainX + 64, qy, 11.0f, gui::TEXT_MUTED);
            gui::DrawTextBold("CATEGORY", mainX + 380, qy, 11.0f, gui::TEXT_MUTED);
            gui::DrawTextBold("PRIORITY", mainX + 480, qy, 11.0f, gui::TEXT_MUTED);
            gui::DrawTextBold("DEADLINE", mainX + 570, qy, 11.0f, gui::TEXT_MUTED);
            gui::DrawTextBold("SCORE", mainX + 680, qy, 11.0f, gui::TEXT_MUTED);
            gui::DrawTextBold("ACTION", mainX + 780, qy, 11.0f, gui::TEXT_MUTED);
            DrawLine(mainX + 24, qy + 18, mainX + mainW - 24, qy + 18, gui::CARD_BORDER);

            qy += 24.0f;
            int renderedQueue = 0;
            for (const auto& alt : rec.alternatives) {
                if (!alt.task || alt.task->status() != TaskStatus::PENDING) continue;
                if (qy + 30.0f > queueRec.y + queueRec.height - 10.0f) break;

                Rectangle rowRec = { mainX + 16.0f, qy, mainW - 32.0f, 28.0f };
                bool rowHovered = CheckCollisionPointRec(mousePos, rowRec);
                if (rowHovered) {
                    DrawRectangleRounded(rowRec, 0.15f, 4, gui::HOVER_ROW);
                }

                std::string idStr = "#" + std::to_string(alt.task->id());
                gui::DrawTextBold(idStr.c_str(), mainX + 24, qy + 5, 11.0f, gui::TEXT_MUTED);

                std::string tTitle = alt.task->title();
                if (tTitle.size() > 40) tTitle = tTitle.substr(0, 37) + "...";
                gui::DrawTextBold(tTitle.c_str(), mainX + 64, qy + 5, 12.0f, gui::TEXT_PRIMARY);

                gui::DrawTextRegular(toString(alt.task->category()).c_str(), mainX + 380, qy + 5, 11.5f, gui::TEXT_SECONDARY);

                Rectangle priPill = { mainX + 480, qy + 3, 70.0f, 18.0f };
                Color pfg = alt.task->priority() == Priority::HIGH ? gui::COLOR_RED : (alt.task->priority() == Priority::MEDIUM ? gui::COLOR_AMBER : gui::TEXT_MUTED);
                Color pbg = alt.task->priority() == Priority::HIGH ? gui::COLOR_RED_BG : (alt.task->priority() == Priority::MEDIUM ? gui::COLOR_AMBER_BG : gui::SUBPANEL_BG);
                gui::DrawPill(priPill, toString(alt.task->priority()).c_str(), pbg, pfg, 10.0f);

                std::string dlStr = alt.task->deadline().has_value() ? formatDateTime(*alt.task->deadline()).substr(5, 11) : "None";
                gui::DrawTextRegular(dlStr.c_str(), mainX + 570, qy + 5, 11.5f, gui::TEXT_SECONDARY);

                std::ostringstream sc;
                sc << std::fixed << std::setprecision(1) << alt.score;
                gui::DrawTextBold(sc.str().c_str(), mainX + 680, qy + 5, 12.0f, gui::COLOR_GREEN);

                Rectangle rowDone = { mainX + 780, qy + 2, 80.0f, 22.0f };
                if (gui::DrawButton(rowDone, "Complete", false, gui::SUBPANEL_BG, gui::BRAND_INDIGO, 10.5f)) {
                    Task* mutTask = storage.findByIdMutable(alt.task->id());
                    if (mutTask) {
                        mutTask->markCompleted();
                        storage.appendHistory({ currentTimestamp(), alt.task->id(), alt.task->title(), alt.score, burnoutRiskLabel });
                        storage.save();
                        statusNotice = "Marked Task #" + std::to_string(alt.task->id()) + " complete.";
                    }
                }

                qy += 30.0f;
                renderedQueue++;
            }

            if (renderedQueue == 0) {
                gui::DrawTextRegular("No alternative candidates in queue.", mainX + 24, qy + 10, 12.0f, gui::TEXT_MUTED);
            }

        } else if (currentTab == 1) {
            // ----------------------------------------------------------------
            // TAB 1: TASK INVENTORY & CREATION
            // ----------------------------------------------------------------
            Rectangle invCard = { mainX, mainY, mainW, mainH };
            gui::DrawCard(invCard, gui::CARD_BG, gui::CARD_BORDER, 0.035f, true);

            gui::DrawTextBold("TASK INVENTORY & MANAGEMENT", mainX + 24, mainY + 20, 15.0f, gui::BRAND_INDIGO);

            // Filter Buttons: All, Pending, Completed
            Rectangle fAll = { mainX + 24.0f, mainY + 50.0f, 90.0f, 28.0f };
            if (gui::DrawButton(fAll, "All Tasks", taskFilter == 0, gui::SUBPANEL_BG, gui::TEXT_PRIMARY, 11.0f, true)) taskFilter = 0;

            Rectangle fPen = { mainX + 122.0f, mainY + 50.0f, 90.0f, 28.0f };
            if (gui::DrawButton(fPen, "Pending", taskFilter == 1, gui::SUBPANEL_BG, gui::TEXT_PRIMARY, 11.0f, true)) taskFilter = 1;

            Rectangle fCom = { mainX + 220.0f, mainY + 50.0f, 90.0f, 28.0f };
            if (gui::DrawButton(fCom, "Completed", taskFilter == 2, gui::SUBPANEL_BG, gui::TEXT_PRIMARY, 11.0f, true)) taskFilter = 2;

            // + Add Task Toggle Button
            Rectangle addBtn = { mainX + mainW - 160.0f, mainY + 50.0f, 136.0f, 28.0f };
            if (gui::DrawButton(addBtn, showAddModal ? "Close Drawer" : "+ Create Task", showAddModal, gui::BRAND_INDIGO, gui::TEXT_WHITE, 11.0f, true)) {
                showAddModal = !showAddModal;
            }

            float currentY = mainY + 90.0f;

            // Inline Task Creation Drawer
            if (showAddModal) {
                Rectangle modalR = { mainX + 20.0f, currentY, mainW - 40.0f, 150.0f };
                gui::DrawCard(modalR, gui::SUBPANEL_BG, gui::CARD_BORDER_HIGH, 0.03f, true);

                gui::DrawTextBold("NEW TASK SPECIFICATION", modalR.x + 16, modalR.y + 12, 11.0f, gui::BRAND_INDIGO);

                // Title Input
                gui::DrawTextBold("Title:", modalR.x + 16, modalR.y + 36, 11.0f, gui::TEXT_MUTED);
                Rectangle tBox = { modalR.x + 60.0f, modalR.y + 32.0f, 320.0f, 26.0f };
                DrawRectangleRec(tBox, gui::CARD_BG);
                DrawRectangleLinesEx(tBox, 1.0f, titleInputActive ? gui::BRAND_INDIGO : gui::CARD_BORDER);
                gui::DrawTextRegular(titleInput, tBox.x + 8, tBox.y + 5, 12.0f, gui::TEXT_PRIMARY);

                if (titleInputActive && (static_cast<int>(GetTime() * 2) % 2 == 0)) {
                    float tw = gui::MeasureTextRegular(titleInput, 12.0f);
                    gui::DrawTextRegular("|", tBox.x + 8 + tw, tBox.y + 5, 12.0f, gui::BRAND_INDIGO);
                }

                if (CheckCollisionPointRec(mousePos, tBox) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                    titleInputActive = true;
                    emailInputActive = false;
                }

                // Category Buttons
                gui::DrawTextBold("Category:", modalR.x + 400.0f, modalR.y + 36, 11.0f, gui::TEXT_MUTED);
                const char* catNames[] = { "Academic", "Personal", "Work", "Emergency" };
                for (int ci = 0; ci < 4; ++ci) {
                    Rectangle cb = { modalR.x + 465.0f + (ci * 82.0f), modalR.y + 32.0f, 76.0f, 24.0f };
                    if (gui::DrawButton(cb, catNames[ci], newCatIdx == ci, gui::CARD_BG, gui::TEXT_PRIMARY, 10.5f)) {
                        newCatIdx = ci;
                    }
                }

                // Priority Buttons
                gui::DrawTextBold("Priority:", modalR.x + 16, modalR.y + 74, 11.0f, gui::TEXT_MUTED);
                const char* priNames[] = { "Low", "Medium", "High" };
                for (int pi = 0; pi < 3; ++pi) {
                    Rectangle pb = { modalR.x + 60.0f + (pi * 70.0f), modalR.y + 70.0f, 65.0f, 24.0f };
                    if (gui::DrawButton(pb, priNames[pi], newPriIdx == pi, gui::CARD_BG, gui::TEXT_PRIMARY, 10.5f)) {
                        newPriIdx = pi;
                    }
                }

                // Energy Cost Buttons
                gui::DrawTextBold("Energy:", modalR.x + 300.0f, modalR.y + 74, 11.0f, gui::TEXT_MUTED);
                const char* engNames[] = { "Low", "Med", "High" };
                for (int ei = 0; ei < 3; ++ei) {
                    Rectangle eb = { modalR.x + 350.0f + (ei * 55.0f), modalR.y + 70.0f, 50.0f, 24.0f };
                    if (gui::DrawButton(eb, engNames[ei], newEnergyIdx == ei, gui::CARD_BG, gui::TEXT_PRIMARY, 10.5f)) {
                        newEnergyIdx = ei;
                    }
                }

                // Sliders: Duration & Deadline
                Rectangle durS = { modalR.x + 530.0f, modalR.y + 82.0f, 100.0f, 8.0f };
                gui::DrawSlider(durS, newDuration, 15, 240, "Duration", "m", gui::BRAND_INDIGO);

                Rectangle dlS = { modalR.x + 650.0f, modalR.y + 82.0f, 100.0f, 8.0f };
                gui::DrawSlider(dlS, newDeadlineHours, 2, 168, "Deadline", "h", gui::COLOR_AMBER);

                // Save button
                Rectangle saveBtn = { modalR.x + modalR.width - 130.0f, modalR.y + 70.0f, 110.0f, 32.0f };
                if (gui::DrawButton(saveBtn, "Save Task", false, gui::BRAND_INDIGO, gui::TEXT_WHITE, 12.0f, true)) {
                    TaskCategory cat = static_cast<TaskCategory>(newCatIdx);
                    Priority pri = static_cast<Priority>(newPriIdx);
                    EnergyLevel eng = static_cast<EnergyLevel>(newEnergyIdx);
                    TimePoint dl = now + std::chrono::hours(newDeadlineHours);

                    storage.addTask(Task(storage.nextId(), titleInput, cat, pri, newDuration, dl, eng, true, {}));
                    storage.save();
                    showAddModal = false;
                    statusNotice = "New task \"" + std::string(titleInput) + "\" added with deadline in " + std::to_string(newDeadlineHours) + " hours!";
                }

                currentY += 164.0f;
            }

            // Task Table Header
            gui::DrawTextBold("ID", mainX + 24, currentY, 11.0f, gui::TEXT_MUTED);
            gui::DrawTextBold("TITLE", mainX + 64, currentY, 11.0f, gui::TEXT_MUTED);
            gui::DrawTextBold("CATEGORY", mainX + 340, currentY, 11.0f, gui::TEXT_MUTED);
            gui::DrawTextBold("PRIORITY", mainX + 440, currentY, 11.0f, gui::TEXT_MUTED);
            gui::DrawTextBold("DEADLINE", mainX + 530, currentY, 11.0f, gui::TEXT_MUTED);
            gui::DrawTextBold("STATUS", mainX + 670, currentY, 11.0f, gui::TEXT_MUTED);
            gui::DrawTextBold("ACTIONS", mainX + 780, currentY, 11.0f, gui::TEXT_MUTED);
            DrawLine(mainX + 20, currentY + 18, mainX + mainW - 20, currentY + 18, gui::CARD_BORDER);

            currentY += 26.0f;
            for (const auto& t : storage.tasks()) {
                if (taskFilter == 1 && t.status() != TaskStatus::PENDING) continue;
                if (taskFilter == 2 && t.status() != TaskStatus::COMPLETED) continue;
                if (currentY + 30.0f > mainY + mainH - 20.0f) break;

                Rectangle rowRec = { mainX + 16.0f, currentY, mainW - 32.0f, 28.0f };
                bool rowHovered = CheckCollisionPointRec(mousePos, rowRec);
                if (rowHovered) {
                    DrawRectangleRounded(rowRec, 0.15f, 4, gui::HOVER_ROW);
                }

                std::string idStr = "#" + std::to_string(t.id());
                gui::DrawTextBold(idStr.c_str(), mainX + 24, currentY + 5, 11.0f, gui::TEXT_MUTED);

                std::string titleStr = t.title();
                if (titleStr.size() > 36) titleStr = titleStr.substr(0, 33) + "...";
                gui::DrawTextBold(titleStr.c_str(), mainX + 64, currentY + 5, 12.0f, gui::TEXT_PRIMARY);

                gui::DrawTextRegular(toString(t.category()).c_str(), mainX + 340, currentY + 5, 11.5f, gui::TEXT_SECONDARY);

                Rectangle priPill = { mainX + 440, currentY + 3, 70.0f, 18.0f };
                Color pfg = t.priority() == Priority::HIGH ? gui::COLOR_RED : (t.priority() == Priority::MEDIUM ? gui::COLOR_AMBER : gui::TEXT_MUTED);
                Color pbg = t.priority() == Priority::HIGH ? gui::COLOR_RED_BG : (t.priority() == Priority::MEDIUM ? gui::COLOR_AMBER_BG : gui::SUBPANEL_BG);
                gui::DrawPill(priPill, toString(t.priority()).c_str(), pbg, pfg, 10.0f);

                std::string dlStr = t.deadline().has_value() ? formatDateTime(*t.deadline()).substr(5, 11) : "None";
                gui::DrawTextRegular(dlStr.c_str(), mainX + 530, currentY + 5, 11.5f, gui::TEXT_SECONDARY);

                Rectangle stPill = { mainX + 670, currentY + 3, 85.0f, 18.0f };
                bool isDone = t.status() == TaskStatus::COMPLETED;
                gui::DrawPill(stPill, toString(t.status()).c_str(), isDone ? gui::COLOR_GREEN_BG : gui::SUBPANEL_BG, isDone ? gui::COLOR_GREEN : gui::TEXT_SECONDARY, 10.0f);

                if (!isDone) {
                    Rectangle bDone = { mainX + 780, currentY + 2, 56.0f, 22.0f };
                    if (gui::DrawButton(bDone, "Done", false, gui::SUBPANEL_BG, gui::COLOR_GREEN, 10.5f)) {
                        Task* mutTask = storage.findByIdMutable(t.id());
                        if (mutTask) {
                            mutTask->markCompleted();
                            storage.save();
                            statusNotice = "Completed Task #" + std::to_string(t.id());
                        }
                    }
                }

                Rectangle bAlert = { mainX + 842, currentY + 2, 50.0f, 22.0f };
                if (gui::DrawButton(bAlert, "Alert", false, gui::SUBPANEL_BG, gui::BRAND_INDIGO, 10.5f)) {
                    DeadlineAlert da;
                    da.taskId = t.id();
                    da.taskTitle = t.title();
                    da.priority = t.priority();
                    da.hoursLeft = t.deadline().has_value() ? static_cast<int>(std::chrono::duration_cast<std::chrono::hours>(*t.deadline() - now).count()) : 24;
                    da.deadlineFormatted = t.deadline().has_value() ? formatDateTime(*t.deadline()) : "Upcoming";
                    da.urgencyLevel = da.hoursLeft <= 24 ? "CRITICAL" : "APPROACHING";
                    std::string res;
                    AlertService::sendEmailAlert(emailConfig, da, &res);
                    statusNotice = res;
                }

                currentY += 30.0f;
            }

        } else if (currentTab == 2) {
            // ----------------------------------------------------------------
            // TAB 2: DEADLINES & EMAIL ALERTS SYSTEM
            // ----------------------------------------------------------------
            Rectangle alertCard = { mainX, mainY, mainW, mainH };
            gui::DrawCard(alertCard, gui::CARD_BG, gui::CARD_BORDER, 0.035f, true);

            gui::DrawTextBold("DEADLINES RADAR & AUTOMATED EMAIL DISPATCH", mainX + 24, mainY + 18, 15.0f, gui::BRAND_INDIGO);

            // 4 Urgency Counter Stat Cards
            float cW = (mainW - 36.0f) / 4.0f;
            float cH = 82.0f;
            float topY = mainY + 46.0f;

            gui::DrawStatCard({ mainX + 18.0f, topY, cW, cH }, "OVERDUE", std::to_string(overdueCount).c_str(),
                              overdueCount > 0 ? "Requires Immediate Action" : "None Overdue",
                              overdueCount > 0 ? gui::COLOR_RED : gui::COLOR_GREEN, "EXPIRED",
                              overdueCount > 0 ? gui::COLOR_RED_BG : gui::COLOR_GREEN_BG,
                              overdueCount > 0 ? gui::COLOR_RED : gui::COLOR_GREEN);

            gui::DrawStatCard({ mainX + 18.0f + (cW + 6.0f), topY, cW, cH }, "CRITICAL (<24H)", std::to_string(criticalCount).c_str(),
                              criticalCount > 0 ? "High Burnout Risk" : "Clear Schedule",
                              criticalCount > 0 ? gui::COLOR_AMBER : gui::COLOR_GREEN, "< 24H",
                              criticalCount > 0 ? gui::COLOR_AMBER_BG : gui::COLOR_GREEN_BG,
                              criticalCount > 0 ? gui::COLOR_AMBER : gui::COLOR_GREEN);

            gui::DrawStatCard({ mainX + 18.0f + (cW + 6.0f) * 2, topY, cW, cH }, "APPROACHING (<72H)", std::to_string(approachingCount).c_str(),
                              "Upcoming milestones", gui::COLOR_SKY, "< 72H", gui::COLOR_SKY_BG, gui::COLOR_SKY);

            int totalMonitored = static_cast<int>(deadlineAlerts.size());
            gui::DrawStatCard({ mainX + 18.0f + (cW + 6.0f) * 3, topY, cW, cH }, "MONITORED TASKS", std::to_string(totalMonitored).c_str(),
                              "Pending with deadlines", gui::BRAND_INDIGO, "ACTIVE", gui::BRAND_INDIGO_BG, gui::BRAND_INDIGO);

            // Email Configuration & Dispatch Control Box
            Rectangle configBox = { mainX + 18.0f, topY + cH + 12.0f, mainW - 36.0f, 90.0f };
            gui::DrawCard(configBox, gui::SUBPANEL_BG, gui::CARD_BORDER_HIGH, 0.03f, false);

            gui::DrawTextBold("NOTIFICATION DISPATCH CONFIGURATION", configBox.x + 16, configBox.y + 12, 11.0f, gui::BRAND_INDIGO);

            // Recipient Email Input Box
            gui::DrawTextBold("Recipient Email:", configBox.x + 16, configBox.y + 36, 11.0f, gui::TEXT_MUTED);
            Rectangle emailRec = { configBox.x + 115.0f, configBox.y + 32.0f, 260.0f, 26.0f };
            DrawRectangleRec(emailRec, gui::CARD_BG);
            DrawRectangleLinesEx(emailRec, 1.0f, emailInputActive ? gui::BRAND_INDIGO : gui::CARD_BORDER);
            gui::DrawTextRegular(emailInput, emailRec.x + 8, emailRec.y + 5, 12.0f, gui::TEXT_PRIMARY);

            if (emailInputActive && (static_cast<int>(GetTime() * 2) % 2 == 0)) {
                float tw = gui::MeasureTextRegular(emailInput, 12.0f);
                gui::DrawTextRegular("|", emailRec.x + 8 + tw, emailRec.y + 5, 12.0f, gui::BRAND_INDIGO);
            }

            if (CheckCollisionPointRec(mousePos, emailRec) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                emailInputActive = true;
                titleInputActive = false;
            }

            // Mode Pill Toggle
            Rectangle modePill = { configBox.x + 390.0f, configBox.y + 32.0f, 180.0f, 26.0f };
            if (gui::DrawButton(modePill, emailConfig.simulationMode ? "Mode: SIMULATED + PING" : "Mode: LIVE SMTP", false, gui::CARD_BG, gui::TEXT_SECONDARY, 10.5f)) {
                emailConfig.simulationMode = !emailConfig.simulationMode;
                statusNotice = emailConfig.simulationMode ? "Switched to Safe Simulation + Desktop Notification mode." : "Switched to Live SMTP delivery mode.";
            }

            // Buttons: Broadcast All & Send Test
            Rectangle bcastBtn = { configBox.x + configBox.width - 290.0f, configBox.y + 28.0f, 170.0f, 34.0f };
            if (gui::DrawButton(bcastBtn, "Broadcast All Deadlines", false, gui::BRAND_INDIGO, gui::TEXT_WHITE, 11.0f, true)) {
                std::string res;
                AlertService::broadcastAllAlerts(emailConfig, deadlineAlerts, &res);
                statusNotice = res;
            }

            Rectangle testEmailBtn = { configBox.x + configBox.width - 110.0f, configBox.y + 28.0f, 95.0f, 34.0f };
            if (gui::DrawButton(testEmailBtn, "Send Test", false, gui::CARD_BG, gui::BRAND_INDIGO, 11.0f, true)) {
                DeadlineAlert testAlert;
                testAlert.taskId = 101;
                testAlert.taskTitle = "Project Sprint Review";
                testAlert.priority = Priority::HIGH;
                testAlert.hoursLeft = 12;
                testAlert.deadlineFormatted = "Tomorrow 10:00 AM";
                testAlert.urgencyLevel = "CRITICAL (<24h)";
                std::string res;
                AlertService::sendEmailAlert(emailConfig, testAlert, &res);
                statusNotice = res;
            }

            gui::DrawTextRegular("Tip: Click email box to edit recipient. Dispatches trigger native macOS desktop notification & persist to data/alerts.log.", configBox.x + 16, configBox.y + 68, 10.0f, gui::TEXT_MUTED);

            // Upcoming Deadlines Table
            float tableY = configBox.y + configBox.height + 14.0f;
            gui::DrawTextBold("UPCOMING DEADLINES RADAR", mainX + 24, tableY, 12.0f, gui::BRAND_INDIGO);

            tableY += 22.0f;
            gui::DrawTextBold("ID", mainX + 24, tableY, 11.0f, gui::TEXT_MUTED);
            gui::DrawTextBold("TASK TITLE", mainX + 64, tableY, 11.0f, gui::TEXT_MUTED);
            gui::DrawTextBold("PRIORITY", mainX + 370, tableY, 11.0f, gui::TEXT_MUTED);
            gui::DrawTextBold("COUNTDOWN", mainX + 460, tableY, 11.0f, gui::TEXT_MUTED);
            gui::DrawTextBold("DEADLINE DATE", mainX + 580, tableY, 11.0f, gui::TEXT_MUTED);
            gui::DrawTextBold("DISPATCH EMAIL", mainX + 750, tableY, 11.0f, gui::TEXT_MUTED);
            DrawLine(mainX + 20, tableY + 16, mainX + mainW - 20, tableY + 16, gui::CARD_BORDER);

            tableY += 22.0f;
            int renderedAlerts = 0;
            for (const auto& a : deadlineAlerts) {
                if (tableY + 28.0f > mainY + mainH - 120.0f) break;

                Rectangle rowRec = { mainX + 16.0f, tableY, mainW - 32.0f, 26.0f };
                bool rowHovered = CheckCollisionPointRec(mousePos, rowRec);
                if (rowHovered) {
                    DrawRectangleRounded(rowRec, 0.15f, 4, gui::HOVER_ROW);
                }

                // If urgent or overdue, add a subtle colored left indicator
                if (a.isOverdue || a.hoursLeft <= 24) {
                    DrawRectangle(static_cast<int>(rowRec.x + 2), static_cast<int>(rowRec.y + 3), 3, static_cast<int>(rowRec.height - 6), gui::COLOR_RED);
                }

                std::string idStr = "#" + std::to_string(a.taskId);
                gui::DrawTextBold(idStr.c_str(), mainX + 24, tableY + 4, 11.0f, gui::TEXT_MUTED);

                std::string titleStr = a.taskTitle;
                if (titleStr.size() > 36) titleStr = titleStr.substr(0, 33) + "...";
                gui::DrawTextBold(titleStr.c_str(), mainX + 64, tableY + 4, 12.0f, gui::TEXT_PRIMARY);

                Rectangle pPill = { mainX + 370, tableY + 2, 70.0f, 18.0f };
                Color pfg = a.priority == Priority::HIGH ? gui::COLOR_RED : (a.priority == Priority::MEDIUM ? gui::COLOR_AMBER : gui::TEXT_MUTED);
                Color pbg = a.priority == Priority::HIGH ? gui::COLOR_RED_BG : (a.priority == Priority::MEDIUM ? gui::COLOR_AMBER_BG : gui::SUBPANEL_BG);
                gui::DrawPill(pPill, toString(a.priority).c_str(), pbg, pfg, 10.0f);

                Rectangle cdPill = { mainX + 460, tableY + 2, 105.0f, 18.0f };
                Color cdfg = a.isOverdue ? gui::COLOR_RED : (a.hoursLeft <= 24 ? gui::COLOR_RED : (a.hoursLeft <= 72 ? gui::COLOR_AMBER : gui::TEXT_SECONDARY));
                Color cdbg = a.isOverdue ? gui::COLOR_RED_BG : (a.hoursLeft <= 24 ? gui::COLOR_RED_BG : (a.hoursLeft <= 72 ? gui::COLOR_AMBER_BG : gui::SUBPANEL_BG));
                std::string cdText = a.isOverdue ? "OVERDUE" : (std::to_string(a.hoursLeft) + "h remaining");
                gui::DrawPill(cdPill, cdText.c_str(), cdbg, cdfg, 10.0f);

                gui::DrawTextRegular(a.deadlineFormatted.c_str(), mainX + 580, tableY + 4, 11.5f, gui::TEXT_SECONDARY);

                Rectangle rowSend = { mainX + 750, tableY + 1, 130.0f, 22.0f };
                if (gui::DrawButton(rowSend, "Send Alert Email", false, gui::SUBPANEL_BG, gui::BRAND_INDIGO, 10.5f)) {
                    std::string res;
                    AlertService::sendEmailAlert(emailConfig, a, &res);
                    statusNotice = res;
                }

                tableY += 28.0f;
                renderedAlerts++;
            }

            if (renderedAlerts == 0) {
                gui::DrawTextRegular("No pending tasks have upcoming deadlines.", mainX + 24, tableY + 8, 12.0f, gui::TEXT_MUTED);
                tableY += 28.0f;
            }

            // Recent Alerts Audit Log Box (Bottom)
            Rectangle logRec = { mainX + 18.0f, tableY + 12.0f, mainW - 36.0f, mainY + mainH - (tableY + 20.0f) };
            if (logRec.height > 60.0f) {
                gui::DrawCard(logRec, gui::SUBPANEL_BG, gui::CARD_BORDER, 0.03f, false);
                gui::DrawTextBold("RECENT DISPATCH AUDIT LOG (data/alerts.log)", logRec.x + 14, logRec.y + 10, 10.5f, gui::BRAND_INDIGO);

                auto alertLogs = AlertService::loadAlertLogs();
                float ly = logRec.y + 28.0f;
                for (int li = static_cast<int>(alertLogs.size()) - 1; li >= 0 && li >= static_cast<int>(alertLogs.size()) - 3; --li) {
                    if (ly + 18.0f > logRec.y + logRec.height) break;
                    const auto& al = alertLogs[li];
                    std::string logLine = "[" + al.timestamp + "] " + al.status + " -> " + al.recipient + " (" + al.message + ")";
                    if (logLine.size() > 90) logLine = logLine.substr(0, 87) + "...";
                    gui::DrawTextRegular(logLine.c_str(), logRec.x + 14, ly, 10.5f, gui::TEXT_SECONDARY);
                    ly += 16.0f;
                }
            }

        } else if (currentTab == 3) {
            // ----------------------------------------------------------------
            // TAB 3: WHAT-IF SCENARIO SIMULATOR
            // ----------------------------------------------------------------
            Rectangle simCard = { mainX, mainY, mainW, mainH };
            gui::DrawCard(simCard, gui::CARD_BG, gui::CARD_BORDER, 0.035f, true);

            gui::DrawTextBold("WHAT-IF SCENARIO SIMULATOR", mainX + 24, mainY + 20, 15.0f, gui::BRAND_INDIGO);
            gui::DrawTextRegular("Test hypothetical biometric and scheduling adjustments before applying them to real tasks.", mainX + 24, mainY + 40, 11.5f, gui::TEXT_MUTED);

            // Simulation Controls Panel
            Rectangle ctrlRec = { mainX + 20.0f, mainY + 68.0f, mainW - 40.0f, 130.0f };
            gui::DrawCard(ctrlRec, gui::SUBPANEL_BG, gui::CARD_BORDER_HIGH, 0.03f, false);

            gui::DrawTextBold("SIMULATION PARAMETERS", ctrlRec.x + 16, ctrlRec.y + 12, 11.0f, gui::BRAND_INDIGO);

            Rectangle sEnergy = { ctrlRec.x + 20.0f, ctrlRec.y + 44.0f, 260.0f, 8.0f };
            gui::DrawSlider(sEnergy, simEnergy, 10, 100, "Simulated Stamina Level", "%", gui::BRAND_INDIGO);

            Rectangle sDelay = { ctrlRec.x + 320.0f, ctrlRec.y + 44.0f, 260.0f, 8.0f };
            gui::DrawSlider(sDelay, simDelayHours, 1, 72, "Hypothetical Deadline Delay", " hours", gui::COLOR_AMBER);

            // Task Selector
            gui::DrawTextBold("Target Task to Delay:", ctrlRec.x + 620.0f, ctrlRec.y + 26, 11.0f, gui::TEXT_MUTED);
            std::string selStr = "Task #" + std::to_string(simSelectedTaskId);
            Rectangle tSelBtn = { ctrlRec.x + 620.0f, ctrlRec.y + 44.0f, 120.0f, 26.0f };
            if (gui::DrawButton(tSelBtn, selStr.c_str(), false, gui::CARD_BG, gui::BRAND_INDIGO, 11.0f)) {
                simSelectedTaskId++;
                if (simSelectedTaskId > 4) simSelectedTaskId = 1;
            }

            // Action Buttons
            Rectangle btnDelay = { ctrlRec.x + 20.0f, ctrlRec.y + 82.0f, 200.0f, 32.0f };
            if (gui::DrawButton(btnDelay, "Simulate Deadline Delay", false, gui::CARD_BG, gui::BRAND_INDIGO, 11.0f, true)) {
                auto outcome = engine.simulateDelayTask(storage.tasks(), userState, simSelectedTaskId, simDelayHours);
                simRec = outcome.recommendation;
                simBurnoutRisk = burnoutRiskScore;
                simDescription = "Pushed Task #" + std::to_string(simSelectedTaskId) + " deadline by +" + std::to_string(simDelayHours) + " hours";
                simActive = true;
                statusNotice = "Simulation executed: " + simDescription;
            }

            Rectangle btnDone = { ctrlRec.x + 230.0f, ctrlRec.y + 82.0f, 220.0f, 32.0f };
            if (gui::DrawButton(btnDone, "Simulate Completing Top Task", false, gui::CARD_BG, gui::COLOR_GREEN, 11.0f, true)) {
                if (rec.topTask.task) {
                    auto outcome = engine.simulateCompleteFirst(storage.tasks(), userState, rec.topTask.task->id());
                    simRec = outcome.recommendation;
                    simBurnoutRisk = burnoutRiskScore;
                    simDescription = "Completed Top Task #" + std::to_string(rec.topTask.task->id()) + " (\"" + rec.topTask.task->title() + "\")";
                    simActive = true;
                    statusNotice = "Simulation executed: " + simDescription;
                }
            }

            Rectangle btnReset = { ctrlRec.x + 460.0f, ctrlRec.y + 82.0f, 150.0f, 32.0f };
            if (gui::DrawButton(btnReset, "Reset Baseline", false, gui::CARD_BG, gui::TEXT_MUTED, 11.0f)) {
                simActive = false;
                statusNotice = "Simulation reset to live baseline.";
            }

            // Side-by-Side Comparison
            float compY = ctrlRec.y + ctrlRec.height + 18.0f;
            float compW = (mainW - 50.0f) / 2.0f;
            float compH = mainH - (ctrlRec.height + 120.0f);

            // Left Card: Live Baseline
            Rectangle leftR = { mainX + 20.0f, compY, compW, compH };
            gui::DrawCard(leftR, gui::CARD_BG, gui::CARD_BORDER, 0.035f, true);

            gui::DrawTextBold("LIVE ENGINE BASELINE", leftR.x + 18, leftR.y + 16, 12.0f, gui::BRAND_INDIGO);
            gui::DrawTextRegular("Current production schedule state", leftR.x + 18, leftR.y + 32, 10.5f, gui::TEXT_MUTED);
            DrawLine(leftR.x + 18, leftR.y + 48, leftR.x + leftR.width - 18, leftR.y + 48, gui::CARD_BORDER);

            if (rec.topTask.task) {
                gui::DrawTextBold("Recommended Action:", leftR.x + 18, leftR.y + 60, 11.0f, gui::TEXT_MUTED);
                std::string tTitle = "#" + std::to_string(rec.topTask.task->id()) + " " + rec.topTask.task->title();
                gui::DrawTextBold(tTitle.c_str(), leftR.x + 18, leftR.y + 78, 13.0f, gui::TEXT_PRIMARY);

                std::ostringstream sc;
                sc << std::fixed << std::setprecision(1) << rec.topTask.score;
                gui::DrawTextBold(("Alignment Score: " + sc.str() + " / 100").c_str(), leftR.x + 18, leftR.y + 110, 12.0f, gui::COLOR_GREEN);

                std::ostringstream bRisk;
                bRisk << std::fixed << std::setprecision(1) << burnoutRiskScore << "% (" << burnoutRiskLabel << ")";
                gui::DrawTextBold(("Burnout Risk: " + bRisk.str()).c_str(), leftR.x + 18, leftR.y + 130, 12.0f, gui::COLOR_AMBER);
            }

            // Right Card: Simulated Scenario
            Rectangle rightR = { mainX + 30.0f + compW, compY, compW, compH };
            gui::DrawCard(rightR, simActive ? gui::BRAND_INDIGO_BG : gui::CARD_BG, simActive ? gui::BRAND_INDIGO : gui::CARD_BORDER, 0.035f, true);

            gui::DrawTextBold("SIMULATED OUTCOME", rightR.x + 18, rightR.y + 16, 12.0f, gui::BRAND_INDIGO);
            gui::DrawTextRegular(simActive ? simDescription.c_str() : "No simulation active (run scenario above)", rightR.x + 18, rightR.y + 32, 10.5f, gui::TEXT_MUTED);
            DrawLine(rightR.x + 18, rightR.y + 48, rightR.x + rightR.width - 18, rightR.y + 48, gui::CARD_BORDER);

            if (simActive && simRec.topTask.task) {
                gui::DrawTextBold("Projected Next Action:", rightR.x + 18, rightR.y + 60, 11.0f, gui::TEXT_MUTED);
                std::string stTitle = "#" + std::to_string(simRec.topTask.task->id()) + " " + simRec.topTask.task->title();
                gui::DrawTextBold(stTitle.c_str(), rightR.x + 18, rightR.y + 78, 13.0f, gui::TEXT_PRIMARY);

                std::ostringstream sc;
                sc << std::fixed << std::setprecision(1) << simRec.topTask.score;
                gui::DrawTextBold(("Projected Score: " + sc.str() + " / 100").c_str(), rightR.x + 18, rightR.y + 110, 12.0f, gui::COLOR_GREEN);

                std::ostringstream bRisk;
                bRisk << std::fixed << std::setprecision(1) << simBurnoutRisk << "%";
                gui::DrawTextBold(("Projected Burnout Risk: " + bRisk.str()).c_str(), rightR.x + 18, rightR.y + 130, 12.0f, gui::COLOR_AMBER);

                // Delta insight pill
                double scoreDelta = simRec.topTask.score - (rec.topTask.task ? rec.topTask.score : 0.0);
                std::ostringstream deltaSs;
                deltaSs << (scoreDelta >= 0 ? "+" : "") << std::fixed << std::setprecision(1) << scoreDelta << " Score Delta";
                Rectangle dPill = { rightR.x + 18.0f, rightR.y + 170.0f, 150.0f, 24.0f };
                gui::DrawPill(dPill, deltaSs.str().c_str(), scoreDelta >= 0 ? gui::COLOR_GREEN_BG : gui::COLOR_RED_BG, scoreDelta >= 0 ? gui::COLOR_GREEN : gui::COLOR_RED, 11.0f);
            } else if (!simActive) {
                gui::DrawTextRegular("Adjust sliders above and click 'Simulate' to test outcomes.", rightR.x + 18, rightR.y + 80, 12.0f, gui::TEXT_MUTED);
            }

        } else if (currentTab == 4) {
            // ----------------------------------------------------------------
            // TAB 4: BOTTLENECKS & CAPACITY
            // ----------------------------------------------------------------
            Rectangle botCard = { mainX, mainY, mainW, mainH };
            gui::DrawCard(botCard, gui::CARD_BG, gui::CARD_BORDER, 0.035f, true);

            gui::DrawTextBold("BOTTLENECK RADAR & WORKLOAD CAPACITY", mainX + 24, mainY + 20, 15.0f, gui::BRAND_INDIGO);

            // Workload Capacity Analysis Box
            Rectangle capR = { mainX + 20.0f, mainY + 54.0f, mainW - 40.0f, 120.0f };
            gui::DrawCard(capR, gui::SUBPANEL_BG, gui::CARD_BORDER, 0.03f, false);

            gui::DrawTextBold("SCHEDULE WORKLOAD CAPACITY", capR.x + 18, capR.y + 14, 11.0f, gui::BRAND_INDIGO);

            std::string capInfo = "Required pending time: " + std::to_string(workload.totalPendingMinutes) + " mins  |  Available focus window: " +
                                  std::to_string(userState.availableTime()) + " mins";
            gui::DrawTextBold(capInfo.c_str(), capR.x + 18, capR.y + 36, 12.0f, gui::TEXT_PRIMARY);

            float capPct = (userState.availableTime() > 0) ? (workload.totalPendingMinutes * 100.0f / userState.availableTime()) : 100.0f;
            Rectangle capProg = { capR.x + 18.0f, capR.y + 60.0f, capR.width - 36.0f, 8.0f };
            gui::DrawProgressBar(capProg, capPct, capPct <= 100.0f ? gui::COLOR_GREEN : gui::COLOR_RED);

            std::string capAssessment = capPct <= 100.0f ? "Viable: All pending tasks fit within your declared available focus time."
                                                         : "Capacity Deficit: Total pending workload exceeds available focus window! Prioritize or reschedule.";
            gui::DrawTextBold(capAssessment.c_str(), capR.x + 18, capR.y + 82, 11.5f, capPct <= 100.0f ? gui::COLOR_GREEN : gui::COLOR_RED);

            // Bottlenecks & Conflicts List
            float confY = capR.y + capR.height + 20.0f;
            gui::DrawTextBold("CONFLICT & DEADLINE COLLISION AUDIT", mainX + 24, confY, 12.0f, gui::BRAND_INDIGO);

            confY += 24.0f;
            if (conflicts.empty()) {
                Rectangle okBox = { mainX + 20.0f, confY, mainW - 40.0f, 90.0f };
                gui::DrawCard(okBox, gui::COLOR_GREEN_BG, gui::COLOR_GREEN, 0.03f, true);
                gui::DrawTextBold("[OK] ZERO CONFLICTS DETECTED", okBox.x + 20, okBox.y + 18, 14.0f, gui::COLOR_GREEN);
                gui::DrawTextRegular("All prerequisites are satisfied, and deadline spacing is sufficient.", okBox.x + 20, okBox.y + 42, 12.0f, gui::TEXT_PRIMARY);
            } else {
                for (const auto& c : conflicts) {
                    if (confY + 70.0f > mainY + mainH - 20.0f) break;
                    Rectangle cRec = { mainX + 20.0f, confY, mainW - 40.0f, 65.0f };
                    gui::DrawCard(cRec, gui::COLOR_RED_BG, gui::COLOR_RED, 0.03f, true);

                    std::string cTitle = "[!] Scheduling Conflict (" + c.type + ")";
                    gui::DrawTextBold(cTitle.c_str(), cRec.x + 16, cRec.y + 10, 12.0f, gui::COLOR_RED);
                    gui::DrawTextRegular(c.message.c_str(), cRec.x + 16, cRec.y + 30, 11.5f, gui::TEXT_PRIMARY);

                    confY += 75.0f;
                }
            }

        } else if (currentTab == 5) {
            // ----------------------------------------------------------------
            // TAB 5: AUDIT TRAIL
            // ----------------------------------------------------------------
            Rectangle histCard = { mainX, mainY, mainW, mainH };
            gui::DrawCard(histCard, gui::CARD_BG, gui::CARD_BORDER, 0.035f, true);

            gui::DrawTextBold("HISTORICAL DECISION AUDIT TRAIL", mainX + 24, mainY + 20, 15.0f, gui::BRAND_INDIGO);
            gui::DrawTextRegular("Permanent audit record of executed tasks and decision metrics (data/history.csv)", mainX + 24, mainY + 40, 11.5f, gui::TEXT_MUTED);

            Rectangle syncBtn = { mainX + mainW - 160.0f, mainY + 20.0f, 136.0f, 28.0f };
            if (gui::DrawButton(syncBtn, "Export / Save State", false, gui::SUBPANEL_BG, gui::BRAND_INDIGO, 11.0f, true)) {
                storage.save();
                statusNotice = "Database and audit history synchronized to disk.";
            }

            auto history = storage.loadHistory();
            float ty = mainY + 75.0f;
            gui::DrawTextBold("TIMESTAMP", mainX + 24, ty, 11.0f, gui::TEXT_MUTED);
            gui::DrawTextBold("TASK", mainX + 180, ty, 11.0f, gui::TEXT_MUTED);
            gui::DrawTextBold("TITLE", mainX + 250, ty, 11.0f, gui::TEXT_MUTED);
            gui::DrawTextBold("SCORE", mainX + 660, ty, 11.0f, gui::TEXT_MUTED);
            gui::DrawTextBold("BURNOUT RISK", mainX + 760, ty, 11.0f, gui::TEXT_MUTED);
            DrawLine(mainX + 20, ty + 18, mainX + mainW - 20, ty + 18, gui::CARD_BORDER);

            ty += 26.0f;
            if (history.empty()) {
                gui::DrawTextRegular("No decisions logged yet. Complete tasks on the Executive HUD to build history!", mainX + 24, ty + 10, 12.0f, gui::TEXT_MUTED);
            } else {
                for (int hi = static_cast<int>(history.size()) - 1; hi >= 0; --hi) {
                    if (ty + 28.0f > mainY + mainH - 20.0f) break;
                    const auto& h = history[hi];

                    Rectangle rowRec = { mainX + 16.0f, ty, mainW - 32.0f, 26.0f };
                    bool rowHovered = CheckCollisionPointRec(mousePos, rowRec);
                    if (rowHovered) {
                        DrawRectangleRounded(rowRec, 0.15f, 4, gui::HOVER_ROW);
                    }

                    gui::DrawTextRegular(h.timestamp.c_str(), mainX + 24, ty + 3, 11.0f, gui::TEXT_SECONDARY);

                    std::string idStr = "#" + std::to_string(h.taskId);
                    gui::DrawTextBold(idStr.c_str(), mainX + 180, ty + 3, 11.0f, gui::BRAND_INDIGO);

                    std::string tTitle = h.title;
                    if (tTitle.size() > 42) tTitle = tTitle.substr(0, 39) + "...";
                    gui::DrawTextBold(tTitle.c_str(), mainX + 250, ty + 3, 12.0f, gui::TEXT_PRIMARY);

                    std::ostringstream sc;
                    sc << std::fixed << std::setprecision(1) << h.score;
                    gui::DrawTextBold(sc.str().c_str(), mainX + 660, ty + 3, 12.0f, gui::COLOR_GREEN);

                    Rectangle rPill = { mainX + 760, ty + 1, 80.0f, 18.0f };
                    Color rfg = h.risk == "CRITICAL" ? gui::COLOR_RED : (h.risk == "ELEVATED" ? gui::COLOR_AMBER : gui::COLOR_GREEN);
                    Color rbg = h.risk == "CRITICAL" ? gui::COLOR_RED_BG : (h.risk == "ELEVATED" ? gui::COLOR_AMBER_BG : gui::COLOR_GREEN_BG);
                    gui::DrawPill(rPill, h.risk.c_str(), rbg, rfg, 10.0f);

                    ty += 28.0f;
                }
            }
        }

        // ====================================================================
        // FOOTER STATUS BAR
        // ====================================================================
        DrawRectangle(0, screenHeight - 24, screenWidth, 24, gui::CARD_BG);
        DrawLine(0, screenHeight - 24, screenWidth, screenHeight - 24, gui::CARD_BORDER);

        std::string footerText = "J.A.R.V.I.S. Enterprise v2.4  |  Storage: data/  |  " + statusNotice;
        gui::DrawTextRegular(footerText.c_str(), 18, screenHeight - 17, 11.0f, gui::TEXT_SECONDARY);

        // Autonomous Alert Floating Toast Notification
        if (autoAlertToastTimer > 0.0f) {
            float toastW = 740.0f;
            float toastH = 46.0f;
            Rectangle toastRec = { (screenWidth - toastW) / 2.0f, 66.0f, toastW, toastH };
            
            // Drop shadow
            DrawRectangleRounded({ toastRec.x, toastRec.y + 4.0f, toastW, toastH }, 0.25f, 6, ColorAlpha({ 15, 23, 42, 255 }, 0.12f));
            DrawRectangleRounded(toastRec, 0.25f, 6, gui::COLOR_RED);
            DrawRectangleRoundedLinesEx(toastRec, 0.25f, 6, 1.5f, gui::TEXT_WHITE);

            gui::DrawTextBold("[AUTONOMOUS DEADLINE DISPATCH]", toastRec.x + 16, toastRec.y + 8, 11.0f, gui::TEXT_WHITE);
            gui::DrawTextRegular(autoAlertToast.c_str(), toastRec.x + 16, toastRec.y + 24, 11.5f, gui::TEXT_WHITE);

            // Close button on toast
            Rectangle closeToastBtn = { toastRec.x + toastRec.width - 28, toastRec.y + 12, 20, 20 };
            if (gui::DrawButton(closeToastBtn, "x", false, ColorAlpha(gui::TEXT_WHITE, 0.2f), gui::TEXT_WHITE, 11.0f)) {
                autoAlertToastTimer = 0.0f;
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

    gui::UnloadFonts();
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
