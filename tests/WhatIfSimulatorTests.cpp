#include "TestFramework.hpp"

#include "core/TaskManager.hpp"
#include "engine/DecisionEngine.hpp"
#include "simulation/WhatIfSimulator.hpp"

using namespace jarvis;

// T15
JARVIS_TEST(WhatIfSimulator_DelayHypothetical_RealDataUnchanged) {
    TaskManager manager;
    auto deadline = std::chrono::system_clock::now() + std::chrono::hours(24);
    manager.addTask(Task(manager.nextId(), "Real Task", "", TaskCategory::ACADEMIC, Priority::HIGH, 80,
                          deadline, 30, 10, EnergyLevel::LOW, false, {}, {}, TaskStatus::PENDING,
                          std::chrono::system_clock::now(), std::nullopt));

    UserState state(50, 50, 100, 100, std::chrono::system_clock::now());
    DecisionEngine engine;

    Hypothetical hyp;
    hyp.type = HypotheticalType::DELAY_TASK;
    hyp.targetTaskId = 1;
    hyp.delayMinutes = 60 * 24 * 10;

    WhatIfSimulator simulator;
    SimulationOutcome outcome = simulator.run(manager.raw(), state, hyp, engine);
    (void)outcome;

    // The real TaskManager's copy of the task must be untouched.
    const Task* realTask = manager.findById(1);
    ASSERT_TRUE(realTask != nullptr);
    ASSERT_TRUE(realTask->deadline().has_value());
    ASSERT_TRUE(*realTask->deadline() == deadline);
}

JARVIS_TEST(WhatIfSimulator_CompleteFirst_ProducesDeficitWhenOverBudget) {
    TaskManager manager;
    manager.addTask(Task(manager.nextId(), "Movie", "", TaskCategory::PERSONAL, Priority::LOW, 10,
                          std::nullopt, 120, 5, EnergyLevel::LOW, false, {}, {}, TaskStatus::PENDING,
                          std::chrono::system_clock::now(), std::nullopt));

    UserState state(50, 50, 90, 100, std::chrono::system_clock::now());
    DecisionEngine engine;

    Hypothetical hyp;
    hyp.type = HypotheticalType::COMPLETE_TASK_FIRST;
    hyp.targetTaskId = 1;

    WhatIfSimulator simulator;
    SimulationOutcome outcome = simulator.run(manager.raw(), state, hyp, engine);
    ASSERT_EQ(outcome.simulatedAvailableMinutes, -30);

    // Real state must remain untouched.
    ASSERT_EQ(state.availableTimeMinutes(), 90);
}
