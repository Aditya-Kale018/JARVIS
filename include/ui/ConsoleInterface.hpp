#pragma once

#include <optional>
#include <string>
#include <vector>

#include "core/Task.hpp"
#include "core/TaskManager.hpp"
#include "core/UserState.hpp"
#include "engine/Conflict.hpp"
#include "engine/DecisionEngine.hpp"
#include "engine/WorkloadStatus.hpp"
#include "persistence/HistoryEntry.hpp"
#include "simulation/WhatIfSimulator.hpp"
#include "ui/InputHandler.hpp"

namespace jarvis {

// Terminal HCI (PRD §26/§38-42). Uses InputHandler for reads; contains no
// scoring/decision/persistence logic of its own — every "why" comes from
// data already computed by the engine layer.
class ConsoleInterface {
public:
    explicit ConsoleInterface(InputHandler& inputHandler) : input_(inputHandler) {}

    void showDashboard(const UserState* state, std::size_t taskCount, int urgentCount, int highRiskCount) const;
    void showMainMenu() const;
    int readMenuChoice(int minChoice, int maxChoice) const;

    void renderRecommendation(const Recommendation& rec) const;
    void renderDetailedBreakdown(const TaskEvaluation& eval) const;
    void renderTaskList(const std::vector<const Task*>& tasks) const;
    void renderTaskDetail(const Task& task) const;
    void renderConflicts(const std::vector<Conflict>& conflicts) const;
    void renderWorkload(const WorkloadReport& report) const;
    void renderHistory(const std::vector<HistoryEntry>& entries) const;
    void renderComparison(const Recommendation& current,
                           int currentAvailableMinutes,
                           const SimulationOutcome& sim) const;

    std::optional<Task> promptNewTask(int id) const;
    bool promptEditTask(Task& task) const;
    std::optional<UserState> promptUserState(const UserState& previous) const;

    void printMessage(const std::string& prefix, const std::string& text) const;

    InputHandler& input() const { return input_; }

private:
    InputHandler& input_;
};

} // namespace jarvis
