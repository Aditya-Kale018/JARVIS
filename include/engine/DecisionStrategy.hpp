#pragma once

#include <string>

namespace jarvis {

// Thin weight-profile struct (PRD §20) — deliberately not a parallel rule
// system, to avoid double abstraction on top of the already-polymorphic Rule
// hierarchy.
struct StrategyWeights {
    double deadline;
    double priority;
    double importance;
    double time;
    double energy;
    double battery;
    double emergency;
};

class DecisionStrategy {
public:
    virtual StrategyWeights weights() const = 0;
    virtual std::string name() const = 0;
    virtual ~DecisionStrategy() = default;
};

} // namespace jarvis
