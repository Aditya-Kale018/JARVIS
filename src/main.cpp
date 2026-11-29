// ============================================================================
// J.A.R.V.I.S. - Decision Intelligence & Burnout Prevention Engine
// Unified Implementation (main.cpp)
//
// Organized simply into 7 modular sections corresponding to jarvis.hpp:
// 1. User State Implementation
// 2. Task Model, Validations & Operators
// 3. Decision Rules & Runtime Polymorphism
// 4. Decision Engine & What-If Simulator
// 5. CSV Persistence & Storage Manager
// 6. Human-Centric Terminal User Interface
// 7. JarvisApp Controller & main()
// ============================================================================

#include "jarvis.hpp"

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

// --- 1. Deadline Urgency Rule ---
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

// --- 2. Priority Rule ---
RuleResult PriorityRule::evaluate(const Task& task, const UserState& /*state*/) const {
    RuleResult r;
    r.scoreContribution = prioritySubScore(task.priority());
    r.explanation = "Priority rating: " + toString(task.priority());
    return r;
}

// --- 3. Energy Rule (Burnout Prevention) ---
RuleResult EnergyRule::evaluate(const Task& task, const UserState& state) const {
    RuleResult r;
    int userTier = (state.energy() <= 33) ? 1 : (state.energy() <= 66 ? 2 : 3);
    int taskTier = (task.energyRequired() == EnergyLevel::LOW) ? 1 :
                   (task.energyRequired() == EnergyLevel::MEDIUM ? 2 : 3);

    int gap = taskTier - userTier;
    double score = 100.0;
    if (gap > 0) score -= (gap * 35.0);

    // Stress penalty: High stress reduces stamina for complex tasks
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

// --- 4. Time Feasibility Rule ---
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

// --- 5. Battery Rule ---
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

// --- 6. Emergency Rule ---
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

// --- 7. Dependency Rule (DFS Cycle & Prerequisite Checking) ---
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
    std::cout << "\n" << color::DIM << prompt << color::RESET;
    std::string line;
    std::getline(std::cin, line);
}

std::string UI::visualMeter(int percent, int width, bool invertColors) {
    int val = std::clamp(percent, 0, 100);
    int filled = (val * width) / 100;

    std::string barColor;
    if (!invertColors) {
        if (val >= 65) barColor = color::GREEN;
        else if (val >= 35) barColor = color::YELLOW;
        else barColor = color::RED;
    } else {
        if (val <= 35) barColor = color::GREEN;
        else if (val <= 65) barColor = color::YELLOW;
        else barColor = color::RED;
    }

    std::string bar = barColor + "[";
    for (int i = 0; i < width; ++i) {
        if (i < filled) bar += "#";
        else bar += "-";
    }
    bar += "] " + std::to_string(percent) + "%" + color::RESET;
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

    std::cout << color::CYAN << color::BOLD << " " << timeGreeting << "! " << color::RESET;

    if (state.energy() >= 70 && state.stress() <= 35) {
        std::cout << color::GREEN << "Your cognitive stamina is high and stress is low. Ideal window for peak focus.\n" << color::RESET;
    } else if (state.energy() <= 35 && state.stress() >= 60) {
        std::cout << color::RED << "Notice: High stress and low energy detected. Pacing work to prevent burnout.\n" << color::RESET;
    } else if (state.energy() <= 35) {
        std::cout << color::YELLOW << "Energy is running low. JARVIS is prioritizing lighter, quick-win tasks.\n" << color::RESET;
    } else if (state.stress() >= 60) {
        std::cout << color::YELLOW << "Stress is elevated. Take a breath—let's tackle just one priority at a time.\n" << color::RESET;
    } else {
        std::cout << color::WHITE << "System ready. Here is your current operational overview:\n" << color::RESET;
    }
}

void UI::printHeader(const std::string& title) {
    std::cout << "\n" << color::CYAN << color::BOLD << "+===================================================================+\n";
    std::cout << "|  " << std::left << std::setw(63) << title << "|\n";
    std::cout << "+===================================================================+" << color::RESET << "\n";
}

void UI::printDashboard(const UserState& state, std::size_t taskCount, int urgentCount, int conflictCount) {
    std::cout << color::CYAN << color::BOLD
              << "+===================================================================+\n"
              << "|  J.A.R.V.I.S. - Decision & Burnout Prevention Intelligence Engine  |\n"
              << "+===================================================================+" << color::RESET << "\n";

    std::cout << "| Energy Level: " << std::left << std::setw(28) << visualMeter(state.energy(), 10, false)
              << " | Stress: " << std::left << std::setw(30) << visualMeter(state.stress(), 10, true) << "|\n";

    std::cout << "| Available Time: " << color::BOLD << std::left << std::setw(5) << (std::to_string(state.availableTime()) + "m") << color::RESET
              << " (" << (state.availableTime() / 60) << "h " << (state.availableTime() % 60) << "m)"
              << "         | Battery: " << std::left << std::setw(30) << visualMeter(state.batteryPercent(), 10, false) << "|\n";

    std::cout << color::CYAN << "+-------------------------------------------------------------------+" << color::RESET << "\n";

    std::string conflictBadge = (conflictCount > 0) ? (color::RED + std::to_string(conflictCount) + " ACTIVE" + color::RESET) : (color::GREEN + "0 Active" + color::RESET);
    std::string urgentBadge = (urgentCount > 0) ? (color::YELLOW + std::to_string(urgentCount) + " Today" + color::RESET) : (color::GREEN + "0 None" + color::RESET);

    std::cout << "| Pending Tasks: " << color::BOLD << std::left << std::setw(4) << taskCount << color::RESET
              << " | Urgent Due: " << std::left << std::setw(15) << urgentBadge
              << " | Conflicts: " << std::left << std::setw(20) << conflictBadge << "|\n";

    std::cout << color::CYAN << "+-------------------------------------------------------------------+" << color::RESET << "\n";
}

void UI::printMainMenu() {
    std::cout << "| " << color::BOLD << "[1] Ask JARVIS: What Should I Do Right Now?" << color::RESET << "                       |\n"
              << "| [2] Manage Tasks (View, Add, Edit, Complete, Delete)              |\n"
              << "| [3] Workload & Cognitive Capacity Audit                           |\n"
              << "| [4] Conflict & Dependency Bottleneck Detection                    |\n"
              << "| [5] What-If Scenario Simulator                                    |\n"
              << "| [6] Update Current State (Energy, Stress, Time, Battery)          |\n"
              << "| [7] Decision History Log                                          |\n"
              << "| " << color::DIM << "[8] Exit & Save All" << color::RESET << "                                               |\n"
              << color::CYAN << "+-------------------------------------------------------------------+" << color::RESET << "\n";
}

void UI::displayTaskList(const std::vector<Task>& tasks) {
    if (tasks.empty()) {
        std::cout << "\n" << color::YELLOW << "(No tasks registered in the system yet. Add one!)" << color::RESET << "\n";
        return;
    }

    std::cout << "\n+-----+--------------------------------+----------+--------+---------+------------+------------+\n";
    std::cout << "| ID  | Title                          | Category | Pri    | Dur     | Energy Req | Status     |\n";
    std::cout << "+-----+--------------------------------+----------+--------+---------+------------+------------+\n";

    for (const auto& t : tasks) {
        std::string titleTrunc = t.title();
        if (titleTrunc.size() > 30) titleTrunc = titleTrunc.substr(0, 27) + "...";

        std::string priColor = (t.priority() == Priority::HIGH) ? color::RED :
                               (t.priority() == Priority::MEDIUM ? color::YELLOW : color::GREEN);

        std::string stColor = (t.status() == TaskStatus::COMPLETED) ? color::GREEN : color::WHITE;

        std::cout << "| " << std::setw(3) << t.id()
                  << " | " << std::left << std::setw(30) << titleTrunc
                  << " | " << std::setw(8) << toString(t.category())
                  << " | " << priColor << std::setw(6) << toString(t.priority()) << color::RESET
                  << " | " << std::setw(5) << (std::to_string(t.duration()) + "m")
                  << " | " << std::setw(10) << toString(t.energyRequired())
                  << " | " << stColor << std::setw(10) << toString(t.status()) << color::RESET
                  << " |\n";
    }
    std::cout << "+-----+--------------------------------+----------+--------+---------+------------+------------+\n";
}

void UI::displayRecommendation(const Recommendation& rec) {
    if (!rec.hasRecommendation) {
        std::cout << "\n" << color::YELLOW << "[!] " << rec.reasoning << color::RESET << "\n";
        return;
    }

    printHeader("J.A.R.V.I.S. OPTIMAL ACTION RECOMMENDATION");

    std::cout << color::BOLD << ">> Recommended Task : " << color::GREEN << "#" << rec.topTask.task->id()
              << " \"" << rec.topTask.task->title() << "\"" << color::RESET << "\n";
    std::cout << ">> Category         : " << toString(rec.topTask.task->category()) << "\n";
    std::cout << ">> Priority Rating  : " << toString(rec.topTask.task->priority()) << "\n";
    std::cout << ">> Duration         : " << rec.topTask.task->duration() << " minutes\n";
    if (rec.topTask.task->deadline().has_value()) {
        std::cout << ">> Deadline         : " << color::YELLOW << formatDate(*rec.topTask.task->deadline()) << color::RESET << "\n";
    }
    std::cout << ">> Computed Score   : " << color::BOLD << std::fixed << std::setprecision(1) << rec.topTask.score << " / 100.0" << color::RESET << "\n";

    std::string riskColor = (rec.topTask.risk == RiskLevel::CRITICAL || rec.topTask.risk == RiskLevel::HIGH) ? color::RED :
                            (rec.topTask.risk == RiskLevel::ELEVATED ? color::YELLOW : color::GREEN);
    std::cout << ">> Risk if Delayed  : " << riskColor << "[" << toString(rec.topTask.risk) << "]" << color::RESET << "\n";
    std::cout << ">> Rationale        : " << color::CYAN << rec.reasoning << color::RESET << "\n";

    std::cout << "\n--- Factor-by-Factor Evaluation Breakdown ---\n";
    for (const auto& [factor, score] : rec.topTask.breakdown) {
        std::cout << "  * " << std::left << std::setw(20) << factor << ": "
                  << std::setw(5) << score << " / 100  "
                  << visualMeter(static_cast<int>(score), 8, false) << "\n";
    }

    if (!rec.topTask.warnings.empty()) {
        std::cout << "\n" << color::YELLOW << "--- Attention Warnings ---" << color::RESET << "\n";
        for (const auto& w : rec.topTask.warnings) {
            std::cout << "  " << color::YELLOW << "[!] " << w << color::RESET << "\n";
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
        std::cout << "\n" << color::GREEN << "[OK] No bottlenecks or scheduling conflicts detected! Your schedule is viable." << color::RESET << "\n";
        return;
    }

    std::cout << "Identified " << color::RED << conflicts.size() << " conflict(s):" << color::RESET << "\n\n";
    for (const auto& c : conflicts) {
        std::string badgeColor = (c.severity == "CRITICAL") ? color::RED : color::YELLOW;
        std::cout << "  " << badgeColor << "[" << c.severity << "] " << c.type << ":" << color::RESET << "\n";
        std::cout << "      " << c.message << "\n\n";
    }
}

void UI::displayWorkload(const WorkloadReport& report) {
    printHeader("WORKLOAD & COGNITIVE CAPACITY AUDIT");
    std::cout << "Total Pending Work Load  : " << color::BOLD << report.totalPendingMinutes << " minutes ("
              << (report.totalPendingMinutes / 60) << "h " << (report.totalPendingMinutes % 60) << "m)" << color::RESET << "\n";
    std::cout << "Available Focus Time     : " << color::BOLD << report.availableMinutes << " minutes ("
              << (report.availableMinutes / 60) << "h " << (report.availableMinutes % 60) << "m)" << color::RESET << "\n";

    double capacity = (report.availableMinutes > 0)
        ? (static_cast<double>(report.totalPendingMinutes) / report.availableMinutes) * 100.0
        : 100.0;

    std::string capColor = (capacity > 130.0) ? color::RED : (capacity > 80.0 ? color::YELLOW : color::GREEN);
    std::cout << "Capacity Utilization     : " << capColor << color::BOLD << std::fixed << std::setprecision(1) << capacity << "%" << color::RESET << "\n";
    std::cout << "Workload Status          : " << capColor << "[" << toString(report.status) << "]" << color::RESET << "\n";
    std::cout << "\nBurnout Prevention Advice:\n" << color::CYAN << "  >> " << report.advice << color::RESET << "\n";
}

void UI::displaySimulationComparison(const SimulationOutcome& outcome) {
    printHeader("WHAT-IF SCENARIO SIMULATION RESULTS");
    for (const auto& note : outcome.notes) {
        std::cout << color::CYAN << ">> " << note << color::RESET << "\n";
    }
    std::cout << "\nOutcome Recommendation:\n";
    if (outcome.recommendation.hasRecommendation) {
        std::cout << "  Task " << color::GREEN << color::BOLD << "#" << outcome.recommendation.topTask.task->id()
                  << " \"" << outcome.recommendation.topTask.task->title() << "\"" << color::RESET
                  << " (Score: " << std::fixed << std::setprecision(1)
                  << outcome.recommendation.topTask.score << "/100)\n";
    } else {
        std::cout << "  " << color::YELLOW << "No viable task under this simulated condition." << color::RESET << "\n";
    }
}

void UI::displayHistory(const std::vector<HistoryRecord>& history) {
    printHeader("JARVIS PAST DECISION HISTORY LOG");
    if (history.empty()) {
        std::cout << "\n" << color::YELLOW << "(No recommendations logged yet. Run 'Ask JARVIS' to record decisions.)" << color::RESET << "\n";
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
        std::cout << color::RED << "[!] Please enter a whole number between " << min << " and " << max << ".\n" << color::RESET;
    }
}

std::string UI::readString(const std::string& prompt, bool allowEmpty) {
    while (true) {
        std::cout << prompt;
        std::string line;
        if (!std::getline(std::cin, line)) return "";
        if (allowEmpty || !line.empty()) return line;
        std::cout << color::RED << "[!] This field cannot be left blank.\n" << color::RESET;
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
        std::cout << color::RED << "[!] Invalid date format. Please use YYYY-MM-DD.\n" << color::RESET;
    }
}

bool UI::confirm(const std::string& prompt) {
    std::cout << prompt << " (y/n): ";
    std::string line;
    std::getline(std::cin, line);
    return (!line.empty() && (line[0] == 'y' || line[0] == 'Y'));
}

// ============================================================================
// SECTION 7: APPLICATION CONTROLLER (JarvisApp)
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

} // namespace jarvis

// ============================================================================
// MAIN FUNCTION ENTRY POINT
// ============================================================================

int main() {
    jarvis::JarvisApp app;
    app.run();
    return 0;
}
