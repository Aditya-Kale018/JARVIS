#include "ui/ConsoleInterface.hpp"

#include <algorithm>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>

#include "core/Exceptions.hpp"

namespace jarvis {

namespace {
std::string formatDate(TimePoint tp) {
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
} // namespace

void ConsoleInterface::showDashboard(const UserState* state, std::size_t taskCount,
                                      int urgentCount, int highRiskCount) const {
    std::cout << "==========================================================\n";
    std::cout << " J.A.R.V.I.S. \xe2\x80\x94 Personal Decision Intelligence System\n";
    std::cout << "==========================================================\n";
    if (state) {
        std::cout << " Energy: " << state->energy() << "%   Stress: " << state->stress()
                   << "%   Time: " << state->availableTimeMinutes() << " min   Battery: "
                   << state->batteryPercent() << "%\n";
    } else {
        std::cout << " Energy: --   Stress: --   Time: -- min   Battery: --\n";
    }
    std::cout << " Tasks: " << taskCount << "   Urgent: " << urgentCount
               << "   High-Risk: " << highRiskCount << "\n";
    std::cout << "----------------------------------------------------------\n";
}

void ConsoleInterface::showMainMenu() const {
    std::cout << " [1] Manage Tasks\n"
                  " [2] Update Current State\n"
                  " [3] Ask JARVIS \xe2\x80\x94 What Should I Do?\n"
                  " [4] Workload Analysis\n"
                  " [5] Conflict Analysis\n"
                  " [6] What-If Simulator\n"
                  " [7] Decision History\n"
                  " [8] Settings\n"
                  " [9] Exit\n"
                  "----------------------------------------------------------\n";
}

int ConsoleInterface::readMenuChoice(int minChoice, int maxChoice) const {
    auto choice = input_.readInt("Enter choice: ", minChoice, maxChoice);
    return choice.value_or(maxChoice); // EOF/cancel at menu level: treat as Exit-equivalent (highest option)
}

void ConsoleInterface::renderRecommendation(const Recommendation& rec) const {
    std::cout << "-- Ask JARVIS --\n";
    if (!rec.hasRecommendation) {
        std::cout << "No eligible tasks right now. Consider adding one or freeing up time/energy.\n";
        return;
    }
    std::cout << "Recommended Action : " << rec.taskTitle << "\n";
    std::cout << "Decision Score      : " << static_cast<int>(rec.decisionScore + 0.5) << " / 100\n";
    std::cout << "Reasoning           : " << rec.explanationSentence << "\n";
    std::cout << "Risk if Delayed     : " << toString(rec.riskIfDelayed) << "\n";
    for (const auto& alt : rec.alternatives) {
        std::cout << "Alternative         : " << alt.title << " (Score "
                   << static_cast<int>(alt.score + 0.5) << ")\n";
    }
    for (const auto& w : rec.warnings) {
        std::cout << "[WARN] " << w << "\n";
    }
}

void ConsoleInterface::renderDetailedBreakdown(const TaskEvaluation& eval) const {
    std::cout << "-- Detailed Analysis: " << eval.title << " --\n";
    std::cout << std::left << std::setw(24) << "Rule" << std::setw(10) << "Score"
               << "Explanation\n";
    static const char* names[] = {"Deadline", "Priority", "Importance", "Time",
                                   "Energy", "Battery", "Emergency"};
    for (std::size_t i = 0; i < eval.ruleResults.size() && i < 7; ++i) {
        std::cout << std::left << std::setw(24) << names[i] << std::setw(10)
                   << static_cast<int>(eval.ruleResults[i].scoreContribution)
                   << eval.ruleResults[i].explanation << "\n";
    }
    std::cout << "Total Score: " << static_cast<int>(eval.score + 0.5) << " / 100    Risk: "
               << toString(eval.risk) << "\n";
}

void ConsoleInterface::renderTaskList(const std::vector<const Task*>& tasks) const {
    if (tasks.empty()) {
        std::cout << "(no tasks)\n";
        return;
    }
    for (const Task* t : tasks) {
        std::cout << *t;
        if (t->deadline().has_value()) std::cout << " due " << formatDate(*t->deadline());
        std::cout << "\n";
    }
}

void ConsoleInterface::renderTaskDetail(const Task& task) const {
    std::cout << "ID           : " << task.id() << "\n";
    std::cout << "Title        : " << task.title() << "\n";
    std::cout << "Description  : " << task.description() << "\n";
    std::cout << "Category     : " << toString(task.category()) << "\n";
    std::cout << "Priority     : " << toString(task.priority()) << "\n";
    std::cout << "Importance   : " << task.importance() << "\n";
    std::cout << "Deadline     : " << (task.deadline().has_value() ? formatDate(*task.deadline()) : "(none)") << "\n";
    std::cout << "Duration     : " << task.estimatedDurationMinutes() << " min\n";
    std::cout << "Difficulty   : " << task.difficulty() << "\n";
    std::cout << "Energy Req.  : " << toString(task.energyRequired()) << "\n";
    std::cout << "Needs Laptop : " << (task.requiresLaptop() ? "yes" : "no") << "\n";
    std::cout << "Status       : " << toString(task.status()) << "\n";
}

void ConsoleInterface::renderConflicts(const std::vector<Conflict>& conflicts) const {
    if (conflicts.empty()) {
        std::cout << "[OK] No active conflicts.\n";
        return;
    }
    std::vector<Conflict> sorted = conflicts;
    std::stable_sort(sorted.begin(), sorted.end(), [](const Conflict& a, const Conflict& b) {
        return a.severity > b.severity;
    });
    for (const auto& c : sorted) {
        std::cout << "[" << toString(c.severity) << "] " << toString(c.type) << ": " << c.message << "\n";
    }
}

void ConsoleInterface::renderWorkload(const WorkloadReport& report) const {
    std::cout << "Total Pending Work : " << report.totalPendingMinutes << " minutes\n";
    std::cout << "Available Time     : " << report.availableMinutes << " minutes\n";
    std::cout << "Deadline Risk      : " << report.highRiskDeadlineCount << " tasks HIGH, "
               << report.mediumRiskDeadlineCount << " task(s) MEDIUM\n";
    std::cout << "Workload Status    : " << toString(report.status) << "\n";
    std::cout << "Suggested Action   : " << report.suggestedAction << "\n";
}

void ConsoleInterface::renderHistory(const std::vector<HistoryEntry>& entries) const {
    if (entries.empty()) {
        std::cout << "(no decision history yet)\n";
        return;
    }
    for (const auto& e : entries) {
        std::cout << formatDate(e.timestamp) << "  #" << e.taskId << " " << e.taskTitle
                   << "  score=" << static_cast<int>(e.score) << "  risk=" << e.risk
                   << "  strategy=" << e.strategyUsed << "\n";
    }
}

void ConsoleInterface::renderComparison(const Recommendation& current,
                                         int currentAvailableMinutes,
                                         const SimulationOutcome& sim) const {
    std::cout << "CURRENT\n";
    std::cout << "  Recommended Task : " << (current.hasRecommendation ? current.taskTitle : "(none)") << "\n";
    std::cout << "  Risk             : " << (current.hasRecommendation ? toString(current.riskIfDelayed) : "-") << "\n";
    std::cout << "  Available Time   : " << currentAvailableMinutes << " min\n\n";

    std::cout << "SIMULATED\n";
    std::cout << "  Remaining Time   : " << sim.simulatedAvailableMinutes << " min"
               << (sim.simulatedAvailableMinutes < 0 ? " (deficit)" : "") << "\n";
    std::cout << "  Recommended Task : " << (sim.recommendation.hasRecommendation ? sim.recommendation.taskTitle : "(none)") << "\n";
    std::cout << "  Risk             : " << (sim.recommendation.hasRecommendation ? toString(sim.recommendation.riskIfDelayed) : "-") << "\n";

    bool changed = (current.hasRecommendation != sim.recommendation.hasRecommendation) ||
                   (current.hasRecommendation && sim.recommendation.hasRecommendation &&
                    current.taskId != sim.recommendation.taskId);
    std::cout << "  Recommendation   : " << (changed ? "CHANGED" : "UNCHANGED") << "\n\n";

    if (!sim.impactNotes.empty()) {
        std::cout << "Impact:\n";
        for (const auto& note : sim.impactNotes) std::cout << "  - " << note << "\n";
    }
    std::cout << "Conclusion: The simulated decision is "
               << (changed ? "NOT recommended (it changes your plan)." : "consistent with your current plan.") << "\n";
}

std::optional<Task> ConsoleInterface::promptNewTask(int id) const {
    auto title = input_.readNonEmptyString("Title: ");
    if (!title) return std::nullopt;
    auto description = input_.readOptionalString("Description (optional): ");
    if (!description) return std::nullopt;
    auto category = input_.readCategory("Category (ACADEMIC/PERSONAL/WORK/EMERGENCY): ");
    if (!category) return std::nullopt;
    auto priority = input_.readPriority("Priority (LOW/MEDIUM/HIGH): ");
    if (!priority) return std::nullopt;
    auto importance = input_.readInt("Importance (0-100): ", 0, 100);
    if (!importance) return std::nullopt;
    auto dateResult = input_.readDate("Deadline (YYYY-MM-DD or blank): ", true, true);
    if (dateResult.cancelled) return std::nullopt;
    auto duration = input_.readInt("Estimated duration (min): ", 1, 100000);
    if (!duration) return std::nullopt;
    auto difficulty = input_.readInt("Difficulty (0-100): ", 0, 100);
    if (!difficulty) return std::nullopt;
    auto energy = input_.readEnergyLevel("Energy required (LOW/MEDIUM/HIGH): ");
    if (!energy) return std::nullopt;
    bool laptop = input_.confirm("Requires laptop?");

    try {
        return Task(id, *title, *description, *category, *priority, *importance, dateResult.value,
                    *duration, *difficulty, *energy, laptop, {}, {}, TaskStatus::PENDING,
                    std::chrono::system_clock::now(), std::nullopt);
    } catch (const InvalidTaskException& e) {
        printMessage("ERROR", e.what());
        return std::nullopt;
    }
}

bool ConsoleInterface::promptEditTask(Task& task) const {
    std::cout << "(leave blank to keep current value)\n";
    auto title = input_.readOptionalString("Title [" + task.title() + "]: ");
    if (!title) return false;
    if (!title->empty()) {
        try { task.setTitle(*title); } catch (const InvalidTaskException& e) { printMessage("ERROR", e.what()); }
    }
    auto priority = input_.readOptionalString("Priority [" + toString(task.priority()) + "]: ");
    if (!priority) return false;
    if (!priority->empty()) {
        try { task.setPriority(priorityFromString(*priority)); } catch (const std::exception&) {
            printMessage("ERROR", "Invalid priority; kept previous value.");
        }
    }
    auto durationStr = input_.readOptionalString("Duration minutes [" +
        std::to_string(task.estimatedDurationMinutes()) + "]: ");
    if (!durationStr) return false;
    if (!durationStr->empty()) {
        try { task.setEstimatedDurationMinutes(std::stoi(*durationStr)); } catch (const std::exception& e) {
            printMessage("ERROR", e.what());
        }
    }
    auto importanceStr = input_.readOptionalString("Importance 0-100 [" +
        std::to_string(task.importance()) + "]: ");
    if (!importanceStr) return false;
    if (!importanceStr->empty()) {
        try { task.setImportance(std::stoi(*importanceStr)); } catch (const std::exception& e) {
            printMessage("ERROR", e.what());
        }
    }
    auto difficultyStr = input_.readOptionalString("Difficulty 0-100 [" +
        std::to_string(task.difficulty()) + "]: ");
    if (!difficultyStr) return false;
    if (!difficultyStr->empty()) {
        try { task.setDifficulty(std::stoi(*difficultyStr)); } catch (const std::exception& e) {
            printMessage("ERROR", e.what());
        }
    }
    auto energyStr = input_.readOptionalString("Energy required LOW/MEDIUM/HIGH [" +
        toString(task.energyRequired()) + "]: ");
    if (!energyStr) return false;
    if (!energyStr->empty()) {
        try { task.setEnergyRequired(energyLevelFromString(*energyStr)); } catch (const std::exception&) {
            printMessage("ERROR", "Invalid energy level; kept previous value.");
        }
    }
    std::string deadlinePrompt = "Deadline YYYY-MM-DD [" +
        (task.deadline().has_value() ? std::string("set") : std::string("none")) + ", blank=keep, 'clear' to remove]: ";
    auto deadlineRaw = input_.readOptionalString(deadlinePrompt);
    if (!deadlineRaw) return false;
    if (*deadlineRaw == "clear") {
        task.setDeadline(std::nullopt);
    } else if (!deadlineRaw->empty()) {
        auto dateResult = input_.readDate("Confirm deadline (YYYY-MM-DD): ", false, false);
        if (!dateResult.cancelled) task.setDeadline(dateResult.value);
    }
    return true;
}

std::optional<UserState> ConsoleInterface::promptUserState(const UserState& previous) const {
    auto energy = input_.readInt("Energy (0-100): ", 0, 100);
    if (!energy) return std::nullopt;
    auto stress = input_.readInt("Stress (0-100): ", 0, 100);
    if (!stress) return std::nullopt;
    auto time = input_.readInt("Available time (min): ", 0, 100000);
    if (!time) return std::nullopt;
    auto battery = input_.readInt("Battery (0-100): ", 0, 100);
    if (!battery) return std::nullopt;
    return UserState(*energy, *stress, *time, *battery, std::chrono::system_clock::now(),
                      std::nullopt, previous.resourceTags());
}

void ConsoleInterface::printMessage(const std::string& prefix, const std::string& text) const {
    std::cout << "[" << prefix << "] " << text << "\n";
}

} // namespace jarvis
