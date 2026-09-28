#pragma once

#include <optional>
#include <string>
#include <vector>

#include "DecisionEngine.hpp"
#include "Storage.hpp"
#include "Task.hpp"
#include "UserState.hpp"

namespace jarvis {

class UI {
public:
    // Screen & view transitions
    static void clearScreen();
    static void pause(const std::string& prompt = "Press [Enter] to return to Main Dashboard...");

    // Human-centric banners & dashboard
    static void printEmpathyGreeting(const UserState& state);
    static void printHeader(const std::string& title);
    static void printDashboard(const UserState& state, std::size_t taskCount, int urgentCount, int conflictCount);
    static void printMainMenu();

    // Dedicated screen views
    static void displayTaskList(const std::vector<Task>& tasks);
    static void displayRecommendation(const Recommendation& rec);
    static void displayConflicts(const std::vector<Conflict>& conflicts);
    static void displayWorkload(const WorkloadReport& report);
    static void displaySimulationComparison(const SimulationOutcome& outcome);
    static void displayHistory(const std::vector<HistoryRecord>& history);

    // Safe user input methods
    static int readInt(const std::string& prompt, int min, int max);
    static std::string readString(const std::string& prompt, bool allowEmpty = false);
    static std::optional<TimePoint> readDate(const std::string& prompt);
    static bool confirm(const std::string& prompt);

private:
    static std::string visualMeter(int percent, int width = 10, bool invertColors = false);
    static std::string formatDate(TimePoint tp);
};

} // namespace jarvis
