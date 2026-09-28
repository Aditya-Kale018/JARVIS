#pragma once

#include "engine/DecisionStrategy.hpp"

namespace jarvis {

// Default strategy — matches the §17 weight table exactly.
class BalancedStrategy : public DecisionStrategy {
public:
    StrategyWeights weights() const override {
        return StrategyWeights{0.25, 0.15, 0.10, 0.15, 0.15, 0.10, 0.10};
    }
    std::string name() const override { return "Balanced"; }
};

} // namespace jarvis
