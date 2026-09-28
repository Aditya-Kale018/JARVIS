#pragma once

#include <vector>

#include "persistence/HistoryEntry.hpp"

namespace jarvis {

// Owns HistoryEntry objects (composition, PRD §26/§27).
class HistoryManager {
public:
    void record(HistoryEntry entry) { entries_.push_back(std::move(entry)); }
    const std::vector<HistoryEntry>& list() const { return entries_; }
    void loadAll(std::vector<HistoryEntry> entries) { entries_ = std::move(entries); }

private:
    std::vector<HistoryEntry> entries_;
};

} // namespace jarvis
