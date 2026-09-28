#include "engine/RiskLevel.hpp"

namespace jarvis {

std::string toString(RiskLevel level) {
    switch (level) {
        case RiskLevel::LOW: return "LOW";
        case RiskLevel::MODERATE: return "MODERATE";
        case RiskLevel::ELEVATED: return "ELEVATED";
        case RiskLevel::HIGH: return "HIGH";
        case RiskLevel::CRITICAL: return "CRITICAL";
    }
    return "LOW";
}

RiskLevel riskLevelFromScore(double score0to100) {
    if (score0to100 <= 20.0) return RiskLevel::LOW;
    if (score0to100 <= 40.0) return RiskLevel::MODERATE;
    if (score0to100 <= 60.0) return RiskLevel::ELEVATED;
    if (score0to100 <= 80.0) return RiskLevel::HIGH;
    return RiskLevel::CRITICAL;
}

} // namespace jarvis
