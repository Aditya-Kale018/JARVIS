#include "simulation/WhatIfSimulator.hpp"

#include <algorithm>

namespace jarvis {

namespace {
Task* findMutable(std::vector<Task>& tasks, int id) {
    for (auto& t : tasks) {
        if (t.id() == id) return &t;
    }
    return nullptr;
}
} // namespace

SimulationOutcome WhatIfSimulator::run(std::vector<Task> tasksCopy,
                                        UserState stateCopy,
                                        const Hypothetical& hypothetical,
                                        const DecisionEngine& engine) const {
    SimulationOutcome outcome;
    int computedAvailable = stateCopy.availableTimeMinutes();

    switch (hypothetical.type) {
        case HypotheticalType::CHANGE_STATE: {
            if (hypothetical.newState.has_value()) {
                stateCopy = *hypothetical.newState;
                computedAvailable = stateCopy.availableTimeMinutes();
            }
            outcome.impactNotes.push_back("Simulated a change to your current state.");
            break;
        }
        case HypotheticalType::DELAY_TASK: {
            if (hypothetical.targetTaskId.has_value()) {
                Task* target = findMutable(tasksCopy, *hypothetical.targetTaskId);
                if (target && target->deadline().has_value()) {
                    int minutes = hypothetical.delayMinutes.value_or(24 * 60); // default: delay by 1 day
                    target->setDeadline(*target->deadline() + std::chrono::minutes(minutes));
                    outcome.impactNotes.push_back("\"" + target->title() +
                        "\" deadline pushed back by " + std::to_string(minutes) + " minutes.");
                } else if (target) {
                    outcome.impactNotes.push_back("\"" + target->title() +
                        "\" has no deadline to delay; hypothetical had no effect.");
                }
            }
            break;
        }
        case HypotheticalType::COMPLETE_TASK_FIRST: {
            if (hypothetical.targetTaskId.has_value()) {
                Task* target = findMutable(tasksCopy, *hypothetical.targetTaskId);
                if (target) {
                    computedAvailable = stateCopy.availableTimeMinutes() - target->estimatedDurationMinutes();
                    stateCopy.setAvailableTimeMinutes(std::max(0, computedAvailable));
                    target->markCompleted(stateCopy.currentTime());
                    outcome.impactNotes.push_back("Completed \"" + target->title() + "\" first (" +
                        std::to_string(target->estimatedDurationMinutes()) + " min consumed).");
                }
            }
            break;
        }
        case HypotheticalType::SKIP_TASK: {
            if (hypothetical.targetTaskId.has_value()) {
                Task* target = findMutable(tasksCopy, *hypothetical.targetTaskId);
                if (target) {
                    // Reopen-safe exclusion: mark completed in the copy only, which
                    // removes it from PENDING ranking without affecting real data.
                    target->markCompleted(stateCopy.currentTime());
                    outcome.impactNotes.push_back("\"" + target->title() + "\" skipped for this simulation.");
                }
            }
            break;
        }
    }

    outcome.simulatedAvailableMinutes = computedAvailable;
    DecisionResult result = engine.evaluate(tasksCopy, stateCopy);
    outcome.recommendation = result.recommendation;
    return outcome;
}

} // namespace jarvis
