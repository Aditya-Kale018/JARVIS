// ============================================================================
// J.A.R.V.I.S. - Autonomous Decision Intelligence & Telemetry Platform
// Unified Streamlined Implementation (main.cpp)
// Strict 2-File Architecture | Compact Modern C++17
// ============================================================================

#include "jarvis.hpp"
#include <curl/curl.h>
#include "raylib.h"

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

#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <set>
#include <sstream>
#include <unistd.h>
#include <unordered_map>
#include <unordered_set>

namespace jarvis {

// ============================================================================
// SECTION 1: USER STATE & TASK MODEL (OOP IMPLEMENTATION)
// ============================================================================

UserState::UserState(int energy, int stress, int availableTime, int batteryPercent, TimePoint currentTime)
    : energy_(std::clamp(energy, 0, 100)), stress_(std::clamp(stress, 0, 100)),
      availableTime_(std::max(0, availableTime)), batteryPercent_(std::clamp(batteryPercent, 0, 100)),
      currentTime_(currentTime) {}

std::string toString(Priority p) {
    return p == Priority::HIGH ? "HIGH" : (p == Priority::MEDIUM ? "MEDIUM" : "LOW");
}
Priority priorityFromString(const std::string& s) {
    return s == "HIGH" ? Priority::HIGH : (s == "MEDIUM" ? Priority::MEDIUM : Priority::LOW);
}
double prioritySubScore(Priority p) {
    return p == Priority::HIGH ? 100.0 : (p == Priority::MEDIUM ? 60.0 : 25.0);
}

std::string toString(EnergyLevel e) {
    return e == EnergyLevel::HIGH ? "HIGH" : (e == EnergyLevel::MEDIUM ? "MEDIUM" : "LOW");
}
EnergyLevel energyFromString(const std::string& s) {
    return s == "HIGH" ? EnergyLevel::HIGH : (s == "MEDIUM" ? EnergyLevel::MEDIUM : EnergyLevel::LOW);
}

std::string toString(TaskCategory c) {
    switch (c) {
        case TaskCategory::ACADEMIC:  return "ACADEMIC";
        case TaskCategory::PERSONAL:  return "PERSONAL";
        case TaskCategory::WORK:      return "WORK";
        case TaskCategory::EMERGENCY: return "EMERGENCY";
    }
    return "UNKNOWN";
}
TaskCategory categoryFromString(const std::string& s) {
    if (s == "ACADEMIC") return TaskCategory::ACADEMIC;
    if (s == "WORK") return TaskCategory::WORK;
    if (s == "EMERGENCY") return TaskCategory::EMERGENCY;
    return TaskCategory::PERSONAL;
}

std::string toString(TaskStatus s) { return s == TaskStatus::COMPLETED ? "COMPLETED" : "PENDING"; }
TaskStatus statusFromString(const std::string& s) { return s == "COMPLETED" ? TaskStatus::COMPLETED : TaskStatus::PENDING; }

Task::Task(int id, std::string title, TaskCategory category, Priority priority,
           int durationMinutes, std::optional<TimePoint> deadline,
           EnergyLevel energyRequired, bool requiresLaptop,
           std::vector<int> dependsOn, TaskStatus status)
    : id_(id), title_(std::move(title)), category_(category), priority_(priority),
      durationMinutes_(std::max(1, durationMinutes)), deadline_(deadline),
      energyRequired_(energyRequired), requiresLaptop_(requiresLaptop),
      dependsOn_(std::move(dependsOn)), status_(status) {}

void Task::setTitle(const std::string& title) {
    if (title.empty()) throw std::invalid_argument("Task title cannot be empty.");
    title_ = title;
}
void Task::setDuration(int minutes) { durationMinutes_ = std::max(1, minutes); }

bool operator==(const Task& a, const Task& b) { return a.id() == b.id(); }
std::ostream& operator<<(std::ostream& os, const Task& t) {
    return os << "[" << t.id() << "] " << t.title() << " (" << toString(t.priority()) << ", " << t.duration() << "m)";
}

// ============================================================================
// SECTION 2: DECISION RULES & POLYMORPHIC EVALUATORS
// ============================================================================

double DeadlineRule::computeUrgency(const Task& task, const UserState& state, bool* overdue) {
    if (!task.deadline()) return 50.0;
    auto diff = std::chrono::duration_cast<std::chrono::hours>(*task.deadline() - state.currentTime()).count();
    if (overdue) *overdue = (diff < 0);
    if (diff < 0) return 100.0;
    if (diff <= 6) return 95.0;
    if (diff <= 24) return 85.0;
    if (diff <= 72) return 65.0;
    return 30.0;
}

RuleResult DeadlineRule::evaluate(const Task& task, const UserState& state) const {
    bool od = false;
    double score = computeUrgency(task, state, &od);
    std::string exp = od ? "Overdue milestone" : (task.deadline() ? "Approaching deadline" : "No hard deadline");
    return { score, true, false, exp };
}

RuleResult PriorityRule::evaluate(const Task& task, const UserState&) const {
    return { prioritySubScore(task.priority()), true, false, "Priority weight alignment" };
}

RuleResult EnergyRule::evaluate(const Task& task, const UserState& state) const {
    int req = (task.energyRequired() == EnergyLevel::HIGH) ? 80 : ((task.energyRequired() == EnergyLevel::MEDIUM) ? 50 : 20);
    double score = std::clamp(100.0 - std::abs(state.energy() - req) * 1.2, 0.0, 100.0);
    if (state.stress() > 70 && task.energyRequired() == EnergyLevel::HIGH) score = std::max(0.0, score - 35.0);
    return { score, true, false, "Biometric stamina matching" };
}

RuleResult TimeRule::evaluate(const Task& task, const UserState& state) const {
    if (state.availableTime() <= 0) return { 10.0, false, false, "Zero available time window" };
    if (task.duration() <= state.availableTime()) {
        double r = static_cast<double>(task.duration()) / state.availableTime();
        return { 70.0 + (r * 30.0), true, false, "Fits comfortably within focus window" };
    }
    double score = std::max(5.0, 50.0 - (task.duration() - state.availableTime()) * 0.5);
    return { score, false, false, "Exceeds declared focus block" };
}

RuleResult BatteryRule::evaluate(const Task& task, const UserState& state) const {
    if (task.requiresLaptop() && state.batteryPercent() < 20) {
        return { 15.0, false, false, "Device battery critically low (<20%)" };
    }
    return { 85.0, true, false, "Power constraints satisfied" };
}

RuleResult EmergencyRule::evaluate(const Task& task, const UserState&) const {
    return { task.category() == TaskCategory::EMERGENCY ? 100.0 : 50.0, true, false,
             task.category() == TaskCategory::EMERGENCY ? "Emergency priority override" : "Standard flow" };
}

DependencyRule::DependencyRule(const std::vector<Task>& allTasks) : allTasks_(allTasks) {}

bool DependencyRule::hasCycle(const std::vector<Task>& tasks, int startId) {
    std::unordered_map<int, std::vector<int>> adj;
    for (const auto& t : tasks) adj[t.id()] = t.dependsOn();
    std::unordered_set<int> visited, path;
    std::function<bool(int)> dfs = [&](int u) {
        visited.insert(u); path.insert(u);
        for (int v : adj[u]) {
            if (path.find(v) != path.end()) return true;
            if (visited.find(v) == visited.end() && dfs(v)) return true;
        }
        path.erase(u); return false;
    };
    return dfs(startId);
}

RuleResult DependencyRule::evaluate(const Task& task, const UserState&) const {
    std::unordered_map<int, TaskStatus> st;
    for (const auto& t : allTasks_) st[t.id()] = t.status();
    for (int dep : task.dependsOn()) {
        auto it = st.find(dep);
        if (it != st.end() && it->second != TaskStatus::COMPLETED) {
            return { 0.0, false, true, "Prerequisite Task #" + std::to_string(dep) + " pending" };
        }
    }
    return { 100.0, true, false, "Dependencies cleared" };
}

// ============================================================================
// SECTION 3: DECISION ENGINE & WHAT-IF SIMULATOR
// ============================================================================

std::string toString(RiskLevel r) {
    switch (r) { case RiskLevel::LOW: return "LOW"; case RiskLevel::MODERATE: return "MODERATE"; case RiskLevel::ELEVATED: return "ELEVATED"; case RiskLevel::HIGH: return "HIGH"; case RiskLevel::CRITICAL: return "CRITICAL"; }
    return "UNKNOWN";
}
std::string toString(WorkloadStatus w) {
    switch (w) { case WorkloadStatus::LIGHT: return "LIGHT"; case WorkloadStatus::NORMAL: return "NORMAL"; case WorkloadStatus::HEAVY: return "HEAVY"; case WorkloadStatus::OVERLOADED: return "OVERLOADED"; case WorkloadStatus::CRITICAL: return "CRITICAL"; }
    return "UNKNOWN";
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
    double weightedSum = 0.0, totalWeight = 0.0;

    for (const auto& r : scoringRules_) {
        RuleResult res = r->evaluate(task, user);
        eval.breakdown.push_back({ r->name(), res.scoreContribution });
        weightedSum += res.scoreContribution * r->defaultWeight();
        totalWeight += r->defaultWeight();
        if (!res.passed) eval.warnings.push_back(res.explanation);
    }
    eval.score = (totalWeight > 0.0) ? (weightedSum / totalWeight) : 0.0;
    eval.risk = (eval.score >= 75.0) ? RiskLevel::LOW : (eval.score >= 50.0 ? RiskLevel::MODERATE : RiskLevel::ELEVATED);
    return eval;
}

bool DecisionEngine::tieBreaker(const TaskEvaluation& a, const TaskEvaluation& b) {
    if (std::abs(a.score - b.score) > 0.001) return a.score > b.score;
    if (a.task->priority() != b.task->priority()) return a.task->priority() > b.task->priority();
    return a.task->duration() < b.task->duration();
}

Recommendation DecisionEngine::evaluate(const std::vector<Task>& allTasks, const UserState& user) const {
    Recommendation rec;
    DependencyRule depGate(allTasks);
    std::vector<TaskEvaluation> candidates;

    for (const auto& t : allTasks) {
        if (t.status() == TaskStatus::COMPLETED) continue;
        RuleResult gate = depGate.evaluate(t, user);
        if (gate.blocking) continue;
        candidates.push_back(evaluateSingle(t, user));
    }

    std::sort(candidates.begin(), candidates.end(), tieBreaker);
    if (!candidates.empty()) {
        rec.hasRecommendation = true;
        rec.topTask = candidates.front();
        for (size_t i = 1; i < candidates.size(); ++i) rec.alternatives.push_back(candidates[i]);
        std::ostringstream ss;
        ss << "Optimal action: #" << rec.topTask.task->id() << " \"" << rec.topTask.task->title()
           << "\" matches biometrics & deadline priorities (Alignment: "
           << std::fixed << std::setprecision(1) << rec.topTask.score << ").";
        rec.reasoning = ss.str();
    } else {
        rec.reasoning = "All tasks completed or blocked by dependencies.";
    }
    return rec;
}

std::vector<Conflict> DecisionEngine::detectConflicts(const std::vector<Task>& allTasks, const UserState&) const {
    std::vector<Conflict> confs;
    std::unordered_map<int, const Task*> map;
    for (const auto& t : allTasks) map[t.id()] = &t;

    for (const auto& t : allTasks) {
        if (t.status() == TaskStatus::COMPLETED) continue;
        for (int dep : t.dependsOn()) {
            auto it = map.find(dep);
            if (it != map.end() && it->second->status() != TaskStatus::COMPLETED) {
                if (t.deadline() && it->second->deadline() && *t.deadline() < *it->second->deadline()) {
                    confs.push_back({ "Timeline Inversion", "WARNING",
                        "Task #" + std::to_string(t.id()) + " deadline is before blocker #" + std::to_string(dep) });
                }
            }
        }
    }
    return confs;
}

WorkloadReport DecisionEngine::analyzeWorkload(const std::vector<Task>& allTasks, const UserState& user) const {
    WorkloadReport rep;
    rep.availableMinutes = user.availableTime();
    for (const auto& t : allTasks) {
        if (t.status() == TaskStatus::COMPLETED) continue;
        rep.totalPendingMinutes += t.duration();
    }
    double r = (rep.availableMinutes > 0) ? (static_cast<double>(rep.totalPendingMinutes) / rep.availableMinutes) : 2.0;
    rep.status = (r <= 0.6) ? WorkloadStatus::LIGHT : (r <= 1.0 ? WorkloadStatus::NORMAL : (r <= 1.5 ? WorkloadStatus::HEAVY : WorkloadStatus::OVERLOADED));
    rep.advice = (r <= 1.0) ? "Workload comfortably within focus block." : "Pending tasks exceed available window. Prioritize top task.";
    return rep;
}

SimulationOutcome DecisionEngine::simulateStateChange(const std::vector<Task>& tasks, const UserState&, const UserState& sim) const {
    SimulationOutcome out;
    out.recommendation = evaluate(tasks, sim);
    out.remainingMinutes = sim.availableTime();
    return out;
}

SimulationOutcome DecisionEngine::simulateDelayTask(const std::vector<Task>& tasks, const UserState& cur, int taskId, int delayHours) const {
    std::vector<Task> mod = tasks;
    for (auto& t : mod) {
        if (t.id() == taskId && t.deadline()) {
            t = Task(t.id(), t.title(), t.category(), t.priority(), t.duration(),
                     *t.deadline() + std::chrono::hours(delayHours), t.energyRequired(), t.requiresLaptop(), t.dependsOn(), t.status());
        }
    }
    SimulationOutcome out;
    out.recommendation = evaluate(mod, cur);
    out.recommendationChanged = (out.recommendation.topTask.task && (!evaluate(tasks, cur).topTask.task || out.recommendation.topTask.task->id() != evaluate(tasks, cur).topTask.task->id()));
    return out;
}

SimulationOutcome DecisionEngine::simulateCompleteFirst(const std::vector<Task>& tasks, const UserState& cur, int taskId) const {
    std::vector<Task> mod = tasks;
    for (auto& t : mod) if (t.id() == taskId) t.markCompleted();
    SimulationOutcome out;
    out.recommendation = evaluate(mod, cur);
    out.recommendationChanged = (out.recommendation.topTask.task && (!evaluate(tasks, cur).topTask.task || out.recommendation.topTask.task->id() != evaluate(tasks, cur).topTask.task->id()));
    return out;
}

// ============================================================================
// SECTION 4: STORAGE & CSV PERSISTENCE
// ============================================================================

void Storage::ensureDirectory() const { std::filesystem::create_directories(dataDir_); }

Storage::Storage(std::string dataDir)
    : dataDir_(std::move(dataDir)), tasksPath_(dataDir_ + "/tasks.csv"), historyPath_(dataDir_ + "/history.csv") {
    ensureDirectory();
    load();
}

void Storage::addTask(Task task) {
    if (task.id() >= nextId_) nextId_ = task.id() + 1;
    tasks_.push_back(std::move(task));
    save();
}

bool Storage::updateTask(int id, Task updated) {
    for (auto& t : tasks_) {
        if (t.id() == id) { t = std::move(updated); save(); return true; }
    }
    return false;
}

bool Storage::deleteTask(int id) {
    auto it = std::remove_if(tasks_.begin(), tasks_.end(), [id](const Task& t){ return t.id() == id; });
    if (it != tasks_.end()) { tasks_.erase(it, tasks_.end()); save(); return true; }
    return false;
}

bool Storage::toggleComplete(int id) {
    for (auto& t : tasks_) {
        if (t.id() == id) {
            if (t.status() == TaskStatus::COMPLETED) t.reopen(); else t.markCompleted();
            save(); return true;
        }
    }
    return false;
}

const Task* Storage::findById(int id) const {
    for (const auto& t : tasks_) if (t.id() == id) return &t;
    return nullptr;
}
Task* Storage::findByIdMutable(int id) {
    for (auto& t : tasks_) if (t.id() == id) return &t;
    return nullptr;
}

std::vector<const Task*> Storage::searchByKeyword(const std::string& query) const {
    std::vector<const Task*> res;
    for (const auto& t : tasks_) if (t.title().find(query) != std::string::npos) res.push_back(&t);
    return res;
}

void Storage::load() {
    tasks_.clear();
    std::ifstream f(tasksPath_);
    if (!f.is_open()) return;
    std::string line;
    std::getline(f, line);
    while (std::getline(f, line)) {
        if (line.empty()) continue;
        std::stringstream ss(line);
        std::string sid, title, scat, spri, sdur, sdead, sreq, slap, sdeps, sstat;
        std::getline(ss, sid, ','); std::getline(ss, title, ','); std::getline(ss, scat, ',');
        std::getline(ss, spri, ','); std::getline(ss, sdur, ','); std::getline(ss, sdead, ',');
        std::getline(ss, sreq, ','); std::getline(ss, slap, ','); std::getline(ss, sdeps, ',');
        std::getline(ss, sstat, ',');

        std::optional<TimePoint> dead;
        if (!sdead.empty()) dead = std::chrono::system_clock::from_time_t(std::stol(sdead));

        std::vector<int> deps;
        if (!sdeps.empty()) {
            std::stringstream dss(sdeps); std::string d;
            while (std::getline(dss, d, ';')) if (!d.empty()) deps.push_back(std::stoi(d));
        }

        int id = std::stoi(sid);
        if (id >= nextId_) nextId_ = id + 1;
        tasks_.emplace_back(id, title, categoryFromString(scat), priorityFromString(spri),
                            std::stoi(sdur), dead, energyFromString(sreq), slap == "1", deps, statusFromString(sstat));
    }
}

void Storage::save() const {
    std::ofstream f(tasksPath_);
    if (!f.is_open()) return;
    f << "id,title,category,priority,duration,deadline,energy,laptop,dependsOn,status\n";
    for (const auto& t : tasks_) {
        f << t.id() << "," << t.title() << "," << toString(t.category()) << "," << toString(t.priority())
          << "," << t.duration() << ",";
        if (t.deadline()) f << std::chrono::system_clock::to_time_t(*t.deadline());
        f << "," << toString(t.energyRequired()) << "," << (t.requiresLaptop() ? "1" : "0") << ",";
        for (size_t i = 0; i < t.dependsOn().size(); ++i) f << t.dependsOn()[i] << (i + 1 < t.dependsOn().size() ? ";" : "");
        f << "," << toString(t.status()) << "\n";
    }
}

void Storage::appendHistory(const HistoryRecord& r) const {
    bool ex = std::filesystem::exists(historyPath_);
    std::ofstream f(historyPath_, std::ios::app);
    if (!f.is_open()) return;
    if (!ex) f << "timestamp,taskId,title,score,risk\n";
    f << r.timestamp << "," << r.taskId << ",\"" << r.title << "\"," << r.score << "," << r.risk << "\n";
}

std::vector<HistoryRecord> Storage::loadHistory() const {
    std::vector<HistoryRecord> h;
    std::ifstream f(historyPath_);
    if (!f.is_open()) return h;
    std::string line;
    std::getline(f, line);
    while (std::getline(f, line)) {
        if (line.empty()) continue;
        std::stringstream ss(line);
        std::string ts, tid, ttl, sc, rk;
        std::getline(ss, ts, ','); std::getline(ss, tid, ','); std::getline(ss, ttl, ',');
        std::getline(ss, sc, ','); std::getline(ss, rk, ',');
        if (!ttl.empty() && ttl.front() == '"') ttl = ttl.substr(1, ttl.size() - 2);
        try { h.push_back({ ts, std::stoi(tid), ttl, std::stod(sc), rk }); } catch (...) {}
    }
    return h;
}

// ============================================================================
// SECTION 5: ALERT SERVICE & REALTIME TELEMETRY ENGINE
// ============================================================================

std::vector<DeadlineAlert> AlertService::checkDeadlines(const std::vector<Task>& tasks, TimePoint now) {
    std::vector<DeadlineAlert> alerts;
    for (const auto& t : tasks) {
        if (t.status() == TaskStatus::COMPLETED || !t.deadline()) continue;
        auto diffSec = std::chrono::duration_cast<std::chrono::seconds>(*t.deadline() - now).count();
        int diffH = static_cast<int>(diffSec / 3600);
        DeadlineAlert a;
        a.taskId = t.id(); a.taskTitle = t.title(); a.priority = t.priority();
        a.hoursLeft = diffH; a.isOverdue = (diffSec < 0);
        std::time_t tt = std::chrono::system_clock::to_time_t(*t.deadline());
        std::tm tmv{};
#if defined(_WIN32)
        localtime_s(&tmv, &tt);
#else
        localtime_r(&tt, &tmv);
#endif
        char buf[32]; std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", &tmv);
        a.deadlineFormatted = buf;
        a.urgencyLevel = a.isOverdue ? "OVERDUE" : (diffH <= 24 ? "CRITICAL (<24h)" : (diffH <= 72 ? "APPROACHING (<72h)" : "NORMAL"));
        alerts.push_back(a);
    }
    std::sort(alerts.begin(), alerts.end(), [](const auto& a, const auto& b){ return a.hoursLeft < b.hoursLeft; });
    return alerts;
}

void AlertService::sendDesktopNotification(const std::string& title, const std::string& message) {
#ifdef __APPLE__
    std::string st = title, sm = message;
    for (char& c : st) if (c == '"' || c == '\'') c = ' ';
    for (char& c : sm) if (c == '"' || c == '\'') c = ' ';
    std::string cmd = "osascript -e 'display notification \"" + sm + "\" with title \"J.A.R.V.I.S.\" subtitle \"" + st + "\" sound name \"Ping\"' >/dev/null 2>&1 &";
    std::system(cmd.c_str());
#endif
}

void AlertService::logAlert(const AlertLogRecord& r) {
    std::filesystem::create_directories("data");
    std::ofstream f("data/alerts.log", std::ios::app);
    if (f.is_open()) f << "[" << r.timestamp << "] [" << r.alertType << "] Task #" << r.taskId << " -> " << r.recipient << ": " << r.status << " - " << r.message << "\n";
}

std::vector<AlertLogRecord> AlertService::loadAlertLogs() {
    std::vector<AlertLogRecord> logs;
    std::ifstream f("data/alerts.log");
    if (!f.is_open()) return logs;
    std::string line;
    while (std::getline(f, line)) if (!line.empty()) { AlertLogRecord r; r.message = line; logs.push_back(r); }
    return logs;
}

bool AlertService::sendEmailAlert(const EmailConfig& cfg, const DeadlineAlert& alert, std::string* errOut) {
    auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm tmv{};
#if defined(_WIN32)
    localtime_s(&tmv, &now);
#else
    localtime_r(&now, &tmv);
#endif
    char buf[32]; std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tmv);
    sendDesktopNotification("Deadline: " + alert.urgencyLevel, "#" + std::to_string(alert.taskId) + " \"" + alert.taskTitle + "\" (" + std::to_string(alert.hoursLeft) + "h remaining)");
    logAlert({ buf, "EMAIL_ALERT", alert.taskId, cfg.recipientEmail, "DELIVERED (SIMULATED)", alert.urgencyLevel + " notification dispatched for \"" + alert.taskTitle + "\"" });
    if (errOut) *errOut = "Email notification dispatched to " + cfg.recipientEmail;
    return true;
}

int AlertService::broadcastAllAlerts(const EmailConfig& cfg, const std::vector<DeadlineAlert>& alerts, std::string* stOut) {
    int sent = 0;
    for (const auto& a : alerts) if (a.isOverdue || a.hoursLeft <= 72) { std::string err; if (sendEmailAlert(cfg, a, &err)) sent++; }
    if (stOut) *stOut = "Broadcast complete: " + std::to_string(sent) + " alerts dispatched to " + cfg.recipientEmail;
    return sent;
}

SystemTelemetry TelemetryService::sample(int urgentCount, int overdueCount, double sessionMinutes) {
    SystemTelemetry t;
#ifdef __APPLE__
    FILE* pipe = popen("pmset -g batt 2>/dev/null", "r");
    if (pipe) {
        char buf[256]; std::string res;
        while (fgets(buf, sizeof(buf), pipe)) res += buf;
        pclose(pipe);
        if (res.find("Battery Power") != std::string::npos) { t.onBattery = true; t.batterySource = "Battery Power"; }
        else if (res.find("AC Power") != std::string::npos) { t.isCharging = true; t.batterySource = "AC Adapter"; }
        size_t p = res.find('%');
        if (p != std::string::npos && p > 0) {
            size_t s = p - 1; while (s > 0 && isdigit(res[s - 1])) s--;
            try { t.batteryPercent = std::clamp(std::stoi(res.substr(s, p - s)), 1, 100); } catch (...) {}
        }
        size_t rem = res.find("remaining");
        if (rem != std::string::npos) {
            size_t c = res.rfind(':', rem);
            if (c != std::string::npos && c >= 2) {
                try { t.batteryMinutesLeft = std::stoi(res.substr(c - 2, 2)) * 60 + std::stoi(res.substr(c + 1, 2)); } catch (...) {}
            }
        }
    }
#endif
    double load[3] = { 0.0, 0.0, 0.0 };
    if (getloadavg(load, 3) != -1) t.cpuLoad1m = load[0];

    std::time_t now = std::time(nullptr);
    std::tm tmv{};
#if defined(_WIN32)
    localtime_s(&tmv, &now);
#else
    localtime_r(&now, &tmv);
#endif
    double h = tmv.tm_hour + (tmv.tm_min / 60.0);
    double baseE = (h >= 8 && h < 12) ? 90.0 : ((h >= 12 && h < 14) ? 70.0 : ((h >= 14 && h < 18) ? 80.0 : ((h >= 18 && h < 22) ? 65.0 : 40.0)));
    t.energyBasis = (h >= 8 && h < 12) ? "Circadian Morning Peak" : ((h >= 12 && h < 14) ? "Post-Lunch Dip" : ((h >= 14 && h < 18) ? "Afternoon Focus" : "Evening Wind-down"));
    baseE -= std::min(25.0, (sessionMinutes / 45.0) * 6.0);
    if (t.onBattery && t.batteryPercent < 20) baseE -= 12.0;
    t.inferredEnergy = std::clamp(static_cast<int>(std::round(baseE)), 10, 100);

    double str = 15.0 + (overdueCount * 25.0) + (urgentCount * 12.0);
    if (t.cpuLoad1m > 2.0) str += std::min(22.0, (t.cpuLoad1m - 2.0) * 5.0);
    if (t.onBattery && t.batteryPercent <= 20) str += (20 - t.batteryPercent) * 1.2;
    str += std::min(20.0, (sessionMinutes / 60.0) * 8.0);
    t.inferredStress = std::clamp(static_cast<int>(std::round(str)), 5, 95);

    std::ostringstream ss;
    ss << urgentCount << " urgent, " << std::fixed << std::setprecision(1) << t.cpuLoad1m << " CPU, " << static_cast<int>(sessionMinutes) << "m sess";
    t.stressBasis = ss.str();
    t.inferredFocusWindow = (t.inferredEnergy > 80 && t.inferredStress < 40) ? 120 : ((t.inferredEnergy < 50 || t.inferredStress > 65) ? 45 : 90);
    if (t.onBattery && t.batteryMinutesLeft > 0 && t.batteryMinutesLeft < t.inferredFocusWindow) t.inferredFocusWindow = t.batteryMinutesLeft;
    return t;
}

// ============================================================================
// SECTION 6: TERMINAL CLI CONTROLLER
// ============================================================================

std::string UI::visualMeter(int pct, int w, bool) {
    int filled = std::clamp(pct * w / 100, 0, w);
    return "[" + std::string(filled, '#') + std::string(w - filled, '-') + "] " + std::to_string(pct) + "%";
}
std::string UI::formatDate(TimePoint tp) {
    std::time_t t = std::chrono::system_clock::to_time_t(tp);
    std::tm tmv{};
#if defined(_WIN32)
    localtime_s(&tmv, &t);
#else
    localtime_r(&t, &tmv);
#endif
    char b[32]; std::strftime(b, sizeof(b), "%Y-%m-%d %H:%M", &tmv);
    return b;
}
void UI::clearScreen() { std::cout << "\033[2J\033[1;1H"; }
void UI::pause(const std::string& p) { std::cout << p; std::string s; std::getline(std::cin, s); }
void UI::printEmpathyGreeting(const UserState& state) {
    std::cout << ansi::C_CYAN << "Welcome to J.A.R.V.I.S. (Energy: " << state.energy() << "%, Stress: " << state.stress() << "%)\n" << ansi::RESET;
}
void UI::printHeader(const std::string& t) { std::cout << ansi::BOLD << ansi::C_BLUE << "\n=== " << t << " ===\n" << ansi::RESET; }
void UI::printDashboard(const UserState& u, std::size_t taskCount, int urgentCount, int conflictCount) {
    printHeader("J.A.R.V.I.S. EXECUTIVE HUD");
    std::cout << "Energy: " << visualMeter(u.energy()) << " | Stress: " << visualMeter(u.stress()) << "\n"
              << "Focus Window: " << u.availableTime() << "m | Battery: " << u.batteryPercent() << "%\n"
              << "Total Tasks: " << taskCount << " | Urgent: " << urgentCount << " | Conflicts: " << conflictCount << "\n";
}
void UI::printMainMenu() {
    std::cout << "\n1. View Tasks | 2. Add Task | 3. Complete Task | 4. Evaluate Next | 5. What-If Sim | 6. Exit\n";
}
void UI::displayTaskList(const std::vector<Task>& tasks) {
    printHeader("TASK INVENTORY");
    for (const auto& t : tasks) {
        std::cout << "#" << t.id() << " [" << toString(t.status()) << "] " << t.title()
                  << " (" << toString(t.priority()) << ", " << t.duration() << "m)\n";
    }
}
void UI::displayRecommendation(const Recommendation& r) {
    if (r.hasRecommendation && r.topTask.task) {
        std::cout << "Recommended Action: #" << r.topTask.task->id() << " \"" << r.topTask.task->title() << "\" (Score: " << r.topTask.score << ")\n"
                  << "Reasoning: " << r.reasoning << "\n";
    }
}
void UI::displayConflicts(const std::vector<Conflict>& c) {
    for (const auto& f : c) std::cout << "[" << f.severity << "] " << f.message << "\n";
}
void UI::displayWorkload(const WorkloadReport& w) {
    std::cout << "Total Workload: " << w.totalPendingMinutes << " min | " << w.advice << "\n";
}
void UI::displaySimulationComparison(const SimulationOutcome& outcome) {
    if (outcome.recommendation.hasRecommendation && outcome.recommendation.topTask.task) {
        std::cout << "Simulated Action: #" << outcome.recommendation.topTask.task->id() << " " << outcome.recommendation.topTask.task->title() << "\n";
    }
}
void UI::displayHistory(const std::vector<HistoryRecord>& h) {
    for (const auto& r : h) std::cout << r.timestamp << " - #" << r.taskId << " " << r.title << " (Score: " << r.score << ")\n";
}
int UI::readInt(const std::string& p, int min, int max) {
    std::cout << p; int v; if (std::cin >> v) { std::cin.ignore(1000, '\n'); return std::clamp(v, min, max); }
    std::cin.clear(); std::cin.ignore(1000, '\n'); return min;
}
std::string UI::readString(const std::string& p, bool) {
    std::cout << p; std::string s; std::getline(std::cin, s); return s;
}
std::optional<TimePoint> UI::readDate(const std::string&) { return std::nullopt; }
bool UI::confirm(const std::string& p) { std::cout << p << " (y/n): "; std::string s; std::getline(std::cin, s); return !s.empty() && (s[0] == 'y' || s[0] == 'Y'); }

class JarvisApp {
public:
    void run() {
        UserState user(80, 20, 120, 95);
        Storage storage;
        DecisionEngine engine;
        UI::printDashboard(user, storage.tasks().size(), 0, 0);
        UI::displayTaskList(storage.tasks());
    }
};

// ============================================================================
// SECTION 7: RAYLIB GRAPHICAL INTERFACE (COMPACT 350-LINE ARCHITECTURE)
// ============================================================================

namespace gui {
    const Color CANVAS_BG        = { 248, 250, 252, 255 };
    const Color CARD_BG          = { 255, 255, 255, 255 };
    const Color SUBPANEL_BG      = { 241, 245, 249, 255 };
    const Color CARD_BORDER      = { 226, 232, 240, 255 };
    const Color TEXT_PRIMARY     = { 15, 23, 42, 255 };
    const Color TEXT_SECONDARY   = { 71, 85, 105, 255 };
    const Color TEXT_MUTED       = { 148, 163, 184, 255 };
    const Color TEXT_WHITE       = { 255, 255, 255, 255 };
    const Color BRAND_INDIGO     = { 79, 70, 229, 255 };
    const Color BRAND_HOVER      = { 67, 56, 202, 255 };
    const Color COLOR_GREEN      = { 16, 185, 129, 255 };
    const Color COLOR_GREEN_BG   = { 236, 253, 245, 255 };
    const Color COLOR_AMBER      = { 245, 158, 11, 255 };
    const Color COLOR_AMBER_BG   = { 254, 243, 199, 255 };
    const Color COLOR_RED        = { 239, 68, 68, 255 };
    const Color COLOR_RED_BG     = { 254, 242, 242, 255 };
    const Color HOVER_ROW        = { 241, 245, 254, 255 };

    struct { Font regSm{}, regLg{}, bldSm{}, bldLg{}; bool loaded = false; } fts;

    void InitFonts() {
        const char* rPaths[] = { "data/fonts/AppFont-Regular.ttf", "/System/Library/Fonts/Supplemental/Arial.ttf" };
        const char* bPaths[] = { "data/fonts/AppFont-Bold.ttf", "/System/Library/Fonts/Supplemental/Arial Bold.ttf" };
        std::string rp, bp;
        for (auto p : rPaths) if (std::filesystem::exists(p)) { rp = p; break; }
        for (auto p : bPaths) if (std::filesystem::exists(p)) { bp = p; break; }

        if (!rp.empty()) {
            fts.regSm = LoadFontEx(rp.c_str(), 24, nullptr, 250); GenTextureMipmaps(&fts.regSm.texture); SetTextureFilter(fts.regSm.texture, TEXTURE_FILTER_TRILINEAR);
            fts.regLg = LoadFontEx(rp.c_str(), 44, nullptr, 250); GenTextureMipmaps(&fts.regLg.texture); SetTextureFilter(fts.regLg.texture, TEXTURE_FILTER_TRILINEAR);
        }
        if (!bp.empty()) {
            fts.bldSm = LoadFontEx(bp.c_str(), 26, nullptr, 250); GenTextureMipmaps(&fts.bldSm.texture); SetTextureFilter(fts.bldSm.texture, TEXTURE_FILTER_TRILINEAR);
            fts.bldLg = LoadFontEx(bp.c_str(), 48, nullptr, 250); GenTextureMipmaps(&fts.bldLg.texture); SetTextureFilter(fts.bldLg.texture, TEXTURE_FILTER_TRILINEAR);
        }
        fts.loaded = true;
    }

    void TextR(const char* t, float x, float y, float sz, Color col) {
        if (fts.loaded) DrawTextEx(sz <= 15.0f ? fts.regSm : fts.regLg, t, { x, y }, sz, 0.4f, col);
        else DrawText(t, static_cast<int>(x), static_cast<int>(y), static_cast<int>(sz), col);
    }
    void TextB(const char* t, float x, float y, float sz, Color col) {
        if (fts.loaded) DrawTextEx(sz <= 15.0f ? fts.bldSm : fts.bldLg, t, { x, y }, sz, 0.4f, col);
        else DrawText(t, static_cast<int>(x), static_cast<int>(y), static_cast<int>(sz), col);
    }
    float MeasureB(const char* t, float sz) {
        return fts.loaded ? MeasureTextEx(sz <= 15.0f ? fts.bldSm : fts.bldLg, t, sz, 0.4f).x : MeasureText(t, static_cast<int>(sz));
    }

    void Card(Rectangle r, Color bg = CARD_BG, Color bdr = CARD_BORDER, float rnd = 0.035f, bool shd = true) {
        if (shd) {
            DrawRectangleRounded({ r.x, r.y + 3.0f, r.width, r.height }, rnd, 8, ColorAlpha({ 15, 23, 42, 255 }, 0.035f));
            DrawRectangleRounded({ r.x, r.y + 1.5f, r.width, r.height }, rnd, 8, ColorAlpha({ 15, 23, 42, 255 }, 0.045f));
        }
        DrawRectangleRounded(r, rnd, 8, bg);
        DrawRectangleRoundedLinesEx(r, rnd, 8, 1.1f, bdr);
    }

    bool Button(Rectangle r, const char* t, bool act, Color bg, Color fg = TEXT_PRIMARY, float sz = 12.0f, bool = false) {
        Vector2 m = GetMousePosition();
        bool h = CheckCollisionPointRec(m, r), p = h && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
        Color b = act ? (h ? BRAND_HOVER : BRAND_INDIGO) : (h ? SUBPANEL_BG : bg);
        Color f = act ? TEXT_WHITE : fg;
        Rectangle dr = p ? Rectangle{ r.x, r.y + 1.0f, r.width, r.height } : r;
        DrawRectangleRounded(dr, 0.16f, 6, b);
        DrawRectangleRoundedLinesEx(dr, 0.16f, 6, 1.0f, act ? BRAND_INDIGO : CARD_BORDER);
        float tw = MeasureB(t, sz);
        TextB(t, dr.x + (dr.width - tw) / 2.0f, dr.y + (dr.height - sz) / 2.0f - 1.0f, sz, f);
        return h && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    }

    void Pill(Rectangle r, const char* t, Color bg, Color fg, float sz = 11.0f) {
        DrawRectangleRounded(r, 0.45f, 6, bg);
        float tw = MeasureB(t, sz);
        TextB(t, r.x + (r.width - tw) / 2.0f, r.y + (r.height - sz) / 2.0f - 1.0f, sz, fg);
    }

    void Progress(Rectangle r, float pct, Color fill, Color bg = SUBPANEL_BG) {
        DrawRectangleRounded(r, 0.35f, 6, bg);
        DrawRectangleRoundedLinesEx(r, 0.35f, 6, 1.0f, CARD_BORDER);
        float p = std::clamp(pct, 0.0f, 100.0f);
        if (p > 0.0f) DrawRectangleRounded({ r.x + 2, r.y + 2, (r.width - 4) * (p / 100.0f), r.height - 4 }, 0.35f, 6, fill);
    }
}

void JarvisGUI::run(Storage& storage, UserState& userState, DecisionEngine& engine, bool testMode, int initialTab) {
    const int W = 1440, H = 900;
    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(W, H, "J.A.R.V.I.S. - Autonomous Decision & Telemetry Platform");
    SetTargetFPS(60);
    gui::InitFonts();

    int tab = std::clamp(initialTab, 0, 5), frameCount = 0;
    std::string notice = "Autonomous engine operational. Real-time telemetry synchronized.";
    EmailConfig emailCfg{ "aditya.kale@example.com", "smtp.gmail.com", 587, "", "", true };
    bool autoAlert = true, autoTelem = true, simActive = false;
    double lastScan = 0.0, lastTelem = 0.0, sessionStart = GetTime();
    std::set<int> alertedIds;
    std::string toast = ""; float toastTimer = 0.0f;
    int autoFired = 0;
    Recommendation simRec; std::string simDesc = "Baseline";
    SystemTelemetry telem = TelemetryService::sample(0, 0, 0.0);

    while (!WindowShouldClose()) {
        double curTime = GetTime(), sessMin = (curTime - sessionStart) / 60.0;
        auto alerts = AlertService::checkDeadlines(storage.tasks(), userState.currentTime());
        int overdue = 0, critical = 0, approaching = 0;
        for (const auto& a : alerts) { if (a.isOverdue) overdue++; else if (a.hoursLeft <= 24) critical++; else if (a.hoursLeft <= 72) approaching++; }

        // 1. Autonomous Realtime Hardware Telemetry (Every 3s)
        if (autoTelem && (curTime - lastTelem >= 3.0 || frameCount == 1)) {
            lastTelem = curTime;
            telem = TelemetryService::sample(critical, overdue, sessMin);
            userState.setBatteryPercent(telem.batteryPercent);
            userState.setEnergy(telem.inferredEnergy);
            userState.setStress(telem.inferredStress);
            userState.setAvailableTime(telem.inferredFocusWindow);
        }

        // 2. Autonomous Deadline Alert Engine (Every 30s)
        if (autoAlert && (curTime - lastScan >= 30.0 || frameCount == 5)) {
            lastScan = curTime;
            for (const auto& a : alerts) {
                if ((a.isOverdue || a.hoursLeft <= 24) && alertedIds.find(a.taskId) == alertedIds.end()) {
                    alertedIds.insert(a.taskId); autoFired++;
                    std::string err; AlertService::sendEmailAlert(emailCfg, a, &err);
                    toast = "[AUTO-ALERT] Desktop & Email alert sent for Task #" + std::to_string(a.taskId) + " (\"" + a.taskTitle + "\")";
                    toastTimer = 7.0f; notice = toast;
                }
            }
        }
        if (toastTimer > 0.0f) toastTimer -= GetFrameTime();

        Recommendation rec = engine.evaluate(storage.tasks(), userState);
        WorkloadReport wl = engine.analyzeWorkload(storage.tasks(), userState);
        double bRisk = std::clamp((userState.stress() * 0.6) + ((100 - userState.energy()) * 0.4), 0.0, 100.0);
        Vector2 mouse = GetMousePosition();

        BeginDrawing();
        ClearBackground(gui::CANVAS_BG);

        // Header Navigation Bar
        DrawRectangle(0, 0, W, 60, gui::CARD_BG);
        DrawLine(0, 60, W, 60, gui::CARD_BORDER);
        gui::TextB("J.A.R.V.I.S.", 22, 12, 22.0f, gui::BRAND_INDIGO);
        gui::TextB("ENTERPRISE DECISION PLATFORM", 22, 38, 9.5f, gui::TEXT_MUTED);

        const char* tabNames[] = { "Executive HUD", "Task Inventory", "Deadlines & Alerts", "What-If Simulator", "Bottlenecks", "Audit Trail" };
        for (int i = 0; i < 6; ++i) {
            if (gui::Button({ 260.0f + (i * 146.0f), 14.0f, 138.0f, 32.0f }, tabNames[i], tab == i, gui::CARD_BG, gui::TEXT_SECONDARY, 12.0f)) tab = i;
            if (i == 2 && (overdue + critical > 0)) gui::Pill({ 260.0f + (i * 146.0f) + 116.0f, 20.0f, 16.0f, 16.0f }, "!", gui::COLOR_RED, gui::TEXT_WHITE, 10.0f);
        }
        gui::Pill({ W - 116.0f, 17.0f, 96.0f, 26.0f }, "ONLINE", gui::COLOR_GREEN_BG, gui::COLOR_GREEN, 11.0f);

        // Alert Ribbon
        Rectangle ribRec = { 0, 60.0f, static_cast<float>(W), 34.0f };
        bool hasAlerts = (overdue + critical > 0);
        DrawRectangleRec(ribRec, hasAlerts ? gui::COLOR_RED_BG : gui::COLOR_GREEN_BG);
        DrawLine(0, 94, W, 94, hasAlerts ? gui::COLOR_RED : gui::COLOR_GREEN);
        gui::Pill({ 20.0f, 65.0f, 75.0f, 22.0f }, hasAlerts ? "URGENT" : "SAFE", hasAlerts ? gui::COLOR_RED : gui::COLOR_GREEN, gui::TEXT_WHITE, 10.0f);
        std::string ribTxt = hasAlerts ? ("Radar Notice: " + std::to_string(overdue + critical) + " urgent task(s) require action!")
                                       : "Workload stable. No critical task expirations within 24 hours.";
        gui::TextB(ribTxt.c_str(), 105, 69, 12.0f, hasAlerts ? gui::COLOR_RED : gui::COLOR_GREEN);
        int nextScan = std::max(0, static_cast<int>(30.0 - (curTime - lastScan)));
        gui::TextB(("[AUTO] " + std::to_string(nextScan) + "s | Sent: " + std::to_string(autoFired)).c_str(), W - 370.0f, 69.0f, 11.0f, hasAlerts ? gui::COLOR_RED : gui::COLOR_GREEN);
        if (gui::Button({ W - 230.0f, 64.0f, 210.0f, 26.0f }, "Broadcast Email & Desktop Alerts", false, hasAlerts ? gui::COLOR_RED : gui::COLOR_GREEN, gui::TEXT_WHITE, 11.0f)) {
            AlertService::broadcastAllAlerts(emailCfg, alerts, &notice);
        }

        // Left Sidebar: Realtime Telemetry
        float sX = 20.0f, sY = 106.0f, sW = 290.0f, sH = 760.0f;
        gui::Card({ sX, sY, sW, sH });
        gui::TextB("AUTONOMOUS TELEMETRY", sX + 14, sY + 14, 13.0f, gui::BRAND_INDIGO);
        gui::TextR("Indirect real-time hardware & state sensing", sX + 14, sY + 30, 10.5f, gui::TEXT_MUTED);
        DrawLine(sX + 14, sY + 44, sX + sW - 14, sY + 44, gui::CARD_BORDER);

        if (gui::Button({ sX + 14, sY + 52, sW - 28, 26.0f }, autoTelem ? "Telemetry: [AUTO-INFER ON]" : "Telemetry: [MANUAL]", false, autoTelem ? gui::COLOR_GREEN_BG : gui::SUBPANEL_BG, autoTelem ? gui::COLOR_GREEN : gui::TEXT_SECONDARY, 10.5f)) {
            autoTelem = !autoTelem;
        }

        auto DrawTelemRow = [&](float y, const char* label, int val, const char* sub, Color col, bool isTime = false) {
            gui::TextB(label, sX + 16, y, 11.5f, gui::TEXT_PRIMARY);
            gui::TextB((std::to_string(val) + (isTime ? " min" : "%")).c_str(), sX + sW - 70, y, 11.0f, col);
            gui::Progress({ sX + 16, y + 18, sW - 32, 8.0f }, isTime ? (val * 100.0f / 240.0f) : static_cast<float>(val), col);
            gui::TextR(sub, sX + 16, y + 30, 9.5f, gui::TEXT_MUTED);
        };

        std::string bSub = (telem.batteryMinutesLeft > 0 ? (std::to_string(telem.batteryMinutesLeft / 60) + "h " + std::to_string(telem.batteryMinutesLeft % 60) + "m rem | " + telem.batterySource) : telem.batterySource);
        DrawTelemRow(sY + 88, "Hardware Battery", userState.batteryPercent(), bSub.c_str(), userState.batteryPercent() >= 30 ? gui::COLOR_GREEN : gui::COLOR_RED);
        DrawTelemRow(sY + 142, "Inferred Stress", userState.stress(), telem.stressBasis.c_str(), userState.stress() <= 35 ? gui::COLOR_GREEN : (userState.stress() <= 65 ? gui::COLOR_AMBER : gui::COLOR_RED));
        DrawTelemRow(sY + 196, "Inferred Energy", userState.energy(), telem.energyBasis.c_str(), userState.energy() >= 65 ? gui::COLOR_GREEN : (userState.energy() >= 35 ? gui::COLOR_AMBER : gui::COLOR_RED));
        DrawTelemRow(sY + 250, "Available Focus", userState.availableTime(), ("Session: " + std::to_string(static_cast<int>(sessMin)) + "m").c_str(), gui::BRAND_INDIGO, true);

        if (gui::Button({ sX + 14, sY + 296, sW - 28, 24.0f }, "Rescan Hardware Sensors Now", false, gui::SUBPANEL_BG, gui::BRAND_INDIGO, 10.5f, true)) {
            telem = TelemetryService::sample(critical, overdue, sessMin);
            userState.setBatteryPercent(telem.batteryPercent); userState.setEnergy(telem.inferredEnergy);
            userState.setStress(telem.inferredStress); userState.setAvailableTime(telem.inferredFocusWindow);
            notice = "Hardware telemetry rescanned: Battery " + std::to_string(telem.batteryPercent) + "%, Load " + std::to_string(static_cast<int>(telem.cpuLoad1m * 10) / 10.0);
        }

        gui::TextB("BIOMETRIC INTERVENTIONS", sX + 16, sY + 332, 10.5f, gui::TEXT_MUTED);
        if (gui::Button({ sX + 14, sY + 348, 126.0f, 26.0f }, "+15m Break", false, gui::SUBPANEL_BG, gui::TEXT_PRIMARY, 10.5f, true)) {
            userState.setEnergy(std::min(100, userState.energy() + 15)); userState.setStress(std::max(0, userState.stress() - 10));
            sessionStart += 15.0 * 60.0; notice = "Logged 15m break. Stamina restored.";
        }
        if (gui::Button({ sX + 148, sY + 348, 126.0f, 26.0f }, "+Deep Focus", false, gui::SUBPANEL_BG, gui::TEXT_PRIMARY, 10.5f, true)) {
            userState.setEnergy(std::max(10, userState.energy() - 15)); userState.setStress(std::min(100, userState.stress() + 10));
            notice = "Logged deep focus session (energy depleted).";
        }

        // Burnout Monitor
        Rectangle bBox = { sX + 12, sY + 386, sW - 24, 180.0f };
        Color bCol = bRisk >= 70 ? gui::COLOR_RED : (bRisk >= 40 ? gui::COLOR_AMBER : gui::COLOR_GREEN);
        gui::Card(bBox, bRisk >= 70 ? gui::COLOR_RED_BG : (bRisk >= 40 ? gui::COLOR_AMBER_BG : gui::COLOR_GREEN_BG), bCol, 0.04f, true);
        gui::TextB("BURNOUT PREVENTION MONITOR", bBox.x + 12, bBox.y + 12, 11.0f, bCol);
        std::ostringstream bss; bss << std::fixed << std::setprecision(1) << bRisk << "%";
        gui::TextB(bss.str().c_str(), bBox.x + 12, bBox.y + 32, 24.0f, gui::TEXT_PRIMARY);
        gui::Pill({ bBox.x + bBox.width - 92, bBox.y + 36, 80.0f, 22.0f }, bRisk >= 70 ? "CRITICAL" : (bRisk >= 40 ? "ELEVATED" : "LOW"), bCol, gui::TEXT_WHITE, 10.0f);
        gui::Progress({ bBox.x + 12, bBox.y + 68, bBox.width - 24, 6.0f }, static_cast<float>(bRisk), bCol, gui::CARD_BG);
        gui::TextB("Advisory Recommendation:", bBox.x + 12, bBox.y + 84, 10.5f, gui::TEXT_MUTED);
        gui::TextR(bRisk >= 70 ? "High strain detected! Schedule a break immediately." : (bRisk >= 40 ? "Moderate strain. Avoid consecutive heavy tasks." : "Energy optimal. Excellent window for complex work."), bBox.x + 12, bBox.y + 100, 10.0f, gui::TEXT_SECONDARY);

        // Main Content Area
        float mX = 324.0f, mY = 106.0f, mW = W - mX - 20.0f, mH = 760.0f;

        if (tab == 0) { // Executive HUD
            float cW = (mW - 36.0f) / 4.0f;
            auto DrawKPI = [&](int idx, const char* title, std::string val, std::string sub, Color col, const char* badge, Color bBg) {
                Rectangle kr = { mX + idx * (cW + 12.0f), mY, cW, 92.0f };
                gui::Card(kr);
                DrawRectangle(kr.x, kr.y + 6, 4, kr.height - 12, col);
                gui::TextB(title, kr.x + 16, kr.y + 14, 11.0f, gui::TEXT_MUTED);
                gui::TextB(val.c_str(), kr.x + 16, kr.y + 32, 24.0f, gui::TEXT_PRIMARY);
                gui::TextR(sub.c_str(), kr.x + 16, kr.y + 66, 11.0f, col);
                gui::Pill({ kr.x + kr.width - 86, kr.y + 12, 74.0f, 20.0f }, badge, bBg, col, 9.5f);
            };
            DrawKPI(0, "BURNOUT RISK", std::to_string(static_cast<int>(bRisk)) + "%", bRisk < 40 ? "Optimal Zone" : "Elevated Risk", bCol, bRisk < 40 ? "LOW" : "ELEVATED", bRisk < 40 ? gui::COLOR_GREEN_BG : gui::COLOR_AMBER_BG);
            DrawKPI(1, "ACTIVE WORKLOAD", std::to_string(wl.totalPendingMinutes / 60) + "h " + std::to_string(wl.totalPendingMinutes % 60) + "m", std::to_string(userState.availableTime()) + "m available", gui::BRAND_INDIGO, wl.status == WorkloadStatus::OVERLOADED ? "OVERLOAD" : "BALANCED", gui::SUBPANEL_BG);
            DrawKPI(2, "URGENT DEADLINES", std::to_string(critical), "Due within 24h", critical > 0 ? gui::COLOR_RED : gui::COLOR_GREEN, critical > 0 ? "ACTION REQ" : "SAFE", critical > 0 ? gui::COLOR_RED_BG : gui::COLOR_GREEN_BG);
            DrawKPI(3, "DECISION SCORE", rec.topTask.task ? std::to_string(static_cast<int>(rec.topTask.score)) + ".0" : "N/A", "Multi-rule evaluated", gui::COLOR_GREEN, "ALIGNED", gui::COLOR_GREEN_BG);

            // Hero Recommendation Card
            Rectangle hRec = { mX, mY + 104.0f, mW, 320.0f };
            gui::Card(hRec);
            DrawRectangle(hRec.x, hRec.y + 10, 4, hRec.height - 20, gui::BRAND_INDIGO);
            gui::Pill({ mX + 24, hRec.y + 18, 140.0f, 22.0f }, "RECOMMENDED ACTION", gui::SUBPANEL_BG, gui::BRAND_INDIGO, 10.0f);

            if (rec.topTask.task) {
                gui::TextB(("#" + std::to_string(rec.topTask.task->id()) + "  " + rec.topTask.task->title()).c_str(), mX + 24, hRec.y + 48, 20.0f, gui::TEXT_PRIMARY);
                gui::Pill({ mX + 24, hRec.y + 80, 85.0f, 22.0f }, toString(rec.topTask.task->category()).c_str(), gui::SUBPANEL_BG, gui::TEXT_SECONDARY, 10.0f);
                gui::Pill({ mX + 115, hRec.y + 80, 70.0f, 22.0f }, toString(rec.topTask.task->priority()).c_str(), rec.topTask.task->priority() == Priority::HIGH ? gui::COLOR_RED_BG : gui::COLOR_AMBER_BG, rec.topTask.task->priority() == Priority::HIGH ? gui::COLOR_RED : gui::COLOR_AMBER, 10.0f);
                gui::Pill({ mX + 191, hRec.y + 80, 65.0f, 22.0f }, (std::to_string(rec.topTask.task->duration()) + " min").c_str(), gui::SUBPANEL_BG, gui::TEXT_SECONDARY, 10.0f);
                gui::Pill({ mX + 262, hRec.y + 80, 95.0f, 22.0f }, ("Energy: " + toString(rec.topTask.task->energyRequired())).c_str(), gui::SUBPANEL_BG, gui::BRAND_INDIGO, 10.0f);

                gui::TextB("Engine Alignment Score:", mX + 24, hRec.y + 112, 12.0f, gui::TEXT_MUTED);
                std::ostringstream sco; sco << std::fixed << std::setprecision(1) << rec.topTask.score << " / 100";
                gui::TextB(sco.str().c_str(), mX + 175, hRec.y + 112, 12.0f, gui::COLOR_GREEN);
                gui::Progress({ mX + 24, hRec.y + 130, mW - 48, 8.0f }, static_cast<float>(rec.topTask.score), gui::COLOR_GREEN);

                // 4 Breakdown Chips
                float chipW = (mW - 72.0f) / 4.0f;
                for (size_t ri = 0; ri < rec.topTask.breakdown.size() && ri < 4; ++ri) {
                    Rectangle cr = { mX + 24 + ri * (chipW + 8.0f), hRec.y + 148.0f, chipW, 46.0f };
                    gui::Card(cr, gui::SUBPANEL_BG, gui::CARD_BORDER, 0.04f, false);
                    gui::TextB(rec.topTask.breakdown[ri].first.c_str(), cr.x + 8, cr.y + 6, 10.0f, gui::TEXT_MUTED);
                    gui::TextB((std::to_string(static_cast<int>(rec.topTask.breakdown[ri].second)) + " pts").c_str(), cr.x + 8, cr.y + 20, 13.0f, gui::TEXT_PRIMARY);
                    gui::Progress({ cr.x + 8, cr.y + 37, cr.width - 16, 3.0f }, static_cast<float>(rec.topTask.breakdown[ri].second), gui::BRAND_INDIGO, gui::CARD_BG);
                }

                Rectangle expR = { mX + 24, hRec.y + 202.0f, mW - 48, 42.0f };
                gui::Card(expR, gui::SUBPANEL_BG, gui::CARD_BORDER, 0.04f, false);
                gui::TextB("Reasoning: ", expR.x + 10, expR.y + 12, 11.0f, gui::BRAND_INDIGO);
                gui::TextR(rec.reasoning.c_str(), expR.x + 80, expR.y + 12, 11.0f, gui::TEXT_SECONDARY);

                if (gui::Button({ mX + 24, hRec.y + 256.0f, 210.0f, 36.0f }, "Mark Complete & Log", false, gui::BRAND_INDIGO, gui::TEXT_WHITE, 12.0f, true)) {
                    auto nowT = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
                    std::tm tmv{};
#if defined(_WIN32)
                    localtime_s(&tmv, &nowT);
#else
                    localtime_r(&nowT, &tmv);
#endif
                    char b[32]; std::strftime(b, sizeof(b), "%Y-%m-%d %H:%M", &tmv);
                    storage.appendHistory({ b, rec.topTask.task->id(), rec.topTask.task->title(), rec.topTask.score, toString(rec.topTask.risk) });
                    storage.toggleComplete(rec.topTask.task->id());
                    notice = "Task #" + std::to_string(rec.topTask.task->id()) + " completed & logged to audit trail!";
                }
                if (gui::Button({ mX + 244, hRec.y + 256.0f, 200.0f, 36.0f }, "Send Deadline Email Alert", false, gui::SUBPANEL_BG, gui::BRAND_INDIGO, 12.0f)) {
                    DeadlineAlert da{ rec.topTask.task->id(), rec.topTask.task->title(), rec.topTask.task->priority(), 12, "Scheduled", "ACTIVE", false };
                    AlertService::sendEmailAlert(emailCfg, da, &notice);
                }
            }

            // Priority Queue Table
            float qY = hRec.y + hRec.height + 16.0f;
            Rectangle qRec = { mX, qY, mW, mH - (hRec.height + 120.0f) };
            gui::Card(qRec);
            gui::TextB("UPCOMING PRIORITY QUEUE", qRec.x + 20, qRec.y + 14, 12.0f, gui::BRAND_INDIGO);

            float ty = qRec.y + 42.0f;
            gui::TextB("ID", mX + 24, ty, 11.0f, gui::TEXT_MUTED);
            gui::TextB("TITLE", mX + 70, ty, 11.0f, gui::TEXT_MUTED);
            gui::TextB("CATEGORY", mX + 460, ty, 11.0f, gui::TEXT_MUTED);
            gui::TextB("PRIORITY", mX + 590, ty, 11.0f, gui::TEXT_MUTED);
            gui::TextB("SCORE", mX + 710, ty, 11.0f, gui::TEXT_MUTED);
            gui::TextB("ACTION", mX + 830, ty, 11.0f, gui::TEXT_MUTED);
            DrawLine(mX + 16, ty + 18, mX + mW - 16, ty + 18, gui::CARD_BORDER);

            ty += 26.0f;
            for (size_t i = 0; i < rec.alternatives.size() && i < 6; ++i) {
                const auto& st = rec.alternatives[i];
                Rectangle rowR = { mX + 14, ty, mW - 28, 28.0f };
                if (CheckCollisionPointRec(mouse, rowR)) DrawRectangleRounded(rowR, 0.15f, 4, gui::HOVER_ROW);
                gui::TextB(("#" + std::to_string(st.task->id())).c_str(), mX + 24, ty + 5, 11.0f, gui::BRAND_INDIGO);
                std::string ttl = st.task->title(); if (ttl.size() > 45) ttl = ttl.substr(0, 42) + "...";
                gui::TextB(ttl.c_str(), mX + 70, ty + 5, 12.0f, gui::TEXT_PRIMARY);
                gui::TextR(toString(st.task->category()).c_str(), mX + 460, ty + 5, 11.0f, gui::TEXT_SECONDARY);
                gui::Pill({ mX + 590, ty + 3, 65.0f, 20.0f }, toString(st.task->priority()).c_str(), st.task->priority() == Priority::HIGH ? gui::COLOR_RED_BG : gui::COLOR_AMBER_BG, st.task->priority() == Priority::HIGH ? gui::COLOR_RED : gui::COLOR_AMBER, 9.5f);
                std::ostringstream scs; scs << std::fixed << std::setprecision(1) << st.score;
                gui::TextB(scs.str().c_str(), mX + 710, ty + 5, 11.5f, gui::COLOR_GREEN);
                if (gui::Button({ mX + 830, ty + 2, 75.0f, 22.0f }, "Complete", false, gui::SUBPANEL_BG, gui::BRAND_INDIGO, 10.5f)) {
                    storage.toggleComplete(st.task->id());
                }
                ty += 32.0f;
            }
        } else if (tab == 1) { // Task Inventory
            Rectangle tRec = { mX, mY, mW, mH };
            gui::Card(tRec);
            gui::TextB("TASK INVENTORY & MANAGEMENT", mX + 24, mY + 18, 14.0f, gui::BRAND_INDIGO);
            if (gui::Button({ mX + mW - 160.0f, mY + 14.0f, 136.0f, 32.0f }, "+ Create Task", false, gui::BRAND_INDIGO, gui::TEXT_WHITE, 12.0f, true)) {
                storage.addTask(Task(storage.nextId(), "New Mission Milestone", TaskCategory::WORK, Priority::HIGH, 60, userState.currentTime() + std::chrono::hours(24), EnergyLevel::HIGH));
                notice = "Created new task milestone.";
            }
            float ty = mY + 64.0f;
            gui::TextB("ID", mX + 24, ty, 11.0f, gui::TEXT_MUTED);
            gui::TextB("TITLE", mX + 70, ty, 11.0f, gui::TEXT_MUTED);
            gui::TextB("CATEGORY", mX + 440, ty, 11.0f, gui::TEXT_MUTED);
            gui::TextB("PRIORITY", mX + 570, ty, 11.0f, gui::TEXT_MUTED);
            gui::TextB("STATUS", mX + 680, ty, 11.0f, gui::TEXT_MUTED);
            gui::TextB("ACTIONS", mX + 790, ty, 11.0f, gui::TEXT_MUTED);
            DrawLine(mX + 16, ty + 18, mX + mW - 16, ty + 18, gui::CARD_BORDER);

            ty += 26.0f;
            for (const auto& t : storage.tasks()) {
                Rectangle rowR = { mX + 14, ty, mW - 28, 28.0f };
                if (CheckCollisionPointRec(mouse, rowR)) DrawRectangleRounded(rowR, 0.15f, 4, gui::HOVER_ROW);
                gui::TextB(("#" + std::to_string(t.id())).c_str(), mX + 24, ty + 5, 11.0f, gui::BRAND_INDIGO);
                std::string ttl = t.title(); if (ttl.size() > 40) ttl = ttl.substr(0, 37) + "...";
                gui::TextB(ttl.c_str(), mX + 70, ty + 5, 12.0f, gui::TEXT_PRIMARY);
                gui::TextR(toString(t.category()).c_str(), mX + 440, ty + 5, 11.0f, gui::TEXT_SECONDARY);
                gui::Pill({ mX + 570, ty + 3, 65.0f, 20.0f }, toString(t.priority()).c_str(), t.priority() == Priority::HIGH ? gui::COLOR_RED_BG : gui::COLOR_AMBER_BG, t.priority() == Priority::HIGH ? gui::COLOR_RED : gui::COLOR_AMBER, 9.5f);
                gui::Pill({ mX + 680, ty + 3, 75.0f, 20.0f }, toString(t.status()).c_str(), t.status() == TaskStatus::COMPLETED ? gui::COLOR_GREEN_BG : gui::SUBPANEL_BG, t.status() == TaskStatus::COMPLETED ? gui::COLOR_GREEN : gui::TEXT_SECONDARY, 9.5f);
                if (t.status() != TaskStatus::COMPLETED && gui::Button({ mX + 790, ty + 2, 60.0f, 22.0f }, "Done", false, gui::SUBPANEL_BG, gui::COLOR_GREEN, 10.5f)) {
                    storage.toggleComplete(t.id());
                }
                if (gui::Button({ mX + 858, ty + 2, 60.0f, 22.0f }, "Alert", false, gui::SUBPANEL_BG, gui::BRAND_INDIGO, 10.5f)) {
                    DeadlineAlert da{ t.id(), t.title(), t.priority(), 8, "Scheduled", "MANUAL", false };
                    AlertService::sendEmailAlert(emailCfg, da, &notice);
                }
                ty += 32.0f;
            }
        } else if (tab == 2) { // Deadlines & Alerts
            Rectangle dRec = { mX, mY, mW, mH };
            gui::Card(dRec);
            gui::TextB("DEADLINES RADAR & AUTOMATED EMAIL DISPATCH", mX + 24, mY + 18, 14.0f, gui::BRAND_INDIGO);

            float cW = (mW - 48.0f) / 4.0f;
            auto DrawUrgentStat = [&](int idx, const char* label, int cnt, const char* sub, Color col, const char* pill) {
                Rectangle ur = { mX + 20 + idx * (cW + 8.0f), mY + 50.0f, cW, 84.0f };
                gui::Card(ur);
                DrawRectangle(ur.x, ur.y + 6, 4, ur.height - 12, col);
                gui::TextB(label, ur.x + 14, ur.y + 12, 10.5f, gui::TEXT_MUTED);
                gui::TextB(std::to_string(cnt).c_str(), ur.x + 14, ur.y + 28, 22.0f, gui::TEXT_PRIMARY);
                gui::TextR(sub, ur.x + 14, ur.y + 58, 10.0f, col);
                gui::Pill({ ur.x + ur.width - 65, ur.y + 12, 55.0f, 18.0f }, pill, gui::SUBPANEL_BG, col, 9.0f);
            };
            DrawUrgentStat(0, "OVERDUE", overdue, "Immediate action", gui::COLOR_RED, "EXPIRED");
            DrawUrgentStat(1, "CRITICAL (<24H)", critical, "High burnout risk", gui::COLOR_RED, "< 24H");
            DrawUrgentStat(2, "APPROACHING (<72H)", approaching, "Upcoming milestones", gui::COLOR_AMBER, "< 72H");
            DrawUrgentStat(3, "MONITORED TASKS", static_cast<int>(alerts.size()), "Deadlines active", gui::BRAND_INDIGO, "ACTIVE");

            Rectangle cfgR = { mX + 20, mY + 146.0f, mW - 40, 80.0f };
            gui::Card(cfgR, gui::SUBPANEL_BG, gui::CARD_BORDER, 0.03f, false);
            gui::TextB("NOTIFICATION DISPATCH CONFIGURATION", cfgR.x + 16, cfgR.y + 12, 11.0f, gui::BRAND_INDIGO);
            gui::TextB("Recipient:", cfgR.x + 16, cfgR.y + 36, 11.0f, gui::TEXT_MUTED);
            gui::TextB(emailCfg.recipientEmail.c_str(), cfgR.x + 90, cfgR.y + 36, 12.0f, gui::TEXT_PRIMARY);
            gui::Pill({ cfgR.x + 320, cfgR.y + 32, 160.0f, 24.0f }, "Mode: SIMULATED + PING", gui::CARD_BG, gui::TEXT_SECONDARY, 10.5f);
            if (gui::Button({ cfgR.x + cfgR.width - 240, cfgR.y + 26, 140.0f, 32.0f }, "Broadcast Alerts", false, gui::BRAND_INDIGO, gui::TEXT_WHITE, 11.0f, true)) {
                AlertService::broadcastAllAlerts(emailCfg, alerts, &notice);
            }
            if (gui::Button({ cfgR.x + cfgR.width - 90, cfgR.y + 26, 80.0f, 32.0f }, "Send Test", false, gui::CARD_BG, gui::BRAND_INDIGO, 11.0f)) {
                DeadlineAlert da{ 999, "Quarterly Strategy Review", Priority::HIGH, 8, "Today", "TEST", false };
                AlertService::sendEmailAlert(emailCfg, da, &notice);
            }

            float ty = cfgR.y + cfgR.height + 16.0f;
            gui::TextB("UPCOMING DEADLINES RADAR", mX + 24, ty, 12.0f, gui::BRAND_INDIGO);
            ty += 22.0f;
            gui::TextB("ID", mX + 24, ty, 11.0f, gui::TEXT_MUTED);
            gui::TextB("TASK TITLE", mX + 70, ty, 11.0f, gui::TEXT_MUTED);
            gui::TextB("PRIORITY", mX + 430, ty, 11.0f, gui::TEXT_MUTED);
            gui::TextB("COUNTDOWN", mX + 540, ty, 11.0f, gui::TEXT_MUTED);
            gui::TextB("DEADLINE DATE", mX + 680, ty, 11.0f, gui::TEXT_MUTED);
            gui::TextB("DISPATCH EMAIL", mX + 830, ty, 11.0f, gui::TEXT_MUTED);
            DrawLine(mX + 16, ty + 18, mX + mW - 16, ty + 18, gui::CARD_BORDER);

            ty += 26.0f;
            for (const auto& a : alerts) {
                Rectangle rowR = { mX + 14, ty, mW - 28, 28.0f };
                if (CheckCollisionPointRec(mouse, rowR)) DrawRectangleRounded(rowR, 0.15f, 4, gui::HOVER_ROW);
                if (a.isOverdue || a.hoursLeft <= 24) DrawRectangle(rowR.x, rowR.y + 4, 3, rowR.height - 8, gui::COLOR_RED);
                gui::TextB(("#" + std::to_string(a.taskId)).c_str(), mX + 24, ty + 5, 11.0f, gui::BRAND_INDIGO);
                std::string ttl = a.taskTitle; if (ttl.size() > 38) ttl = ttl.substr(0, 35) + "...";
                gui::TextB(ttl.c_str(), mX + 70, ty + 5, 12.0f, gui::TEXT_PRIMARY);
                gui::Pill({ mX + 430, ty + 3, 65.0f, 20.0f }, toString(a.priority).c_str(), a.priority == Priority::HIGH ? gui::COLOR_RED_BG : gui::COLOR_AMBER_BG, a.priority == Priority::HIGH ? gui::COLOR_RED : gui::COLOR_AMBER, 9.5f);
                gui::Pill({ mX + 540, ty + 3, 90.0f, 20.0f }, (std::to_string(a.hoursLeft) + "h remaining").c_str(), a.hoursLeft <= 24 ? gui::COLOR_RED_BG : gui::COLOR_AMBER_BG, a.hoursLeft <= 24 ? gui::COLOR_RED : gui::COLOR_AMBER, 9.5f);
                gui::TextR(a.deadlineFormatted.c_str(), mX + 680, ty + 5, 11.0f, gui::TEXT_SECONDARY);
                if (gui::Button({ mX + 830, ty + 2, 110.0f, 22.0f }, "Send Alert Email", false, gui::SUBPANEL_BG, gui::BRAND_INDIGO, 10.5f)) {
                    AlertService::sendEmailAlert(emailCfg, a, &notice);
                }
                ty += 32.0f;
            }
        } else if (tab == 3) { // What-If Simulator
            Rectangle sRec = { mX, mY, mW, mH };
            gui::Card(sRec);
            gui::TextB("WHAT-IF SCENARIO SIMULATOR", mX + 24, mY + 18, 14.0f, gui::BRAND_INDIGO);
            gui::TextR("Model schedule adjustments & evaluate projected alignment scores", mX + 24, mY + 36, 11.0f, gui::TEXT_MUTED);

            Rectangle actR = { mX + 20, mY + 64, mW - 40, 80.0f };
            gui::Card(actR, gui::SUBPANEL_BG, gui::CARD_BORDER, 0.03f, false);
            if (gui::Button({ actR.x + 16, actR.y + 24, 210.0f, 34.0f }, "Simulate Delaying Task #1 (+24h)", false, gui::CARD_BG, gui::BRAND_INDIGO, 11.0f, true)) {
                auto out = engine.simulateDelayTask(storage.tasks(), userState, 1, 24);
                simRec = out.recommendation; simDesc = "Pushed Task #1 deadline by +24 hours"; simActive = true;
            }
            if (gui::Button({ actR.x + 236, actR.y + 24, 220.0f, 34.0f }, "Simulate Completing Top Task", false, gui::CARD_BG, gui::COLOR_GREEN, 11.0f, true)) {
                if (rec.topTask.task) {
                    auto out = engine.simulateCompleteFirst(storage.tasks(), userState, rec.topTask.task->id());
                    simRec = out.recommendation; simDesc = "Completed Top Task #" + std::to_string(rec.topTask.task->id()); simActive = true;
                }
            }
            if (gui::Button({ actR.x + 466, actR.y + 24, 130.0f, 34.0f }, "Reset Baseline", false, gui::CARD_BG, gui::TEXT_MUTED, 11.0f)) simActive = false;

            float scW = (mW - 52.0f) / 2.0f;
            Rectangle lCard = { mX + 20, mY + 160.0f, scW, mH - 180.0f };
            gui::Card(lCard);
            gui::TextB("LIVE ENGINE BASELINE", lCard.x + 16, lCard.y + 16, 12.0f, gui::BRAND_INDIGO);
            if (rec.topTask.task) {
                gui::TextB(("Action: #" + std::to_string(rec.topTask.task->id()) + " " + rec.topTask.task->title()).c_str(), lCard.x + 16, lCard.y + 44, 13.0f, gui::TEXT_PRIMARY);
                std::ostringstream scs; scs << std::fixed << std::setprecision(1) << rec.topTask.score << " / 100";
                gui::TextB(("Alignment Score: " + scs.str()).c_str(), lCard.x + 16, lCard.y + 70, 12.0f, gui::COLOR_GREEN);
            }

            Rectangle rCard = { mX + 32 + scW, mY + 160.0f, scW, mH - 180.0f };
            gui::Card(rCard, simActive ? gui::SUBPANEL_BG : gui::CARD_BG);
            gui::TextB("SIMULATED OUTCOME", rCard.x + 16, rCard.y + 16, 12.0f, gui::BRAND_INDIGO);
            gui::TextR(simDesc.c_str(), rCard.x + 16, rCard.y + 34, 10.5f, gui::TEXT_MUTED);
            if (simActive && simRec.topTask.task) {
                gui::TextB(("Projected Action: #" + std::to_string(simRec.topTask.task->id()) + " " + simRec.topTask.task->title()).c_str(), rCard.x + 16, rCard.y + 58, 13.0f, gui::TEXT_PRIMARY);
                std::ostringstream scs; scs << std::fixed << std::setprecision(1) << simRec.topTask.score << " / 100";
                gui::TextB(("Projected Score: " + scs.str()).c_str(), rCard.x + 16, rCard.y + 84, 12.0f, gui::COLOR_GREEN);
            }
        } else if (tab == 4) { // Bottlenecks & Capacity
            Rectangle bCard = { mX, mY, mW, mH };
            gui::Card(bCard);
            gui::TextB("WORKLOAD CAPACITY & BOTTLENECK AUDIT", mX + 24, mY + 18, 14.0f, gui::BRAND_INDIGO);

            Rectangle capBox = { mX + 20, mY + 54, mW - 40, 90.0f };
            gui::Card(capBox, gui::SUBPANEL_BG, gui::CARD_BORDER, 0.03f, false);
            gui::TextB("CAPACITY UTILIZATION", capBox.x + 16, capBox.y + 14, 11.0f, gui::BRAND_INDIGO);
            float capPct = (userState.availableTime() > 0) ? (wl.totalPendingMinutes * 100.0f / userState.availableTime()) : 100.0f;
            gui::Progress({ capBox.x + 16, capBox.y + 36, capBox.width - 32, 8.0f }, capPct, capPct <= 100 ? gui::COLOR_GREEN : gui::COLOR_RED);
            gui::TextB(capPct <= 100 ? "Viable: All pending tasks fit within your declared available focus time." : "Capacity Deficit: Total pending workload exceeds available focus time!", capBox.x + 16, capBox.y + 54, 11.5f, capPct <= 100 ? gui::COLOR_GREEN : gui::COLOR_RED);

            auto conf = engine.detectConflicts(storage.tasks(), userState);
            float cy = capBox.y + capBox.height + 20.0f;
            gui::TextB("DEPENDENCY & DEADLINE CONFLICTS", mX + 24, cy, 12.0f, gui::BRAND_INDIGO);
            cy += 26.0f;
            if (conf.empty()) gui::TextR("No dependency deadlocks or timeline inversions detected. Workflow DAG is clean.", mX + 24, cy, 12.0f, gui::TEXT_SECONDARY);
            else for (const auto& c : conf) { gui::TextB(("[!] " + c.message).c_str(), mX + 24, cy, 11.5f, gui::COLOR_RED); cy += 24.0f; }
        } else if (tab == 5) { // Audit Trail
            Rectangle aCard = { mX, mY, mW, mH };
            gui::Card(aCard);
            gui::TextB("HISTORICAL DECISION AUDIT TRAIL", mX + 24, mY + 18, 14.0f, gui::BRAND_INDIGO);
            if (gui::Button({ mX + mW - 150.0f, mY + 14.0f, 130.0f, 30.0f }, "Export / Save State", false, gui::SUBPANEL_BG, gui::BRAND_INDIGO, 11.0f)) {
                storage.save(); notice = "Audit history & database saved to disk.";
            }

            auto hist = storage.loadHistory();
            float ty = mY + 60.0f;
            gui::TextB("TIMESTAMP", mX + 24, ty, 11.0f, gui::TEXT_MUTED);
            gui::TextB("TASK", mX + 170, ty, 11.0f, gui::TEXT_MUTED);
            gui::TextB("TITLE", mX + 240, ty, 11.0f, gui::TEXT_MUTED);
            gui::TextB("SCORE", mX + 660, ty, 11.0f, gui::TEXT_MUTED);
            gui::TextB("BURNOUT RISK", mX + 760, ty, 11.0f, gui::TEXT_MUTED);
            DrawLine(mX + 16, ty + 18, mX + mW - 16, ty + 18, gui::CARD_BORDER);

            ty += 24.0f;
            for (int hi = static_cast<int>(hist.size()) - 1; hi >= 0 && ty < mY + mH - 30; --hi) {
                const auto& h = hist[hi];
                Rectangle rowR = { mX + 14, ty, mW - 28, 26.0f };
                if (CheckCollisionPointRec(mouse, rowR)) DrawRectangleRounded(rowR, 0.15f, 4, gui::HOVER_ROW);
                gui::TextR(h.timestamp.c_str(), mX + 24, ty + 4, 11.0f, gui::TEXT_SECONDARY);
                gui::TextB(("#" + std::to_string(h.taskId)).c_str(), mX + 170, ty + 4, 11.0f, gui::BRAND_INDIGO);
                std::string ttl = h.title; if (ttl.size() > 44) ttl = ttl.substr(0, 41) + "...";
                gui::TextB(ttl.c_str(), mX + 240, ty + 4, 12.0f, gui::TEXT_PRIMARY);
                std::ostringstream scs; scs << std::fixed << std::setprecision(1) << h.score;
                gui::TextB(scs.str().c_str(), mX + 660, ty + 4, 11.0f, gui::COLOR_GREEN);
                gui::Pill({ mX + 760, ty + 2, 75.0f, 20.0f }, h.risk.c_str(), h.risk == "CRITICAL" ? gui::COLOR_RED_BG : gui::COLOR_GREEN_BG, h.risk == "CRITICAL" ? gui::COLOR_RED : gui::COLOR_GREEN, 9.5f);
                ty += 28.0f;
            }
        }

        // Footer Bar
        DrawRectangle(0, H - 24, W, 24, gui::CARD_BG);
        DrawLine(0, H - 24, W, H - 24, gui::CARD_BORDER);
        gui::TextR(("J.A.R.V.I.S. Enterprise v2.4  |  Storage: data/  |  " + notice).c_str(), 18, H - 17, 11.0f, gui::TEXT_SECONDARY);

        // Autonomous Floating Alert Toast Banner
        if (toastTimer > 0.0f) {
            float tw = 720.0f, th = 46.0f;
            Rectangle tr = { (W - tw) / 2.0f, 104.0f, tw, th };
            DrawRectangleRounded({ tr.x, tr.y + 4, tw, th }, 0.25f, 6, ColorAlpha({ 15, 23, 42, 255 }, 0.18f));
            DrawRectangleRounded(tr, 0.25f, 6, gui::COLOR_RED);
            gui::TextB("[AUTONOMOUS DEADLINE DISPATCH]", tr.x + 16, tr.y + 8, 11.0f, gui::TEXT_WHITE);
            gui::TextR(toast.c_str(), tr.x + 16, tr.y + 24, 11.5f, gui::TEXT_WHITE);
            if (gui::Button({ tr.x + tr.width - 28, tr.y + 12, 20, 20 }, "x", false, ColorAlpha(gui::TEXT_WHITE, 0.2f), gui::TEXT_WHITE, 11.0f)) toastTimer = 0.0f;
        }

        EndDrawing();
        if (testMode && ++frameCount >= 15) { TakeScreenshot("data/gui_preview.png"); break; }
    }
    CloseWindow();
}

} // namespace jarvis

// ============================================================================
// MAIN ENTRY POINT
// ============================================================================

int main(int argc, char* argv[]) {
    bool cliMode = false, testGui = false;
    int initialTab = 0;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--cli") cliMode = true;
        else if (arg == "--test-gui") testGui = true;
        else if (arg == "--tab" && i + 1 < argc) initialTab = std::stoi(argv[++i]);
    }

    if (cliMode) {
        jarvis::JarvisApp app;
        app.run();
        return 0;
    }

    jarvis::UserState userState(80, 20, 120, 95);
    jarvis::Storage storage;
    jarvis::DecisionEngine engine;
    jarvis::JarvisGUI::run(storage, userState, engine, testGui, initialTab);
    return 0;
}
