#pragma once

#include <memory>
#include <string>

#include "app/User.hpp"
#include "engine/DecisionEngine.hpp"
#include "persistence/FileManager.hpp"
#include "persistence/HistoryManager.hpp"
#include "simulation/WhatIfSimulator.hpp"
#include "ui/ConsoleInterface.hpp"
#include "ui/InputHandler.hpp"

namespace jarvis {

// App lifecycle and wiring (PRD §26/§43). Owns every top-level component and
// contains the main menu loop; ConsoleInterface stays a pure rendering layer
// and DecisionEngine stays a pure decision layer, so orchestration lives
// here rather than inside either.
class JarvisApp {
public:
    explicit JarvisApp(std::string dataDirectory = "data");

    void run();

private:
    std::string dataDir_;
    std::string tasksPath_;
    std::string userStatePath_;
    std::string historyPath_;
    std::string settingsPath_;

    FileManager fileManager_;
    InputHandler inputHandler_;
    ConsoleInterface console_;
    User user_;
    HistoryManager historyManager_;
    DecisionEngine engine_;
    WhatIfSimulator simulator_;

    bool running_ = true;

    void loadAll();
    void saveTasksAndState();
    void applyStrategyFromSettings();

    void handleManageTasks();
    void handleAddTask();
    void handleEditTask();
    void handleDeleteTask();
    void handleCompleteReopen();
    void handleSearchTasks();
    void handleListTasks();
    void handleFilterTasks();
    void handleSortTasks();

    void handleUpdateState();
    void handleAskJarvis();
    void handleWorkloadAnalysis();
    void handleConflictAnalysis();
    void handleWhatIf();
    void handleHistory();
    void handleSettings();

    DecisionResult evaluateNow() const;
};

} // namespace jarvis
