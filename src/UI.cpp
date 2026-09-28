#include "UI.hpp"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace jarvis {

namespace color {
    const std::string RESET   = "\033[0m";
    const std::string BOLD    = "\033[1m";
    const std::string DIM     = "\033[90m";
    const std::string RED     = "\033[31m";
    const std::string GREEN   = "\033[32m";
    const std::string YELLOW  = "\033[33m";
    const std::string BLUE    = "\033[34m";
    const std::string MAGENTA = "\033[35m";
    const std::string CYAN    = "\033[36m";
    const std::string WHITE   = "\033[37m";
}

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

} // namespace jarvis
