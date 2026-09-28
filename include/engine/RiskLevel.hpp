#pragma once

#include <string>

namespace jarvis {

enum class RiskLevel { LOW, MODERATE, ELEVATED, HIGH, CRITICAL };

std::string toString(RiskLevel level);
RiskLevel riskLevelFromScore(double score0to100);

} // namespace jarvis
