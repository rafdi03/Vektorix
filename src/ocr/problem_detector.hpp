#pragma once

#include <cctype>
#include <regex>
#include <string>
#include <vector>

namespace Vektorix {

struct NumberedProblem {
    int number = 0;
    std::string text;
};

class ProblemDetector {
public:
    static std::vector<NumberedProblem> splitNumberedProblems(const std::string& text) {
        static const std::regex marker(R"(^\s*(\d{1,2})\s*[.)]\s*(.*)$)");
        std::vector<NumberedProblem> problems;
        std::size_t lineStart = 0;
        while (lineStart <= text.size()) {
            const std::size_t lineEnd = text.find('\n', lineStart);
            const std::string line = text.substr(lineStart,
                lineEnd == std::string::npos ? std::string::npos : lineEnd - lineStart);
            std::smatch match;
            if (std::regex_match(line, match, marker)) {
                problems.push_back({std::stoi(match[1].str()), match[2].str()});
            } else if (!problems.empty() && !trim(line).empty()) {
                problems.back().text += "\n" + trim(line);
            }
            if (lineEnd == std::string::npos) break;
            lineStart = lineEnd + 1;
        }
        return problems;
    }

    static std::string classify(const std::string& problem) {
        const std::string text = lowercase(problem);
        if (containsAny(text, {"d^2y", "d2y", "d²y", "persamaan diferensial", "differential equation"}))
            return "differential_equation";
        if (containsAny(text, {"dy/dx", "d/dx", "turunan", "derivative"})) return "derivative";
        if (containsAny(text, {"matriks", "matrix", "a^-1", "a-1b"})) return "matrix";
        if (containsAny(text, {"bilangan kompleks", "kompleks"}) ||
            containsAny(text, {"i)", "i)^", "i^", "i/(", "+i", "-i"})) return "complex";
        if (text.find('!') != std::string::npos && text.find("...") != std::string::npos)
            return "factorial_sum";
        if (containsAny(text, {"lim", "limit"})) return "limit";
        if (containsAny(text, {"det", "determinan", "determinant"})) return "determinant";
        if (containsAny(text, {"sum", "sigma", "∑", "Σ", "deret"})) {
            if (containsAny(text, {"infinity", "∞", "oo", "infty"})) return "series";
            return "finite_series";
        }
        if (containsAny(text, {"integral", "∫"})) {
            if (containsAny(text, {"infinity", "∞", "oo"})) return "improper_integral";
            if (containsAny(text, {"tentu", "from", "to", "π/2", "pi/2", "_0"}))
                return "integral";
            return "integral_indefinite";
        }
        if (containsAny(text, {"e v", "ev", "panjang gelombang", "photon", "fotonnya"}))
            return "photon_energy";
        if (containsAny(text, {"selesaikan untuk x", "solve for x", "akar real", "find root", "root of"}))
            return "root";
        if (containsAny(text, {"notasi ilmiah", "scientific notation"})) return "scientific_numeric";
        if (text.find('=') != std::string::npos) return "equation";
        return "expression";
    }

private:
    static std::string trim(const std::string& value) {
        const std::size_t first = value.find_first_not_of(" \t\r");
        if (first == std::string::npos) return {};
        return value.substr(first, value.find_last_not_of(" \t\r") - first + 1);
    }

    static std::string lowercase(std::string value) {
        for (char& ch : value) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        return value;
    }

    static bool containsAny(const std::string& text, const std::vector<std::string>& needles) {
        for (const std::string& needle : needles) {
            if (text.find(needle) != std::string::npos) return true;
        }
        return false;
    }
};

} // namespace Vektorix
