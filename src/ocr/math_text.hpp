#pragma once

#include <algorithm>
#include <cctype>
#include <string>
#include <utility>
#include <vector>

namespace Vektorix {

class MathTextNormalizer {
public:
    static std::string normalize(std::string text) {
        replaceAll(text, "\r", "\n");
        replaceAll(text, "\\(", "");
        replaceAll(text, "\\)", "");
        replaceAll(text, "\\[", "");
        replaceAll(text, "\\]", "");

        const std::vector<std::pair<std::string, std::string>> symbols = {
            {"\\left", ""}, {"\\right", ""}, {"\\displaystyle", ""},
            {"\\cdot", "*"}, {"\\times", "*"}, {"\\div", "/"},
            {"\\pi", "pi"}, {"π", "pi"}, {"×", "*"}, {"·", "*"},
            {"÷", "/"}, {"√", "sqrt"}, {"−", "-"}, {"–", "-"}, {"—", "-"},
            {"≤", "<="}, {"≥", ">="}, {"∞", "infinity"},
            {"⁰", "^0"}, {"¹", "^1"}, {"²", "^2"}, {"³", "^3"},
            {"⁴", "^4"}, {"⁵", "^5"}, {"⁶", "^6"}, {"⁷", "^7"},
            {"⁸", "^8"}, {"⁹", "^9"}, {"⁻", "-"}
        };
        for (const auto& symbol : symbols) replaceAll(text, symbol.first, symbol.second);
        replaceAll(text, "^-^", "^-");
        replaceAll(text, "-^", "^-");

        normalizeFractions(text);
        normalizeRoots(text);
        normalizeBracedExponents(text);
        replaceAll(text, "\\sin", "sin");
        replaceAll(text, "\\cos", "cos");
        replaceAll(text, "\\tan", "tan");
        replaceAll(text, "\\ln", "ln");
        replaceAll(text, "\\log", "log");
        replaceAll(text, "\\exp", "exp");
        replaceAll(text, "\\cdot", "*");
        replaceAll(text, "\\,", "");
        replaceAll(text, "\\!", "");
        replaceAll(text, "$", "");
        normalizeFunctionPowers(text);
        normalizeFactorials(text);
        return trim(text);
    }

private:
    static void replaceAll(std::string& text, const std::string& from, const std::string& to) {
        if (from.empty()) return;
        std::size_t position = 0;
        while ((position = text.find(from, position)) != std::string::npos) {
            text.replace(position, from.size(), to);
            position += to.size();
        }
    }

    static bool readGroup(const std::string& text, std::size_t open, std::string& content,
                          std::size_t& after) {
        if (open >= text.size() || text[open] != '{') return false;
        int depth = 1;
        std::size_t close = open + 1;
        for (; close < text.size() && depth > 0; ++close) {
            if (text[close] == '{') ++depth;
            else if (text[close] == '}') --depth;
        }
        if (depth != 0) return false;
        content = text.substr(open + 1, close - open - 2);
        after = close;
        return true;
    }

    static void normalizeFractions(std::string& text) {
        const std::string command = "\\frac";
        std::size_t position = 0;
        while ((position = text.find(command, position)) != std::string::npos) {
            std::string numerator, denominator;
            std::size_t numeratorEnd = 0, denominatorEnd = 0;
            const std::size_t numeratorOpen = text.find('{', position + command.size());
            if (numeratorOpen == std::string::npos ||
                !readGroup(text, numeratorOpen, numerator, numeratorEnd) ||
                !readGroup(text, numeratorEnd, denominator, denominatorEnd)) {
                position += command.size();
                continue;
            }
            text.replace(position, denominatorEnd - position,
                         "(" + numerator + ")/(" + denominator + ")");
            position += numerator.size() + denominator.size() + 5;
        }
    }

    static void normalizeRoots(std::string& text) {
        const std::string command = "\\sqrt";
        std::size_t position = 0;
        while ((position = text.find(command, position)) != std::string::npos) {
            std::string radicand;
            std::size_t after = 0;
            const std::size_t open = text.find('{', position + command.size());
            if (open == std::string::npos || !readGroup(text, open, radicand, after)) {
                text.replace(position, command.size(), "sqrt");
                position += 4;
                continue;
            }
            text.replace(position, after - position, "sqrt(" + radicand + ")");
            position += radicand.size() + 6;
        }
    }

    static void normalizeBracedExponents(std::string& text) {
        std::size_t position = 0;
        while ((position = text.find('^', position)) != std::string::npos) {
            std::size_t open = position + 1;
            while (open < text.size() && std::isspace(static_cast<unsigned char>(text[open]))) ++open;
            if (open >= text.size() || text[open] != '{') {
                ++position;
                continue;
            }
            std::string exponent;
            std::size_t after = 0;
            if (!readGroup(text, open, exponent, after)) {
                ++position;
                continue;
            }
            text.replace(position, after - position, "^(" + exponent + ")");
            position += exponent.size() + 3;
        }
    }

    static void normalizeFunctionPowers(std::string& text) {
        const char* functions[] = {"sin", "cos", "tan"};
        for (const char* function : functions) {
            std::size_t position = 0;
            while ((position = text.find(std::string(function) + "^", position)) != std::string::npos) {
                const std::size_t exponentStart = position + std::string(function).size() + 1;
                std::size_t exponentEnd = exponentStart;
                while (exponentEnd < text.size() &&
                       std::isdigit(static_cast<unsigned char>(text[exponentEnd]))) ++exponentEnd;
                std::size_t argumentStart = exponentEnd;
                while (argumentStart < text.size() &&
                       std::isspace(static_cast<unsigned char>(text[argumentStart]))) ++argumentStart;
                if (exponentEnd == exponentStart || argumentStart >= text.size()) {
                    position = exponentStart;
                    continue;
                }

                std::size_t argumentEnd = argumentStart;
                if (text[argumentStart] == 'x') {
                    ++argumentEnd;
                } else if (text[argumentStart] == '(') {
                    int depth = 0;
                    do {
                        if (text[argumentEnd] == '(') ++depth;
                        else if (text[argumentEnd] == ')') --depth;
                        ++argumentEnd;
                    } while (argumentEnd < text.size() && depth > 0);
                    if (depth != 0) {
                        position = argumentStart;
                        continue;
                    }
                } else {
                    position = argumentStart;
                    continue;
                }

                const std::string exponent = text.substr(exponentStart, exponentEnd - exponentStart);
                const std::string argument = text.substr(argumentStart, argumentEnd - argumentStart);
                const std::string replacement = std::string(function) + "(" + argument + ")^" + exponent;
                text.replace(position, argumentEnd - position, replacement);
                position += replacement.size();
            }
        }
    }

    static void normalizeFactorials(std::string& text) {
        std::size_t position = 0;
        while ((position = text.find('!', position)) != std::string::npos) {
            std::size_t start = position;
            if (start == 0) {
                ++position;
                continue;
            }
            if (text[start - 1] == ')') {
                int depth = 1;
                --start;
                while (start > 0 && depth > 0) {
                    --start;
                    if (text[start] == ')') ++depth;
                    else if (text[start] == '(') --depth;
                }
                if (depth != 0) {
                    ++position;
                    continue;
                }
            } else {
                while (start > 0 &&
                       (std::isdigit(static_cast<unsigned char>(text[start - 1])) || text[start - 1] == '.')) {
                    --start;
                }
                if (start == position) {
                    ++position;
                    continue;
                }
            }
            const std::string operand = text.substr(start, position - start);
            const std::string replacement = "fact(" + operand + ")";
            text.replace(start, position + 1 - start, replacement);
            position = start + replacement.size();
        }
    }

    static std::string trim(std::string text) {
        const auto first = std::find_if_not(text.begin(), text.end(),
            [](unsigned char ch) { return std::isspace(ch); });
        const auto last = std::find_if_not(text.rbegin(), text.rend(),
            [](unsigned char ch) { return std::isspace(ch); }).base();
        if (first >= last) return {};
        return std::string(first, last);
    }
};

} // namespace Vektorix
