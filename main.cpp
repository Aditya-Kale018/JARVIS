#include <iostream>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <memory>
#include <algorithm>
#include <iomanip>

namespace jarvis {

// ============================================================================
// 1. Enums and Conversion Utilities
// ============================================================================

enum class Priority { LOW, MEDIUM, HIGH };
enum class EnergyLevel { LOW, MEDIUM, HIGH };
enum class TaskStatus { PENDING, COMPLETED };

inline std::string toString(Priority p) {
    switch (p) {
        case Priority::LOW: return "LOW";
        case Priority::MEDIUM: return "MEDIUM";
        case Priority::HIGH: return "HIGH";
    }
    return "LOW";
}

inline Priority priorityFromString(const std::string& str) {
    if (str == "HIGH") return Priority::HIGH;
    if (str == "MEDIUM") return Priority::MEDIUM;
    return Priority::LOW;
}

inline std::string toString(EnergyLevel e) {
    switch (e) {
        case EnergyLevel::LOW: return "LOW";
        case EnergyLevel::MEDIUM: return "MEDIUM";
        case EnergyLevel::HIGH: return "HIGH";
    }
    return "LOW";
}

inline EnergyLevel energyFromString(const std::string& str) {
    if (str == "HIGH") return EnergyLevel::HIGH;
    if (str == "MEDIUM") return EnergyLevel::MEDIUM;
    return EnergyLevel::LOW;
}

inline std::string toString(TaskStatus s) {
    return (s == TaskStatus::COMPLETED) ? "COMPLETED" : "PENDING";
}

inline TaskStatus statusFromString(const std::string& str) {
    return (str == "COMPLETED") ? TaskStatus::COMPLETED : TaskStatus::PENDING;
}

// ============================================================================
// 2. Core Entities (Encapsulation)
// ============================================================================

class UserState {
private:
    int energy_;         // 0 - 100%
    int availableTime_;  // in minutes
    int stress_;         // 0 - 100%

public:
    UserState(int energy = 70, int availableTime = 60, int stress = 30)
        : energy_(std::clamp(energy, 0, 100)),
          availableTime_(std::max(0, availableTime)),
          stress_(std::clamp(stress, 0, 100)) {}

    int energy() const { return energy_; }
    int availableTime() const { return availableTime_; }
    int stress() const { return stress_; }

    void setEnergy(int val) { energy_ = std::clamp(val, 0, 100); }
    void setAvailableTime(int val) { availableTime_ = std::max(0, val); }
    void setStress(int val) { stress_ = std::clamp(val, 0, 100); }
};

class Task {
private:
    int id_;
    std::string title_;
    Priority priority_;
    int durationMinutes_;
    EnergyLevel energyRequired_;
    TaskStatus status_;

public:
    Task(int id, std::string title, Priority priority, int duration,
         EnergyLevel energyReq, TaskStatus status = TaskStatus::PENDING)
        : id_(id),
          title_(std::move(title)),
          priority_(priority),
          durationMinutes_(std::max(1, duration)),
          energyRequired_(energyReq),
          status_(status) {}

    int id() const { return id_; }
    const std::string& title() const { return title_; }
    Priority priority() const { return priority_; }
    int duration() const { return durationMinutes_; }
    EnergyLevel energyRequired() const { return energyRequired_; }
    TaskStatus status() const { return status_; }

    void markCompleted() { status_ = TaskStatus::COMPLETED; }
    void reopen() { status_ = TaskStatus::PENDING; }
};

// ============================================================================
// 3. Rule-Based Decision Engine (Abstraction & Runtime Polymorphism)
// ============================================================================

class Rule {
public:
    virtual ~Rule() = default;
    virtual double evaluate(const Task& task, const UserState& user) const = 0;
    virtual std::string name() const = 0;
};

// Priority Rule: Higher priority tasks get higher points (weight 35%)
class PriorityRule : public Rule {
public:
    std::string name() const override { return "Priority"; }
    double evaluate(const Task& task, const UserState& /*user*/) const override {
        switch (task.priority()) {
            case Priority::HIGH: return 100.0;
            case Priority::MEDIUM: return 60.0;
            case Priority::LOW: return 30.0;
        }
        return 30.0;
    }
};

// Energy Rule: Checks if user's energy matches task requirements (weight 35%)
class EnergyRule : public Rule {
public:
    std::string name() const override { return "Energy Match"; }
    double evaluate(const Task& task, const UserState& user) const override {
        int userTier = (user.energy() <= 33) ? 1 : (user.energy() <= 66 ? 2 : 3);
        int taskTier = (task.energyRequired() == EnergyLevel::LOW) ? 1 :
                       (task.energyRequired() == EnergyLevel::MEDIUM ? 2 : 3);

        if (userTier >= taskTier) return 100.0; // Comfortably met
        if (taskTier - userTier == 1) return 50.0; // Slightly tired
        return 10.0; // Exhausted for this task
    }
};

// Time Rule: Checks if task fits within available time (weight 30%)
class TimeRule : public Rule {
public:
    std::string name() const override { return "Time Feasibility"; }
    double evaluate(const Task& task, const UserState& user) const override {
        if (task.duration() <= user.availableTime()) return 100.0;
        int overtime = task.duration() - user.availableTime();
        return std::max(0.0, 100.0 - (overtime * 2.0));
    }
};

class DecisionEngine {
private:
    std::vector<std::unique_ptr<Rule>> rules_;

public:
    DecisionEngine() {
        rules_.push_back(std::make_unique<PriorityRule>());
        rules_.push_back(std::make_unique<EnergyRule>());
        rules_.push_back(std::make_unique<TimeRule>());
    }

    struct Recommendation {
        const Task* task = nullptr;
        double score = 0.0;
        std::vector<std::pair<std::string, double>> breakdown;
    };

    Recommendation recommend(const std::vector<Task>& tasks, const UserState& user) const {
        Recommendation best;
        double weights[3] = {0.35, 0.35, 0.30}; // Priority, Energy, Time

        for (const auto& task : tasks) {
            if (task.status() != TaskStatus::PENDING) continue;

            double totalScore = 0.0;
            std::vector<std::pair<std::string, double>> currentBreakdown;

            for (std::size_t i = 0; i < rules_.size(); ++i) {
                double subScore = rules_[i]->evaluate(task, user);
                totalScore += subScore * weights[i];
                currentBreakdown.push_back({rules_[i]->name(), subScore});
            }

            if (totalScore > best.score || best.task == nullptr) {
                best.score = totalScore;
                best.task = &task;
                best.breakdown = currentBreakdown;
            }
        }
        return best;
    }
};

// ============================================================================
// 4. Task Management and Persistence (Composition)
// ============================================================================

class TaskManager {
private:
    std::vector<Task> tasks_;
    std::string filepath_;
    int nextId_ = 1;

public:
    explicit TaskManager(std::string filepath = "data/tasks.csv")
        : filepath_(std::move(filepath)) {
        load();
    }

    const std::vector<Task>& tasks() const { return tasks_; }

    void addTask(const std::string& title, Priority priority, int duration, EnergyLevel energy) {
        tasks_.emplace_back(nextId_++, title, priority, duration, energy, TaskStatus::PENDING);
        save();
    }

    bool markCompleted(int id) {
        for (auto& task : tasks_) {
            if (task.id() == id) {
                task.markCompleted();
                save();
                return true;
            }
        }
        return false;
    }

    void load() {
        tasks_.clear();
        std::ifstream in(filepath_);
        if (!in.is_open()) return;

        std::string line;
        bool isHeader = true;
        while (std::getline(in, line)) {
            if (line.empty()) continue;
            if (isHeader) { isHeader = false; continue; }

            std::stringstream ss(line);
            std::string idStr, title, priStr, durStr, engStr, stStr;
            if (std::getline(ss, idStr, ',') &&
                std::getline(ss, title, ',') &&
                std::getline(ss, priStr, ',') &&
                std::getline(ss, durStr, ',') &&
                std::getline(ss, engStr, ',') &&
                std::getline(ss, stStr, ',')) {
                try {
                    int id = std::stoi(idStr);
                    int dur = std::stoi(durStr);
                    tasks_.emplace_back(id, title, priorityFromString(priStr),
                                       dur, energyFromString(engStr), statusFromString(stStr));
                    nextId_ = std::max(nextId_, id + 1);
                } catch (...) {}
            }
        }
    }

    void save() const {
        std::ofstream out(filepath_, std::ios::trunc);
        if (!out.is_open()) return;
        out << "id,title,priority,duration,energy,status\n";
        for (const auto& t : tasks_) {
            out << t.id() << ","
                << t.title() << ","
                << toString(t.priority()) << ","
                << t.duration() << ","
                << toString(t.energyRequired()) << ","
                << toString(t.status()) << "\n";
        }
    }
};

// ============================================================================
// 5. Interactive Application (JarvisApp)
// ============================================================================

class JarvisApp {
private:
    UserState userState_;
    TaskManager taskManager_;
    DecisionEngine engine_;
    bool running_ = true;

public:
    JarvisApp() : userState_(75, 90, 20), taskManager_("data/tasks.csv") {}

    void run() {
        while (running_) {
            std::cout << "\n==========================================================\n";
            std::cout << " J.A.R.V.I.S. - Decision Intelligence Assistant\n";
            std::cout << "==========================================================\n";
            std::cout << " Energy: " << userState_.energy() << "% | "
                      << " Available Time: " << userState_.availableTime() << " min | "
                      << " Stress: " << userState_.stress() << "%\n";
            std::cout << "----------------------------------------------------------\n";
            std::cout << " [1] View Tasks\n"
                      << " [2] Add Task\n"
                      << " [3] Update Energy & Available Time\n"
                      << " [4] Ask JARVIS: What should I do right now?\n"
                      << " [5] Mark Task Completed\n"
                      << " [6] Exit\n";
            std::cout << "----------------------------------------------------------\n";
            std::cout << "Enter choice: ";

            int choice;
            if (!(std::cin >> choice)) {
                std::cin.clear();
                std::string dummy;
                std::cin >> dummy;
                continue;
            }

            switch (choice) {
                case 1: showTasks(); break;
                case 2: addNewTask(); break;
                case 3: updateState(); break;
                case 4: askJarvis(); break;
                case 5: completeTask(); break;
                case 6:
                default:
                    std::cout << "[OK] Goodbye! Your tasks are saved.\n";
                    running_ = false;
                    break;
            }
        }
    }

private:
    void showTasks() const {
        std::cout << "\n--- Current Tasks ---\n";
        if (taskManager_.tasks().empty()) {
            std::cout << "(No tasks found. Add one!)\n";
            return;
        }
        for (const auto& t : taskManager_.tasks()) {
            std::cout << "#" << t.id() << " [" << toString(t.status()) << "] "
                      << t.title() << " | " << toString(t.priority()) << " Priority | "
                      << t.duration() << " min | Energy Req: " << toString(t.energyRequired()) << "\n";
        }
    }

    void addNewTask() {
        std::cout << "\n--- Add New Task ---\n";
        std::cin.ignore();
        std::cout << "Title: ";
        std::string title;
        std::getline(std::cin, title);
        if (title.empty()) {
            std::cout << "[WARN] Title cannot be empty.\n";
            return;
        }

        std::cout << "Priority (1: LOW, 2: MEDIUM, 3: HIGH): ";
        int pChoice = 2;
        std::cin >> pChoice;
        Priority pri = (pChoice == 3) ? Priority::HIGH : (pChoice == 1 ? Priority::LOW : Priority::MEDIUM);

        std::cout << "Duration (minutes): ";
        int dur = 30;
        std::cin >> dur;

        std::cout << "Energy Required (1: LOW, 2: MEDIUM, 3: HIGH): ";
        int eChoice = 2;
        std::cin >> eChoice;
        EnergyLevel eng = (eChoice == 3) ? EnergyLevel::HIGH : (eChoice == 1 ? EnergyLevel::LOW : EnergyLevel::MEDIUM);

        taskManager_.addTask(title, pri, dur, eng);
        std::cout << "[OK] Task added successfully!\n";
    }

    void updateState() {
        std::cout << "\n--- Update State ---\n";
        int e, t, s;
        std::cout << "Enter current energy (0-100): ";
        std::cin >> e;
        std::cout << "Enter available time (minutes): ";
        std::cin >> t;
        std::cout << "Enter stress level (0-100): ";
        std::cin >> s;

        userState_.setEnergy(e);
        userState_.setAvailableTime(t);
        userState_.setStress(s);
        std::cout << "[OK] State updated!\n";
    }

    void askJarvis() const {
        std::cout << "\n--- J.A.R.V.I.S. Recommendation ---\n";
        auto rec = engine_.recommend(taskManager_.tasks(), userState_);
        if (!rec.task) {
            std::cout << "No pending tasks found to recommend!\n";
            return;
        }

        std::cout << ">> Recommended Task : " << rec.task->title() << "\n";
        std::cout << ">> Total Score      : " << std::fixed << std::setprecision(1) << rec.score << " / 100\n";
        std::cout << ">> Score Breakdown:\n";
        for (const auto& [ruleName, score] : rec.breakdown) {
            std::cout << "   - " << std::left << std::setw(18) << ruleName << ": " << score << "/100\n";
        }
    }

    void completeTask() {
        std::cout << "\nEnter Task ID to mark completed: ";
        int id;
        std::cin >> id;
        if (taskManager_.markCompleted(id)) {
            std::cout << "[OK] Task #" << id << " marked COMPLETED!\n";
        } else {
            std::cout << "[ERROR] Task ID not found.\n";
        }
    }
};

} // namespace jarvis

int main() {
    jarvis::JarvisApp app;
    app.run();
    return 0;
}
