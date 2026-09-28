#include "UI.hpp"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace jarvis {

std::string UI::visualMeter(int percent, int width) {
    int filled = (std::clamp(percent, 0, 100) * width) / 100;
    std::string bar = "[";
    for (int i = 0; i < width; ++i) {
        if (i < filled) bar += "#";
        else bar += "-";
    }
    bar += "] " + std::to_string(percent) + "%";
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

void UI::printHeader(const std::string& title) {
    std::cout << "\n+===================================================================+\n";
    std::cout << "|  " << std::left << std::setw(63) << title << "|\n";
    std::cout << "+===================================================================+\n";
}

void UI::printDashboard(const UserState& state, std::size_t taskCount, int urgentCount, int conflictCount) {
    std::cout << "\n+===================================================================+\n";
    std::cout << "|  J.A.R.V.I.S. - Decision & Burnout Prevention Intelligence Engine  |\n";
    std::cout << "+===================================================================+\n";
    std::cout << "| Energy Level: " << std::left << std::setw(17) << visualMeter(state.energy())
              << " | Stress: " << std::left << std::setw(20) << visualMeter(state.stress()) << "|\n";
    std::cout << "| Available Time: " << std::left << std::setw(13) << (std::to_string(state.availableTime()) + " min")
              << " | Battery: " << std::left << std::setw(19) << visualMeter(state.batteryPercent()) << "|\n";
    std::cout << "+-------------------------------------------------------------------+\n";
    std::cout << "| Pending Tasks: " << std::left << std::setw(4) << taskCount
              << " | Urgent Due: " << std::left << std::setw(4) << urgentCount
              << " | Active Conflicts: " << std::left << std::setw(9) << conflictCount << "|\n";
    std::cout << "+-------------------------------------------------------------------+\n";
}

void UI::printMainMenu() {
    std::cout << "| [1] Ask JARVIS: What Should I Do Right Now?                       |\n"
              << "| [2] Manage Tasks (View, Add, Edit, Complete, Delete)              |\n"
              << "| [3] Workload & Burnout Analysis                                   |\n"
              << "| [4] Conflict & Dependency Bottleneck Detection                    |\n"
              << "| [5] What-If Scenario Simulator                                    |\n"
              << "| [6] Update Current State (Energy, Stress, Time, Battery)          |\n"
              << "| [7] Decision History Log                                          |\n"
              << "| [8] Exit & Save All                                               |\n"
              << "+-------------------------------------------------------------------+\n";
}

void UI::displayTaskList(const std::vector<Task>& tasks) {
    if (tasks.empty()) {
        std::cout << "\n(No tasks registered in the system yet. Add one!)\n";
        return;
    }

    std::cout << "\n+-----+--------------------------------+----------+--------+---------+------------+------------+\n";
    std::cout << "| ID  | Title                          | Category | Pri    | Dur     | Energy Req | Status     |\n";
    std::cout << "+-----+--------------------------------+----------+--------+---------+------------+------------+\n";

    for (const auto& t : tasks) {
        std::string titleTrunc = t.title();
        if (titleTrunc.size() > 30) titleTrunc = titleTrunc.substr(0, 27) + "...";

        std::cout << "| " << std::setw(3) << t.id()
                  << " | " << std::left << std::setw(30) << titleTrunc
                  << " | " << std::setw(8) << toString(t.category())
                  << " | " << std::setw(6) << toString(t.priority())
                  << " | " << std::setw(5) << (std::to_string(t.duration()) + "m")
                  << " | " << std::setw(10) << toString(t.energyRequired())
                  << " | " << std::setw(10) << toString(t.status())
                  << " |\n";
    }
    std::cout << "+-----+--------------------------------+----------+--------+---------+------------+------------+\n";
}

void UI::displayRecommendation(const Recommendation& rec) {
    if (!rec.hasRecommendation) {
        std::cout << "\n[!] " << rec.reasoning << "\n";
        return;
    }

    printHeader("J.A.R.V.I.S. OPTIMAL ACTION RECOMMENDATION");
    std::cout << ">> Recommended Task : #" << rec.topTask.task->id() << " \"" << rec.topTask.task->title() << "\"\n";
    std::cout << ">> Category         : " << toString(rec.topTask.task->category()) << "\n";
    std::cout << ">> Priority Rating  : " << toString(rec.topTask.task->priority()) << "\n";
    std::cout << ">> Duration         : " << rec.topTask.task->duration() << " minutes\n";
    if (rec.topTask.task->deadline().has_value()) {
        std::cout << ">> Deadline         : " << formatDate(*rec.topTask.task->deadline()) << "\n";
    }
    std::cout << ">> Computed Score   : " << std::fixed << std::setprecision(1) << rec.topTask.score << " / 100.0\n";
    std::cout << ">> Risk if Delayed  : [" << toString(rec.topTask.risk) << "]\n";
    std::cout << ">> Rationale        : " << rec.reasoning << "\n";

    std::cout << "\n--- Factor-by-Factor Evaluation Breakdown ---\n";
    for (const auto& [factor, score] : rec.topTask.breakdown) {
        std::cout << "  * " << std::left << std::setw(20) << factor << ": "
                  << std::setw(5) << score << " / 100  "
                  << visualMeter(static_cast<int>(score), 8) << "\n";
    }

    if (!rec.topTask.warnings.empty()) {
        std::cout << "\n--- Attention Warnings ---\n";
        for (const auto& w : rec.topTask.warnings) {
            std::cout << "  [!] " << w << "\n";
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
        std::cout << "\n[OK] No bottlenecks or scheduling conflicts detected! Your schedule is viable.\n";
        return;
    }

    std::cout << "Identified " << conflicts.size() << " conflict(s):\n\n";
    for (const auto& c : conflicts) {
        std::cout << "  [" << c.severity << "] " << c.type << ":\n";
        std::cout << "      " << c.message << "\n\n";
    }
}

void UI::displayWorkload(const WorkloadReport& report) {
    printHeader("WORKLOAD & COGNITIVE CAPACITY AUDIT");
    std::cout << "Total Pending Work Load  : " << report.totalPendingMinutes << " minutes ("
              << (report.totalPendingMinutes / 60) << "h " << (report.totalPendingMinutes % 60) << "m)\n";
    std::cout << "Available Focus Time     : " << report.availableMinutes << " minutes ("
              << (report.availableMinutes / 60) << "h " << (report.availableMinutes % 60) << "m)\n";

    double capacity = (report.availableMinutes > 0)
        ? (static_cast<double>(report.totalPendingMinutes) / report.availableMinutes) * 100.0
        : 100.0;

    std::cout << "Capacity Utilization     : " << std::fixed << std::setprecision(1) << capacity << "%\n";
    std::cout << "Workload Status          : [" << toString(report.status) << "]\n";
    std::cout << "Burnout Prevention Advice: " << report.advice << "\n";
}

void UI::displaySimulationComparison(const SimulationOutcome& outcome) {
    printHeader("WHAT-IF SCENARIO SIMULATION RESULTS");
    for (const auto& note : outcome.notes) {
        std::cout << ">> " << note << "\n";
    }
    std::cout << "\nOutcome Recommendation:\n";
    if (outcome.recommendation.hasRecommendation) {
        std::cout << "  Task #" << outcome.recommendation.topTask.task->id()
                  << " \"" << outcome.recommendation.topTask.task->title()
                  << "\" (Score: " << std::fixed << std::setprecision(1)
                  << outcome.recommendation.topTask.score << "/100)\n";
    } else {
        std::cout << "  No viable task under this simulated condition.\n";
    }
}

void UI::displayHistory(const std::vector<HistoryRecord>& history) {
    printHeader("JARVIS PAST DECISION HISTORY LOG");
    if (history.empty()) {
        std::cout << "\n(No recommendations logged yet. Run 'Ask JARVIS' to record decisions.)\n";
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
        std::cout << "[!] Please enter a whole number between " << min << " and " << max << ".\n";
    }
}

std::string UI::readString(const std::string& prompt, bool allowEmpty) {
    while (true) {
        std::cout << prompt;
        std::string line;
        if (!std::getline(std::cin, line)) return "";
        if (allowEmpty || !line.empty()) return line;
        std::cout << "[!] This field cannot be left blank.\n";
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
        std::cout << "[!] Invalid date format. Please use YYYY-MM-DD.\n";
    }
}

bool UI::confirm(const std::string& prompt) {
    std::cout << prompt << " (y/n): ";
    std::string line;
    std::getline(std::cin, line);
    return (!line.empty() && (line[0] == 'y' || line[0] == 'Y'));
}

} // namespace jarvis
