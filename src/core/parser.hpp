#pragma once
#include "ast.hpp"
#include <cstdint>
#include <cctype>
#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>

namespace Vektorix {

class Parser {
public:
    static std::shared_ptr<ASTNode> parse(const std::string& expr) {
        if (expr.empty()) throw std::runtime_error("Ekspresi kosong");
        std::vector<std::string> tokens = tokenize(expr);
        size_t pos = 0;
        auto ast = parseExpression(tokens, pos);
        if (pos != tokens.size()) throw std::runtime_error("Ekspresi tidak valid dekat: " + tokens[pos]);
        return ast;
    }

private:
    static bool isFunction(const std::string& token) {
        return token == "sin" || token == "cos" || token == "tan" ||
               token == "asin" || token == "acos" || token == "atan" ||
               token == "sinh" || token == "cosh" || token == "tanh" ||
               token == "asinh" || token == "acosh" || token == "atanh" ||
               token == "sqrt" || token == "cbrt" || token == "root" ||
               token == "ln" || token == "log" || token == "abs" ||
               token == "conj" || token == "re" || token == "im" || token == "arg" ||
               token == "exp" || token == "fact" || token == "floor" ||
               token == "ceil" || token == "round";
    }

    static std::vector<std::string> tokenize(const std::string& expr) {
        std::vector<std::string> tokens;
        size_t i = 0;
        while (i < expr.size()) {
            if (std::isspace(static_cast<unsigned char>(expr[i]))) {
                i++;
                continue;
            }

            // Dukungan bilangan Hexadecimal (0x...) dan Binary (0b...) ala Qalculate / C++ Embedded
            if (i + 1 < expr.size() && expr[i] == '0' && (expr[i + 1] == 'x' || expr[i + 1] == 'X')) {
                i += 2;
                std::string hexStr;
                while (i < expr.size() && std::isxdigit(static_cast<unsigned char>(expr[i]))) {
                    hexStr += expr[i++];
                }
                if (hexStr.empty()) throw std::runtime_error("Format Hexadecimal 0x tidak valid");
                uint64_t val = std::stoull(hexStr, nullptr, 16);
                tokens.push_back(std::to_string(static_cast<double>(val)));
                continue;
            }
            if (i + 1 < expr.size() && expr[i] == '0' && (expr[i + 1] == 'b' || expr[i + 1] == 'B')) {
                i += 2;
                std::string binStr;
                while (i < expr.size() && (expr[i] == '0' || expr[i] == '1')) {
                    binStr += expr[i++];
                }
                if (binStr.empty()) throw std::runtime_error("Format Binary 0b tidak valid");
                uint64_t val = std::stoull(binStr, nullptr, 2);
                tokens.push_back(std::to_string(static_cast<double>(val)));
                continue;
            }
            if (i + 1 < expr.size() && expr[i] == '0' && (expr[i + 1] == 'o' || expr[i + 1] == 'O')) {
                i += 2;
                std::string octalStr;
                while (i < expr.size() && expr[i] >= '0' && expr[i] <= '7') {
                    octalStr += expr[i++];
                }
                if (octalStr.empty()) throw std::runtime_error("Format Oktal 0o tidak valid");
                uint64_t val = std::stoull(octalStr, nullptr, 8);
                tokens.push_back(std::to_string(static_cast<double>(val)));
                continue;
            }

            if (std::isdigit(static_cast<unsigned char>(expr[i])) || expr[i] == '.') {
                std::string num;
                bool exponentMode = false;
                while (i < expr.size()) {
                    if (std::isdigit(static_cast<unsigned char>(expr[i])) || expr[i] == '.') {
                        num += expr[i++];
                    } else if (!exponentMode && (expr[i] == 'e' || expr[i] == 'E')) {
                        num += expr[i++];
                        exponentMode = true;
                        if (i < expr.size() && (expr[i] == '+' || expr[i] == '-')) num += expr[i++];
                    } else {
                        break;
                    }
                }
                if (num.empty()) throw std::runtime_error("Angka tidak valid");
                try {
                    size_t consumed = 0;
                    double value = std::stod(num, &consumed);
                    if (consumed != num.size() || !std::isfinite(value))
                        throw std::runtime_error("Angka tidak valid");
                } catch (const std::exception&) {
                    throw std::runtime_error("Angka tidak valid: " + num);
                }
                tokens.push_back(num);
            } else if (std::isalpha(expr[i]) || expr[i] == '_') {
                std::string id;
                while (i < expr.size() && (std::isalnum(expr[i]) || expr[i] == '_')) {
                    id += expr[i++];
                }
                tokens.push_back(id);
            } else {
                tokens.push_back(std::string(1, expr[i++]));
            }
        }
        return tokens;
    }

    static bool isTokenEnd(const std::vector<std::string>& tokens, size_t pos) {
        return pos >= tokens.size();
    }

    static bool startsImplicitFactor(const std::vector<std::string>& tokens, size_t pos) {
        if (isTokenEnd(tokens, pos)) return false;
        const std::string& t = tokens[pos];
        return t == "(" || isFunction(t) || std::isdigit(t[0]) || t[0] == '.' ||
               std::isalpha(static_cast<unsigned char>(t[0])) || t[0] == '_';
    }

    static std::shared_ptr<ASTNode> parseExpression(const std::vector<std::string>& tokens, size_t& pos) {
        auto node = parseTerm(tokens, pos);
        while (pos < tokens.size() && (tokens[pos] == "+" || tokens[pos] == "-")) {
            std::string op = tokens[pos++];
            auto right = parseTerm(tokens, pos);
            node = ASTNode::makeBinary(op, node, right);
        }
        return node;
    }

    static std::shared_ptr<ASTNode> parseTerm(const std::vector<std::string>& tokens, size_t& pos) {
        auto node = parseUnary(tokens, pos);
        while (pos < tokens.size()) {
            std::string op;
            if (tokens[pos] == "*" || tokens[pos] == "/" ||
                (tokens[pos] == "%" && startsImplicitFactor(tokens, pos + 1))) {
                op = tokens[pos++];
            } else if (startsImplicitFactor(tokens, pos)) {
                op = "*";
            } else {
                break;
            }
            auto right = parseUnary(tokens, pos);
            node = ASTNode::makeBinary(op, node, right);
        }
        return node;
    }

    static std::shared_ptr<ASTNode> parseUnary(const std::vector<std::string>& tokens, size_t& pos) {
        if (pos < tokens.size() && (tokens[pos] == "+" || tokens[pos] == "-")) {
            std::string op = tokens[pos++];
            auto operand = parseUnary(tokens, pos);
            return ASTNode::makeBinary(op, ASTNode::makeNumber(0.0), operand);
        }
        return parsePower(tokens, pos);
    }

    static std::shared_ptr<ASTNode> parsePower(const std::vector<std::string>& tokens, size_t& pos) {
        auto base = parsePostfix(tokens, pos);
        if (pos < tokens.size() && tokens[pos] == "^") {
            pos++;
            auto exponent = parseUnary(tokens, pos);
            return ASTNode::makeBinary("^", base, exponent);
        }
        return base;
    }

    static std::shared_ptr<ASTNode> parseFactor(const std::vector<std::string>& tokens, size_t& pos) {
        if (isTokenEnd(tokens, pos)) throw std::runtime_error("Ekspresi terpotong");
        const std::string& token = tokens[pos];

        if (token == "?") {
            pos++;
            return ASTNode::makePlaceholder("");
        }

        if (std::isdigit(token[0]) || token[0] == '.') {
            pos++;
            return ASTNode::makeNumber(std::stod(token));
        }

        if (token == "(") {
            pos++;
            if (pos < tokens.size() && tokens[pos] == ")") {
                pos++;
                return ASTNode::makePlaceholder("");
            }
            auto node = parseExpression(tokens, pos);
            if (pos >= tokens.size() || tokens[pos] != ")")
                throw std::runtime_error("Kurung tutup ')' hilang");
            pos++;
            return ASTNode::makeParentheses(node);
        }

        if (isFunction(token)) {
            std::string fn = tokens[pos++];
            if (pos >= tokens.size() || tokens[pos] != "(")
                throw std::runtime_error("Fungsi " + fn + " membutuhkan '('");
            pos++;
            if (fn == "root") {
                std::shared_ptr<ASTNode> degree;
                if (pos < tokens.size() && tokens[pos] == ",") {
                    degree = ASTNode::makePlaceholder("n");
                } else {
                    degree = parseExpression(tokens, pos);
                }
                if (pos >= tokens.size() || tokens[pos] != ",")
                    throw std::runtime_error("root membutuhkan derajat dan radikan, dipisahkan ','");
                pos++;
                std::shared_ptr<ASTNode> radicand;
                if (pos < tokens.size() && tokens[pos] == ")") {
                    radicand = ASTNode::makePlaceholder("");
                } else {
                    radicand = parseExpression(tokens, pos);
                }
                if (pos >= tokens.size() || tokens[pos] != ")")
                    throw std::runtime_error("Kurung tutup ')' untuk root hilang");
                pos++;
                return ASTNode::makeNthRoot(degree, radicand);
            }
            auto arg = parseExpression(tokens, pos);
            if (pos >= tokens.size() || tokens[pos] != ")")
                throw std::runtime_error("Kurung tutup ')' untuk " + fn + " hilang");
            pos++;
            return ASTNode::makeFunc(fn, arg);
        }

        if (std::isalpha(token[0]) || token[0] == '_') {
            pos++;
            return ASTNode::makeVar(token);
        }

        throw std::runtime_error("Karakter tidak dikenal: " + token);
    }

    static std::shared_ptr<ASTNode> parsePostfix(const std::vector<std::string>& tokens, size_t& pos) {
        auto node = parseFactor(tokens, pos);
        while (pos < tokens.size()) {
            if (tokens[pos] == "!") {
                ++pos;
                node = ASTNode::makeFunc("fact", node);
            } else if (tokens[pos] == "%" && !startsImplicitFactor(tokens, pos + 1)) {
                ++pos;
                node = ASTNode::makeBinary("/", node, ASTNode::makeNumber(100.0));
            } else {
                break;
            }
        }
        return node;
    }
};

} // namespace Vektorix
