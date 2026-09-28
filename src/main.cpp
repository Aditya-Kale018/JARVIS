#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>

#include "DecisionEngine.hpp"
#include "Storage.hpp"
#include "Task.hpp"
#include "UI.hpp"
#include "UserState.hpp"

namespace jarvis {

class JarvisApp {
private:
    UserState userState_;
    Storage storage_;
    DecisionEngine engine_;
    bool running_ = true;

public:
    JarvisApp() : userState_(80, 20, 120, 95), storage_("data") {}

    void run() {
        while (running_) {
            UI::clearScreen(); // Always present a fresh, clean screen

            int urgentCount = 0;
            int conflictCount = static_cast<int>(engine_.detectConflicts(storage_.tasks(), userState_).size());

            for (const auto& t : storage_.tasks()) {
                if (t.status() == TaskStatus::PENDING && t.deadline().has_value()) {
                    auto hours = std::chrono::duration_cast<std::chrono::hours>(*t.deadline() - userState_.currentTime()).count();
                    if (hours <= 24) ++urgentCount;
                }
            }

            std::size_t pendingCount = 0;
            for (const auto& t : storage_.tasks()) {
                if (t.status() == TaskStatus::PENDING) ++pendingCount;
            }

            UI::printEmpathyGreeting(userState_);
            UI::printDashboard(userState_, pendingCount, urgentCount, conflictCount);
            UI::printMainMenu();

            int choice = UI::readInt("Select an option (1-8): ", 1, 8);
            switch (choice) {
                case 1: handleAskJarvis(); break;
                case 2: handleManageTasks(); break;
                case 3: handleWorkload(); break;
                case 4: handleConflicts(); break;
                case 5: handleWhatIf(); break;
                case 6: handleUpdateState(); break;
                case 7: handleHistory(); break;
                case 8:
                default:
                    UI::clearScreen();
                    storage_.save();
                    std::cout << "\n\033[32m[OK] All tasks, states, and history logs safely stored. Goodbye!\033[0m\n\n";
                    running_ = false;
                    break;
            }
        }
    }

private:
    std::string currentTimestamp() const {
        std::time_t t = std::chrono::system_clock::to_time_t(userState_.currentTime());
        std::tm tmv{};
#if defined(_WIN32)
        localtime_s(&tmv, &t);
#else
        localtime_r(&t, &tmv);
#endif
        std::ostringstream oss;
        oss << std::put_time(&tmv, "%Y-%m-%d %H:%M");
        return oss.str();
    }

    void handleAskJarvis() {
        UI::clearScreen();
        Recommendation rec = engine_.evaluate(storage_.tasks(), userState_);
        UI::displayRecommendation(rec);

        if (rec.hasRecommendation) {
            HistoryRecord hr;
            hr.timestamp = currentTimestamp();
            hr.taskId = rec.topTask.task->id();
            hr.title = rec.topTask.task->title();
            hr.score = rec.topTask.score;
            hr.risk = toString(rec.topTask.risk);
            storage_.appendHistory(hr);
        }

        UI::pause("Press [Enter] to return to Dashboard...");
    }

    void handleManageTasks() {
        bool inTaskHub = true;
        while (inTaskHub) {
            UI::clearScreen();
            UI::printHeader("TASK MANAGEMENT HUB");
            std::cout << " [1] List All Registered Tasks\n"
                      << " [2] Add New Task\n"
                      << " [3] Edit Existing Task\n"
                      << " [4] Toggle Task Complete / Reopen\n"
                      << " [5] Delete Task\n"
                      << " [6] Search Tasks by Keyword\n"
                      << " [7] Return to Main Dashboard\n";

            int opt = UI::readInt("Action (1-7): ", 1, 7);
            if (opt == 1) {
                UI::clearScreen();
                UI::printHeader("ALL REGISTERED TASKS");
                UI::displayTaskList(storage_.tasks());
                UI::pause("Press [Enter] to return to Task Hub...");
            } else if (opt == 2) {
                UI::clearScreen();
                UI::printHeader("CREATE A NEW TASK");
                std::string title = UI::readString("Task Title: ");
                std::cout << "Category (1: ACADEMIC, 2: PERSONAL, 3: WORK, 4: EMERGENCY): ";
                int catInt = UI::readInt("", 1, 4);
                TaskCategory cat = (catInt == 4 ? TaskCategory::EMERGENCY :
                                   (catInt == 3 ? TaskCategory::WORK :
                                   (catInt == 2 ? TaskCategory::PERSONAL : TaskCategory::ACADEMIC)));

                std::cout << "Priority (1: LOW, 2: MEDIUM, 3: HIGH): ";
                int priInt = UI::readInt("", 1, 3);
                Priority pri = (priInt == 3 ? Priority::HIGH : (priInt == 1 ? Priority::LOW : Priority::MEDIUM));

                int dur = UI::readInt("Estimated Duration (minutes): ", 1, 10000);
                auto dl = UI::readDate("Deadline");

                std::cout << "Energy Required (1: LOW, 2: MEDIUM, 3: HIGH): ";
                int engInt = UI::readInt("", 1, 3);
                EnergyLevel eng = (engInt == 3 ? EnergyLevel::HIGH : (engInt == 1 ? EnergyLevel::LOW : EnergyLevel::MEDIUM));

                bool laptop = UI::confirm("Does this task require a laptop?");

                std::string depStr = UI::readString("Prerequisite Task IDs separated by comma (or blank for none): ", true);
                std::vector<int> deps;
                if (!depStr.empty()) {
                    std::stringstream ss(depStr);
                    std::string tok;
                    while (std::getline(ss, tok, ',')) {
                        try { deps.push_back(std::stoi(tok)); } catch (...) {}
                    }
                }

                Task newTask(storage_.nextId(), title, cat, pri, dur, dl, eng, laptop, deps);
                storage_.addTask(std::move(newTask));
                std::cout << "\n\033[32m[OK] Task created successfully!\033[0m\n";
                UI::pause("Press [Enter] to return to Task Hub...");
            } else if (opt == 3) {
                UI::clearScreen();
                UI::printHeader("EDIT EXISTING TASK");
                UI::displayTaskList(storage_.tasks());
                int id = UI::readInt("Enter Task ID to edit: ", 1, 100000);
                Task* t = storage_.findByIdMutable(id);
                if (!t) {
                    std::cout << "\033[31m[!] Task ID not found.\033[0m\n";
                } else {
                    std::string newTitle = UI::readString("New title (or press enter to keep \"" + t->title() + "\"): ", true);
                    if (!newTitle.empty()) t->setTitle(newTitle);

                    std::cout << "New duration in min (0 to keep " << t->duration() << "m): ";
                    int newDur = UI::readInt("", 0, 10000);
                    if (newDur > 0) t->setDuration(newDur);

                    storage_.save();
                    std::cout << "\n\033[32m[OK] Task #" << id << " updated successfully.\033[0m\n";
                }
                UI::pause("Press [Enter] to return to Task Hub...");
            } else if (opt == 4) {
                UI::clearScreen();
                UI::printHeader("TOGGLE TASK COMPLETION STATUS");
                UI::displayTaskList(storage_.tasks());
                int id = UI::readInt("Enter Task ID to complete/reopen: ", 1, 100000);
                if (storage_.toggleComplete(id)) {
                    std::cout << "\n\033[32m[OK] Task #" << id << " status updated.\033[0m\n";
                } else {
                    std::cout << "\033[31m[!] Task ID not found.\033[0m\n";
                }
                UI::pause("Press [Enter] to return to Task Hub...");
            } else if (opt == 5) {
                UI::clearScreen();
                UI::printHeader("DELETE A TASK");
                UI::displayTaskList(storage_.tasks());
                int id = UI::readInt("Enter Task ID to delete: ", 1, 100000);
                if (UI::confirm("Are you sure you want to permanently delete Task #" + std::to_string(id) + "?")) {
                    if (storage_.deleteTask(id)) std::cout << "\n\033[32m[OK] Task deleted.\033[0m\n";
                    else std::cout << "\033[31m[!] Task not found.\033[0m\n";
                }
                UI::pause("Press [Enter] to return to Task Hub...");
            } else if (opt == 6) {
                UI::clearScreen();
                UI::printHeader("SEARCH TASKS");
                std::string q = UI::readString("Enter search keyword: ");
                auto matches = storage_.searchByKeyword(q);
                if (matches.empty()) {
                    std::cout << "\n\033[33m(No tasks matching \"" << q << "\" found.)\033[0m\n";
                } else {
                    std::vector<Task> copy;
                    for (const auto* m : matches) copy.push_back(*m);
                    UI::displayTaskList(copy);
                }
                UI::pause("Press [Enter] to return to Task Hub...");
            } else if (opt == 7) {
                inTaskHub = false;
            }
        }
    }

    void handleWorkload() {
        UI::clearScreen();
        WorkloadReport report = engine_.analyzeWorkload(storage_.tasks(), userState_);
        UI::displayWorkload(report);
        UI::pause("Press [Enter] to return to Dashboard...");
    }

    void handleConflicts() {
        UI::clearScreen();
        auto conflicts = engine_.detectConflicts(storage_.tasks(), userState_);
        UI::displayConflicts(conflicts);
        UI::pause("Press [Enter] to return to Dashboard...");
    }

    void handleWhatIf() {
        UI::clearScreen();
        UI::printHeader("WHAT-IF SCENARIO SIMULATOR");
        std::cout << " [1] What if I take a rest and restore my energy & stress?\n"
                  << " [2] What if I delay a specific task's deadline?\n"
                  << " [3] What if I complete a specific task right now?\n"
                  << " [4] Back to Main Dashboard\n";

        int sub = UI::readInt("Simulation scenario (1-4): ", 1, 4);
        if (sub == 1) {
            UI::clearScreen();
            UI::printHeader("SIMULATE: REST & ENERGY RECOVERY");
            int newEnergy = UI::readInt("Hypothetical energy after rest (0-100%): ", 0, 100);
            int newTime = UI::readInt("Hypothetical available focus time (minutes): ", 0, 10000);
            UserState simulated = userState_;
            simulated.setEnergy(newEnergy);
            simulated.setAvailableTime(newTime);
            simulated.setStress(15); // Rest reduces stress

            UI::clearScreen();
            SimulationOutcome outcome = engine_.simulateStateChange(storage_.tasks(), userState_, simulated);
            UI::displaySimulationComparison(outcome);
            UI::pause("Press [Enter] to return to Dashboard...");
        } else if (sub == 2) {
            UI::clearScreen();
            UI::printHeader("SIMULATE: POSTPONE TASK DEADLINE");
            UI::displayTaskList(storage_.tasks());
            int id = UI::readInt("Enter Task ID to delay: ", 1, 100000);
            int hours = UI::readInt("How many hours to push the deadline? ", 1, 720);

            UI::clearScreen();
            SimulationOutcome outcome = engine_.simulateDelayTask(storage_.tasks(), userState_, id, hours);
            UI::displaySimulationComparison(outcome);
            UI::pause("Press [Enter] to return to Dashboard...");
        } else if (sub == 3) {
            UI::clearScreen();
            UI::printHeader("SIMULATE: FINISH TASK FIRST");
            UI::displayTaskList(storage_.tasks());
            int id = UI::readInt("Enter Task ID to complete first: ", 1, 100000);

            UI::clearScreen();
            SimulationOutcome outcome = engine_.simulateCompleteFirst(storage_.tasks(), userState_, id);
            UI::displaySimulationComparison(outcome);
            UI::pause("Press [Enter] to return to Dashboard...");
        }
    }

    void handleUpdateState() {
        UI::clearScreen();
        UI::printHeader("CHECK-IN: UPDATE COGNITIVE & HARDWARE STATE");
        std::cout << "Help JARVIS adjust to how you are feeling right now:\n\n";

        int e = UI::readInt("  1. How is your energy level right now? (0-100%): ", 0, 100);
        int s = UI::readInt("  2. How stressed do you feel? (0-100%): ", 0, 100);
        int t = UI::readInt("  3. How many minutes of focus time do you have? ", 0, 10000);
        int b = UI::readInt("  4. What is your laptop/device battery level? (0-100%): ", 0, 100);

        userState_.setEnergy(e);
        userState_.setStress(s);
        userState_.setAvailableTime(t);
        userState_.setBatteryPercent(b);

        std::cout << "\n\033[32m[OK] Personal state updated! JARVIS will now adapt recommendations to this state.\033[0m\n";
        UI::pause("Press [Enter] to return to Dashboard...");
    }

    void handleHistory() {
        UI::clearScreen();
        auto hist = storage_.loadHistory();
        UI::displayHistory(hist);
        UI::pause("Press [Enter] to return to Dashboard...");
    }
};

} // namespace jarvis

int main() {
    jarvis::JarvisApp app;
    app.run();
    return 0;
}
