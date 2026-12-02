#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace minilang {

// Persistent REPL input history. One entry per line on disk; embedded newlines and
// backslashes are escaped so multi-line entries round-trip intact.
class ReplHistory {
public:
    explicit ReplHistory(std::string path = "data/repl_history.db", std::size_t maxEntries = 500);

    bool load();
    bool save() const;

    // Ignores blank entries and immediate duplicates; keeps at most maxEntries.
    void add(const std::string& entry);
    void clear() { entries_.clear(); }
    const std::vector<std::string>& entries() const { return entries_; }

    static std::string encode(const std::string& entry);
    static std::string decode(const std::string& line);

private:
    void trim();

    std::string path_;
    std::size_t maxEntries_;
    std::vector<std::string> entries_;
};

} // namespace minilang
