#pragma once

#include <string>

namespace jarvis {

// Ordered INFO < LOW < MEDIUM < HIGH < CRITICAL per PRD §15; the underlying
// int values allow direct ordering comparisons.
enum class ConflictSeverity { INFO = 0, LOW = 1, MEDIUM = 2, HIGH = 3, CRITICAL = 4 };

std::string toString(ConflictSeverity severity);

inline bool operator<(ConflictSeverity a, ConflictSeverity b) {
    return static_cast<int>(a) < static_cast<int>(b);
}
inline bool operator>(ConflictSeverity a, ConflictSeverity b) { return b < a; }
inline bool operator<=(ConflictSeverity a, ConflictSeverity b) { return !(b < a); }
inline bool operator>=(ConflictSeverity a, ConflictSeverity b) { return !(a < b); }

} // namespace jarvis
