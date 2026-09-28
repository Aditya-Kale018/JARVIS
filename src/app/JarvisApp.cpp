#include "app/JarvisApp.hpp"

#include <algorithm>
#include <iostream>

#include "core/Exceptions.hpp"
#include "engine/BalancedStrategy.hpp"
#include "engine/DeadlineFocusedStrategy.hpp"
#include "engine/DependencyRule.hpp"

namespace jarvis {

namespace {
// Structural data-integrity check run once at load time (PRD §37/§46: circular
// dependency should raise DependencyException "on load"). This is distinct
// from DecisionEngine's runtime eligibility gate, which soft-blocks
// individual recommendations without throwing — throwing here would be
// inappropriate for routine per-recommendation flow, but a corrupted/edited
// data file with a real cycle is exactly the "structural data error, not a
// normal control-flow case" §37 reserves exceptions for.
void checkForCircularDependencies(const std::vector<Task>& tasks) {
    DependencyRule rule(tasks);
    for (const Task& task : tasks) {
        RuleResult result = rule.evaluate(task, UserState(0, 0, 0, 0, std::chrono::system_clock::now()));
        if (result.blocking && result.explanation.find("Circular") != std::string::npos) {
            throw DependencyException("Circular dependency detected involving task #" +
                                       std::to_string(task.id()) + " (" + task.title() + ").");
        }
    }
}
} // namespace

JarvisApp::JarvisApp(std::string dataDirectory)
    : dataDir_(std::move(dataDirectory)),
      tasksPath_(dataDir_ + "/tasks.csv"),
      userStatePath_(dataDir_ + "/user_state.txt"),
      historyPath_(dataDir_ + "/history.csv"),
      settingsPath_(dataDir_ + "/settings.txt"),
      console_(inputHandler_),
      user_("Local User") {}

void JarvisApp::applyStrategyFromSettings() {
    if (user_.settings().strategyName == "DeadlineFocused") {
        engine_.setStrategy(std::make_unique<DeadlineFocusedStrategy>());
    } else {
        engine_.setStrategy(std::make_unique<BalancedStrategy>());
    }
}

void JarvisApp::loadAll() {
    fileManager_.ensureDataDirectory(dataDir_);

    Settings settings = fileManager_.loadSettings(settingsPath_);
    user_.settings() = settings;
    applyStrategyFromSettings();

    UserState state = fileManager_.loadUserState(userStatePath_);
    user_.setState(state);

    int skipped = 0;
    std::vector<Task> tasks = fileManager_.loadTasks(tasksPath_, 1, &skipped);
    int nextId = 1;
    for (const auto& t : tasks) nextId = std::max(nextId, t.id() + 1);
    try {
        checkForCircularDependencies(tasks);
    } catch (const DependencyException& e) {
        // Reliability requirement (PRD §49): load failures degrade to a
        // warning, never a crash. The affected tasks remain loaded and will
        // continue to be hard-blocked at recommendation time by
        // ConflictDetector, so nothing unsafe is left unguarded.
        console_.printMessage("WARN", std::string(e.what()) + " It will be excluded from recommendations until fixed.");
    }
    user_.taskManager().replaceAll(std::move(tasks), nextId);
    if (skipped > 0) {
        console_.printMessage("WARN", "Skipped " + std::to_string(skipped) + " corrupted task record(s).");
    }

    historyManager_.loadAll(fileManager_.loadHistory(historyPath_));
}

void JarvisApp::saveTasksAndState() {
    fileManager_.saveTasks(tasksPath_, user_.taskManager().raw());
    if (user_.hasState()) {
        fileManager_.saveUserState(userStatePath_, user_.state());
    }
}

DecisionResult JarvisApp::evaluateNow() const {
    static const UserState kFallback(0, 0, 0, 0, std::chrono::system_clock::now());
    const UserState& state = user_.hasState() ? user_.state() : kFallback;
    return engine_.evaluate(user_.taskManager().raw(), state);
}

void JarvisApp::run() {
    loadAll();

    while (running_) {
        std::size_t taskCount = user_.taskManager().size();
        int urgent = 0, highRisk = 0;
        if (user_.hasState()) {
            DecisionResult result = evaluateNow();
            for (const auto& eval : result.rankedEligible) {
                if (eval.ruleResults[0].scoreContribution >= 80.0) ++urgent;
                if (eval.risk == RiskLevel::HIGH || eval.risk == RiskLevel::CRITICAL) ++highRisk;
            }
        }
        console_.showDashboard(user_.hasState() ? &user_.state() : nullptr, taskCount, urgent, highRisk);
        console_.showMainMenu();
        int choice = console_.readMenuChoice(1, 9);

        switch (choice) {
            case 1: handleManageTasks(); break;
            case 2: handleUpdateState(); break;
            case 3: handleAskJarvis(); break;
            case 4: handleWorkloadAnalysis(); break;
            case 5: handleConflictAnalysis(); break;
            case 6: handleWhatIf(); break;
            case 7: handleHistory(); break;
            case 8: handleSettings(); break;
            case 9:
            default:
                saveTasksAndState();
                console_.printMessage("OK", "All data saved. Goodbye.");
                running_ = false;
                break;
        }
        std::cout << "\n";
    }
}

void JarvisApp::handleManageTasks() {
    std::cout << "-- Manage Tasks --\n"
                 "[1] Add [2] Edit [3] Delete [4] Complete/Reopen [5] Search\n"
                 "[6] List All [7] Filter [8] Sort [9] Back\n";
    int choice = console_.readMenuChoice(1, 9);
    switch (choice) {
        case 1: handleAddTask(); break;
        case 2: handleEditTask(); break;
        case 3: handleDeleteTask(); break;
        case 4: handleCompleteReopen(); break;
        case 5: handleSearchTasks(); break;
        case 6: handleListTasks(); break;
        case 7: handleFilterTasks(); break;
        case 8: handleSortTasks(); break;
        default: break;
    }
}

void JarvisApp::handleFilterTasks() {
    std::cout << "[1] By Category [2] By Status\n";
    int choice = console_.readMenuChoice(1, 2);
    if (choice == 1) {
        auto cat = inputHandler_.readCategory("Category (ACADEMIC/PERSONAL/WORK/EMERGENCY): ");
        if (!cat) return;
        console_.renderTaskList(user_.taskManager().filterByCategory(*cat));
    } else {
        std::cout << "[1] PENDING [2] COMPLETED [3] BLOCKED\n";
        int s = console_.readMenuChoice(1, 3);
        TaskStatus status = s == 1 ? TaskStatus::PENDING : s == 2 ? TaskStatus::COMPLETED : TaskStatus::BLOCKED;
        console_.renderTaskList(user_.taskManager().filterByStatus(status));
    }
}

void JarvisApp::handleSortTasks() {
    std::cout << "[1] By Deadline [2] By Priority\n";
    int choice = console_.readMenuChoice(1, 2);
    SortKey key = choice == 1 ? SortKey::DEADLINE : SortKey::PRIORITY;
    console_.renderTaskList(user_.taskManager().sortedBy(key));
}

void JarvisApp::handleAddTask() {
    int id = user_.taskManager().nextId();
    auto task = console_.promptNewTask(id);
    if (!task) {
        console_.printMessage("WARN", "Add Task cancelled.");
        return;
    }
    user_.taskManager().addTask(std::move(*task));
    saveTasksAndState();
    console_.printMessage("OK", "Task #" + std::to_string(id) + " added.");
}

void JarvisApp::handleEditTask() {
    auto id = inputHandler_.readInt("Task id to edit: ", 1, 1000000);
    if (!id) return;
    Task* task = user_.taskManager().findById(*id);
    if (!task) {
        console_.printMessage("ERROR", "No task with that id.");
        return;
    }
    if (console_.promptEditTask(*task)) {
        saveTasksAndState();
        console_.printMessage("OK", "Task #" + std::to_string(*id) + " updated.");
    }
}

void JarvisApp::handleDeleteTask() {
    auto id = inputHandler_.readInt("Task id to delete: ", 1, 1000000);
    if (!id) return;
    Task* task = user_.taskManager().findById(*id);
    if (!task) {
        console_.printMessage("ERROR", "No task with that id.");
        return;
    }
    if (!inputHandler_.confirm("Delete \"" + task->title() + "\"?")) {
        console_.printMessage("WARN", "Delete cancelled.");
        return;
    }
    user_.taskManager().deleteTask(*id);
    saveTasksAndState();
    console_.printMessage("OK", "Task #" + std::to_string(*id) + " deleted.");
}

void JarvisApp::handleCompleteReopen() {
    auto id = inputHandler_.readInt("Task id: ", 1, 1000000);
    if (!id) return;
    Task* task = user_.taskManager().findById(*id);
    if (!task) {
        console_.printMessage("ERROR", "No task with that id.");
        return;
    }
    if (task->status() == TaskStatus::COMPLETED) {
        user_.taskManager().reopen(*id);
        console_.printMessage("OK", "Task #" + std::to_string(*id) + " reopened.");
    } else {
        user_.taskManager().markComplete(*id, std::chrono::system_clock::now());
        console_.printMessage("OK", "Task #" + std::to_string(*id) + " marked COMPLETED.");
    }
    saveTasksAndState();
}

void JarvisApp::handleSearchTasks() {
    auto query = inputHandler_.readOptionalString("Search title substring: ");
    if (!query) return;
    auto matches = user_.taskManager().findByTitle(*query);
    std::vector<const Task*> constMatches(matches.begin(), matches.end());
    console_.renderTaskList(constMatches);
}

void JarvisApp::handleListTasks() {
    console_.renderTaskList(user_.taskManager().sortedBy(SortKey::DEADLINE));
}

void JarvisApp::handleUpdateState() {
    auto state = console_.promptUserState(user_.hasState() ? user_.state()
                                                             : UserState(50, 50, 60, 100, std::chrono::system_clock::now()));
    if (!state) {
        console_.printMessage("WARN", "State update cancelled.");
        return;
    }
    user_.setState(*state);
    saveTasksAndState();
    console_.printMessage("OK", "State updated.");
}

void JarvisApp::handleAskJarvis() {
    if (!user_.hasState()) {
        console_.printMessage("ERROR", "Update your current state first (option 2).");
        return;
    }
    std::cout << "-- Ask JARVIS --\n"
                 "[1] Quick Recommendation [2] Detailed Score Breakdown [3] Alternatives [4] Back\n";
    int choice = console_.readMenuChoice(1, 4);

    DecisionResult result = evaluateNow();
    if (choice == 2 && !result.rankedEligible.empty()) {
        console_.renderDetailedBreakdown(result.rankedEligible.front());
    } else {
        console_.renderRecommendation(result.recommendation);
    }

    if (result.recommendation.hasRecommendation) {
        HistoryEntry entry;
        entry.timestamp = std::chrono::system_clock::now();
        entry.taskId = result.recommendation.taskId;
        entry.taskTitle = result.recommendation.taskTitle;
        entry.score = result.recommendation.decisionScore;
        entry.risk = toString(result.recommendation.riskIfDelayed);
        entry.strategyUsed = engine_.strategyName();
        historyManager_.record(entry);
        fileManager_.appendHistory(historyPath_, entry);
    }
}

void JarvisApp::handleWorkloadAnalysis() {
    if (!user_.hasState()) {
        console_.printMessage("ERROR", "Update your current state first (option 2).");
        return;
    }
    auto pending = user_.taskManager().pending();
    WorkloadReport report = analyzeWorkload(pending, user_.state());
    console_.renderWorkload(report);
}

void JarvisApp::handleConflictAnalysis() {
    if (!user_.hasState()) {
        console_.printMessage("ERROR", "Update your current state first (option 2).");
        return;
    }
    DecisionResult result = evaluateNow();
    console_.renderConflicts(result.conflicts);
}

void JarvisApp::handleWhatIf() {
    if (!user_.hasState()) {
        console_.printMessage("ERROR", "Update your current state first (option 2).");
        return;
    }
    std::cout << "-- What-If Simulator --\n"
                 "[1] Change State [2] Delay Task [3] Complete-Task-First [4] Skip Task [5] Back\n";
    int choice = console_.readMenuChoice(1, 5);
    if (choice == 5) return;

    Hypothetical hyp;
    if (choice == 1) {
        hyp.type = HypotheticalType::CHANGE_STATE;
        auto s = console_.promptUserState(user_.state());
        if (!s) return;
        hyp.newState = *s;
    } else if (choice == 2) {
        hyp.type = HypotheticalType::DELAY_TASK;
        auto id = inputHandler_.readInt("Task id to delay: ", 1, 1000000);
        if (!id) return;
        hyp.targetTaskId = *id;
    } else if (choice == 3) {
        hyp.type = HypotheticalType::COMPLETE_TASK_FIRST;
        auto id = inputHandler_.readInt("Task id to complete first: ", 1, 1000000);
        if (!id) return;
        hyp.targetTaskId = *id;
    } else if (choice == 4) {
        hyp.type = HypotheticalType::SKIP_TASK;
        auto id = inputHandler_.readInt("Task id to skip: ", 1, 1000000);
        if (!id) return;
        hyp.targetTaskId = *id;
    } else {
        return;
    }

    DecisionResult current = evaluateNow();
    SimulationOutcome outcome = simulator_.run(user_.taskManager().raw(), user_.state(), hyp, engine_);
    console_.renderComparison(current.recommendation, user_.state().availableTimeMinutes(), outcome);
}

void JarvisApp::handleHistory() {
    console_.renderHistory(historyManager_.list());
}

void JarvisApp::handleSettings() {
    std::cout << "Current strategy: " << user_.settings().strategyName << "\n";
    std::cout << "[1] Balanced [2] DeadlineFocused [3] Back\n";
    int choice = console_.readMenuChoice(1, 3);
    if (choice == 1) user_.settings().strategyName = "Balanced";
    else if (choice == 2) user_.settings().strategyName = "DeadlineFocused";
    else return;
    applyStrategyFromSettings();
    fileManager_.saveSettings(settingsPath_, user_.settings());
    console_.printMessage("OK", "Strategy set to " + user_.settings().strategyName + ".");
}

} // namespace jarvis
