#include "ui/ReplHistory.hpp"

#include <filesystem>
#include <fstream>
#include <utility>

namespace minilang {

ReplHistory::ReplHistory(std::string path, std::size_t maxEntries) : path_(std::move(path)), maxEntries_(maxEntries) {}

bool ReplHistory::load() {
    std::ifstream in(path_);
    if (!in) {
        return false;
    }
    entries_.clear();
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty()) {
            entries_.push_back(decode(line));
        }
    }
    trim();
    return true;
}

bool ReplHistory::save() const {
    const std::filesystem::path parent = std::filesystem::path(path_).parent_path();
    if (!parent.empty()) {
        std::error_code ignored;
        std::filesystem::create_directories(parent, ignored);
    }
    std::ofstream out(path_, std::ios::trunc);
    if (!out) {
        return false;
    }
    for (const auto& entry : entries_) {
        out << encode(entry) << '\n';
    }
    return static_cast<bool>(out);
}

void ReplHistory::add(const std::string& entry) {
    if (entry.find_first_not_of(" \t\r\n") == std::string::npos) {
        return;
    }
    if (!entries_.empty() && entries_.back() == entry) {
        return;
    }
    entries_.push_back(entry);
    trim();
}

std::string ReplHistory::encode(const std::string& entry) {
    std::string out;
    for (const char c : entry) {
        if (c == '\\') {
            out += "\\\\";
        } else if (c == '\n') {
            out += "\\n";
        } else {
            out += c;
        }
    }
    return out;
}

std::string ReplHistory::decode(const std::string& line) {
    std::string out;
    for (std::size_t i = 0; i < line.size(); ++i) {
        if (line[i] == '\\' && i + 1 < line.size()) {
            const char next = line[++i];
            out += next == 'n' ? '\n' : next;
        } else {
            out += line[i];
        }
    }
    return out;
}

void ReplHistory::trim() {
    if (entries_.size() > maxEntries_) {
        entries_.erase(entries_.begin(), entries_.end() - static_cast<std::ptrdiff_t>(maxEntries_));
    }
}

} // namespace minilang
