#pragma once

// ============================================================================
// J.A.R.V.I.S. - Decision Intelligence & Burnout Prevention Engine
// Unified Header (jarvis.hpp)
//
// Demonstrates Core OOP Principles:
// 1. Encapsulation        - Private data members with validated accessors/mutators
// 2. Abstraction          - Pure virtual 'Rule' base class defining policy interface
// 3. Inheritance          - 7 specialized concrete rule subclasses
// 4. Polymorphism         - Dynamic runtime dispatch via std::vector<std::unique_ptr<Rule>>
// 5. Composition          - DecisionEngine & JarvisApp coordinating cohesive objects
// 6. Operator Overloading - Custom stream insertion (<<) and equality (==) for Task
// 7. Graph Algorithms     - Cycle and dependency detection via DFS traversal
// ============================================================================

#include <algorithm>
#include <chrono>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

namespace jarvis {

using TimePoint = std::chrono::system_clock::time_point;

// ============================================================================
// SECTION 1: USER COGNITIVE & DEVICE STATE
// ============================================================================

class UserState {
private:
    int energy_;            // Cognitive/physical energy: 0 - 100%
    int stress_;            // Stress/fatigue level: 0 - 100%
    int availableTime_;     // Available focus block in minutes
    int batteryPercent_;    // Device/laptop battery: 0 - 100%
    TimePoint currentTime_; // Reference operational timestamp

public:
    UserState(int energy = 70,
              int stress = 25,
              int availableTime = 90,
              int batteryPercent = 100,
              TimePoint currentTime = std::chrono::system_clock::now());

    // Getters (Encapsulation)
    int energy() const { return energy_; }
    int stress() const { return stress_; }
    int availableTime() const { return availableTime_; }
    int batteryPercent() const { return batteryPercent_; }
    TimePoint currentTime() const { return currentTime_; }

    // Mutators with clamping/validation
    void setEnergy(int val) { energy_ = std::clamp(val, 0, 100); }
    void setStress(int val) { stress_ = std::clamp(val, 0, 100); }
    void setAvailableTime(int val) { availableTime_ = std::max(0, val); }
    void setBatteryPercent(int val) { batteryPercent_ = std::clamp(val, 0, 100); }
    void setCurrentTime(TimePoint tp) { currentTime_ = tp; }
};

// ============================================================================
// SECTION 2: TASK ENUMS, DATA MODEL & OPERATOR OVERLOADING
// ============================================================================

enum class Priority { LOW, MEDIUM, HIGH };
enum class EnergyLevel { LOW, MEDIUM, HIGH };
enum class TaskCategory { ACADEMIC, PERSONAL, WORK, EMERGENCY };
enum class TaskStatus { PENDING, COMPLETED };

// Enum string conversion helpers
std::string toString(Priority p);
Priority priorityFromString(const std::string& str);
double prioritySubScore(Priority priority);

std::string toString(EnergyLevel e);
EnergyLevel energyFromString(const std::string& str);

std::string toString(TaskCategory c);
TaskCategory categoryFromString(const std::string& str);

std::string toString(TaskStatus s);
TaskStatus statusFromString(const std::string& str);

class Task {
private:
    int id_;
    std::string title_;
    TaskCategory category_;
    Priority priority_;
    int durationMinutes_;
    std::optional<TimePoint> deadline_;
    EnergyLevel energyRequired_;
    bool requiresLaptop_;
    std::vector<int> dependsOn_;
    TaskStatus status_;

public:
    Task(int id,
         std::string title,
         TaskCategory category,
         Priority priority,
         int durationMinutes,
         std::optional<TimePoint> deadline = std::nullopt,
         EnergyLevel energyRequired = EnergyLevel::MEDIUM,
         bool requiresLaptop = false,
         std::vector<int> dependsOn = {},
         TaskStatus status = TaskStatus::PENDING);

    // Getters
    int id() const { return id_; }
    const std::string& title() const { return title_; }
    TaskCategory category() const { return category_; }
    Priority priority() const { return priority_; }
    int duration() const { return durationMinutes_; }
    const std::optional<TimePoint>& deadline() const { return deadline_; }
    EnergyLevel energyRequired() const { return energyRequired_; }
    bool requiresLaptop() const { return requiresLaptop_; }
    const std::vector<int>& dependsOn() const { return dependsOn_; }
    TaskStatus status() const { return status_; }

    // Mutators with domain invariant validation
    void setTitle(const std::string& title);
    void setCategory(TaskCategory c) { category_ = c; }
    void setPriority(Priority p) { priority_ = p; }
    void setDuration(int minutes);
    void setDeadline(std::optional<TimePoint> dl) { deadline_ = dl; }
    void setEnergyRequired(EnergyLevel e) { energyRequired_ = e; }
    void setRequiresLaptop(bool req) { requiresLaptop_ = req; }
    void setDependsOn(std::vector<int> deps) { dependsOn_ = std::move(deps); }

    void markCompleted() { status_ = TaskStatus::COMPLETED; }
    void reopen() { status_ = TaskStatus::PENDING; }
};

// Operator Overloading
bool operator==(const Task& a, const Task& b);
std::ostream& operator<<(std::ostream& os, const Task& task);

// ============================================================================
// SECTION 3: DECISION RULES & POLYMORPHISM (ABSTRACT BASE CLASS)
// ============================================================================

struct RuleResult {
    double scoreContribution = 0.0; // 0 - 100
    bool passed = true;
    bool blocking = false;          // True if hard prerequisite fails
    std::string explanation;
};

// Abstract Base Class (Abstraction)
class Rule {
public:
    virtual ~Rule() = default;
    virtual RuleResult evaluate(const Task& task, const UserState& state) const = 0;
    virtual std::string name() const = 0;
    virtual double defaultWeight() const = 0;
};

// 1. Deadline Urgency Rule
class DeadlineRule : public Rule {
public:
    RuleResult evaluate(const Task& task, const UserState& state) const override;
    std::string name() const override { return "Deadline Urgency"; }
    double defaultWeight() const override { return 0.25; }
    static double computeUrgency(const Task& task, const UserState& state, bool* overdue = nullptr);
};

// 2. Priority Level Rule
class PriorityRule : public Rule {
public:
    RuleResult evaluate(const Task& task, const UserState& state) const override;
    std::string name() const override { return "Priority Level"; }
    double defaultWeight() const override { return 0.15; }
};

// 3. Energy Matching & Burnout Prevention Rule
class EnergyRule : public Rule {
public:
    RuleResult evaluate(const Task& task, const UserState& state) const override;
    std::string name() const override { return "Energy Match"; }
    double defaultWeight() const override { return 0.20; }
};

// 4. Time Feasibility Rule
class TimeRule : public Rule {
public:
    RuleResult evaluate(const Task& task, const UserState& state) const override;
    std::string name() const override { return "Time Feasibility"; }
    double defaultWeight() const override { return 0.15; }
};

// 5. Hardware Battery Constraint Rule
class BatteryRule : public Rule {
public:
    RuleResult evaluate(const Task& task, const UserState& state) const override;
    std::string name() const override { return "Device Battery"; }
    double defaultWeight() const override { return 0.10; }
};

// 6. Emergency Factor Rule
class EmergencyRule : public Rule {
public:
    RuleResult evaluate(const Task& task, const UserState& state) const override;
    std::string name() const override { return "Emergency Factor"; }
    double defaultWeight() const override { return 0.15; }
};

// 7. Graph Dependency & Cycle Verification Rule (Gating)
class DependencyRule : public Rule {
private:
    const std::vector<Task>& allTasks_;
    static bool hasCycle(const std::vector<Task>& tasks, int startId);

public:
    explicit DependencyRule(const std::vector<Task>& allTasks);
    RuleResult evaluate(const Task& task, const UserState& state) const override;
    std::string name() const override { return "Prerequisites"; }
    double defaultWeight() const override { return 0.0; } // Gating rule
};

// ============================================================================
// SECTION 4: DECISION ENGINE & WHAT-IF SIMULATOR
// ============================================================================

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
private:
    std::vector<std::unique_ptr<Rule>> scoringRules_;
    TaskEvaluation evaluateSingle(const Task& task, const UserState& user) const;
    static bool tieBreaker(const TaskEvaluation& a, const TaskEvaluation& b);

public:
    DecisionEngine();

    Recommendation evaluate(const std::vector<Task>& allTasks, const UserState& user) const;
    std::vector<Conflict> detectConflicts(const std::vector<Task>& allTasks, const UserState& user) const;
    WorkloadReport analyzeWorkload(const std::vector<Task>& allTasks, const UserState& user) const;

    // What-If Simulation Scenarios
    SimulationOutcome simulateStateChange(const std::vector<Task>& tasks, const UserState& current, const UserState& simulated) const;
    SimulationOutcome simulateDelayTask(const std::vector<Task>& tasks, const UserState& current, int taskId, int delayHours) const;
    SimulationOutcome simulateCompleteFirst(const std::vector<Task>& tasks, const UserState& current, int taskId) const;
};

// ============================================================================
// SECTION 5: PERSISTENCE & STORAGE
// ============================================================================

struct HistoryRecord {
    std::string timestamp;
    int taskId;
    std::string title;
    double score;
    std::string risk;
};

class Storage {
private:
    std::string dataDir_;
    std::string tasksPath_;
    std::string historyPath_;
    std::vector<Task> tasks_;
    int nextId_ = 1;

    void ensureDirectory() const;

public:
    explicit Storage(std::string dataDir = "data");

    const std::vector<Task>& tasks() const { return tasks_; }
    std::vector<Task>& mutableTasks() { return tasks_; }

    void addTask(Task task);
    bool updateTask(int id, Task updated);
    bool deleteTask(int id);
    bool toggleComplete(int id);
    const Task* findById(int id) const;
    Task* findByIdMutable(int id);
    std::vector<const Task*> searchByKeyword(const std::string& query) const;

    int nextId() const { return nextId_; }

    void load();
    void save() const;
    void appendHistory(const HistoryRecord& record) const;
    std::vector<HistoryRecord> loadHistory() const;
};

// ============================================================================
// SECTION 6: DEADLINE & EMAIL ALERT SYSTEM
// ============================================================================

struct DeadlineAlert {
    int taskId = 0;
    std::string taskTitle;
    Priority priority = Priority::LOW;
    int hoursLeft = 0;
    std::string deadlineFormatted;
    std::string urgencyLevel; // "OVERDUE", "CRITICAL (<24h)", "APPROACHING (<72h)"
    bool isOverdue = false;
};

struct EmailConfig {
    std::string recipientEmail = "aditya.kale@example.com";
    std::string smtpServer = "smtp.gmail.com";
    int smtpPort = 587;
    std::string smtpUser = "";
    std::string smtpPassword = "";
    bool simulationMode = true; // Safe enterprise simulation mode with desktop notifications & logs
};

struct AlertLogRecord {
    std::string timestamp;
    std::string alertType;
    int taskId;
    std::string recipient;
    std::string status;
    std::string message;
};

class AlertService {
public:
    static std::vector<DeadlineAlert> checkDeadlines(const std::vector<Task>& tasks, TimePoint now);
    static bool sendEmailAlert(const EmailConfig& config, const DeadlineAlert& alert, std::string* errorOut = nullptr);
    static int broadcastAllAlerts(const EmailConfig& config, const std::vector<DeadlineAlert>& alerts, std::string* statusOut = nullptr);
    static void sendDesktopNotification(const std::string& title, const std::string& message);
    static void logAlert(const AlertLogRecord& record);
    static std::vector<AlertLogRecord> loadAlertLogs();
};

struct SystemTelemetry {
    int batteryPercent = 100;
    bool isCharging = false;
    bool onBattery = false;
    int batteryMinutesLeft = -1;
    double cpuLoad1m = 0.0;
    int inferredEnergy = 80;
    int inferredStress = 20;
    int inferredFocusWindow = 120;
    std::string batterySource = "AC Adapter";
    std::string stressBasis = "";
    std::string energyBasis = "";
};

class TelemetryService {
public:
    static SystemTelemetry sample(int urgentDeadlineCount, int overdueCount, double sessionMinutes);
};

// ============================================================================
// SECTION 7: HUMAN-CENTRIC TERMINAL UI
// ============================================================================

namespace ansi {
    const std::string RESET   = "\033[0m";
    const std::string BOLD    = "\033[1m";
    const std::string DIM     = "\033[90m";
    const std::string C_RED   = "\033[31m";
    const std::string C_GREEN = "\033[32m";
    const std::string C_YELLOW= "\033[33m";
    const std::string C_BLUE  = "\033[34m";
    const std::string C_MAGENTA= "\033[35m";
    const std::string C_CYAN  = "\033[36m";
    const std::string C_WHITE = "\033[37m";
}

class UI {
private:
    static std::string visualMeter(int percent, int width = 10, bool invertColors = false);
    static std::string formatDate(TimePoint tp);

public:
    static void clearScreen();
    static void pause(const std::string& prompt = "Press [Enter] to return to Main Dashboard...");

    static void printEmpathyGreeting(const UserState& state);
    static void printHeader(const std::string& title);
    static void printDashboard(const UserState& state, std::size_t taskCount, int urgentCount, int conflictCount);
    static void printMainMenu();

    static void displayTaskList(const std::vector<Task>& tasks);
    static void displayRecommendation(const Recommendation& rec);
    static void displayConflicts(const std::vector<Conflict>& conflicts);
    static void displayWorkload(const WorkloadReport& report);
    static void displaySimulationComparison(const SimulationOutcome& outcome);
    static void displayHistory(const std::vector<HistoryRecord>& history);

    static int readInt(const std::string& prompt, int min, int max);
    static std::string readString(const std::string& prompt, bool allowEmpty = false);
    static std::optional<TimePoint> readDate(const std::string& prompt);
    static bool confirm(const std::string& prompt);
};

// ============================================================================
// SECTION 8: RAYLIB GRAPHICAL USER INTERFACE (JarvisGUI)
// ============================================================================

class JarvisGUI {
public:
    static void run(Storage& storage, UserState& userState, DecisionEngine& engine, bool testMode = false, int initialTab = 0);
};

} // namespace jarvis
