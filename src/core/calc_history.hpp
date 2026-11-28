#pragma once
#include <fstream>
#include <vector>
#include <string>
#include <filesystem>
#include <algorithm>

namespace Vektorix::CalcHistory {

struct Entry {
    std::string expression;
    std::string result;
    std::string timestamp;
};

inline std::string sanitize(const std::string& s) {
    std::string out = s;
    std::replace(out.begin(), out.end(), '|', '/');
    std::replace(out.begin(), out.end(), '\n', ' ');
    std::replace(out.begin(), out.end(), '\r', ' ');
    return out;
}

inline void saveToFile(const std::string& path,
                       const std::vector<Entry>& history) {
    std::ofstream f(path);
    if (!f) return;
    for (const auto& e : history) {
        f << sanitize(e.expression) << "|" << sanitize(e.result) << "|" << e.timestamp << "\n";
    }
}

inline std::vector<Entry> loadFromFile(const std::string& path) {
    std::vector<Entry> result;
    std::ifstream f(path);
    if (!f) return result;
    std::string line;
    while (std::getline(f, line)) {
        auto p1 = line.find('|');
        auto p2 = line.rfind('|');
        if (p1 == std::string::npos || p2 == p1 || p2 == std::string::npos) continue;
        Entry e;
        e.expression = line.substr(0, p1);
        e.result = line.substr(p1 + 1, p2 - p1 - 1);
        e.timestamp = line.substr(p2 + 1);
        if (!e.expression.empty()) result.push_back(e);
    }
    return result;
}

} // namespace Vektorix::CalcHistory