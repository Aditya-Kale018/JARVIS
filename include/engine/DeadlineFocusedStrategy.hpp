#pragma once

#include "engine/DecisionStrategy.hpp"

namespace jarvis {

// Deadline weight raised to 0.45 (PRD §20); the remaining 0.55 is
// distributed proportionally across the other six factors relative to their
// BalancedStrategy weights, so the full profile still sums to 1.0.
class DeadlineFocusedStrategy : public DecisionStrategy {
public:
    StrategyWeights weights() const override {
        const double remaining = 0.55;
        const double baseRemainingSum = 0.75; // 0.15+0.10+0.15+0.15+0.10+0.10
        const double scale = remaining / baseRemainingSum;
        return StrategyWeights{
            0.45,
            0.15 * scale,
            0.10 * scale,
            0.15 * scale,
            0.15 * scale,
            0.10 * scale,
            0.10 * scale,
        };
    }
    std::string name() const override { return "DeadlineFocused"; }
};

} // namespace jarvis
