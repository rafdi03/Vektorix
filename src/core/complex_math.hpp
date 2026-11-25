#pragma once

#include "ast.hpp"
#include "parser.hpp"

#include <cmath>
#include <cctype>
#include <complex>
#include <cstdlib>
#include <limits>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <string>

namespace Vektorix {

struct ComplexExpressionResult {
    bool success = false;
    std::complex<double> value = {};
    std::string errorMessage;
};

class ComplexExpressionEngine {
public:
    static ComplexExpressionResult evaluate(const std::string& expression) {
        ComplexExpressionResult result;
        try {
            ComplexExpressionEngine parser(expression);
            result.value = parser.parseExpression();
            parser.skipSpaces();
            if (parser.position_ != expression.size())
                throw std::runtime_error("Karakter kompleks tidak valid dekat posisi " +
                                         std::to_string(parser.position_ + 1));
            result.success = true;
        } catch (const std::exception& error) {
            result.errorMessage = error.what();
        }
        return result;
    }

    // ------------------------------------------------------------------
    // Evaluasi kompleks berbasis AST: parse sekali, evaluasi berkali-kali.
    // Dipakai oleh visualisasi domain coloring 4D (satu evaluasi per piksel).
    // ------------------------------------------------------------------
    struct ParsedComplexExpr {
        std::shared_ptr<ASTNode> ast;
        std::string variable = "z";
    };

    static ParsedComplexExpr parseWithVariable(const std::string& expression,
                                               const std::string& variable = "z") {
        ParsedComplexExpr parsed;
        parsed.variable = variable;
        parsed.ast = Parser::parse(expression);
        return parsed;
    }

    static ComplexExpressionResult evaluateAt(const ParsedComplexExpr& parsed,
                                              std::complex<double> value) {
        ComplexExpressionResult result;
        try {
            if (!parsed.ast) throw std::runtime_error("Ekspresi kompleks kosong.");
            result.value = walkNode(parsed.ast, parsed.variable, value);
            result.success = true;
        } catch (const std::exception& error) {
            result.success = false;
            result.errorMessage = error.what();
            result.value = {std::numeric_limits<double>::quiet_NaN(),
                            std::numeric_limits<double>::quiet_NaN()};
        }
        return result;
    }

private:
    static std::string lowerCopy(std::string text) {
        for (char& ch : text)
            ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        return text;
    }

    static std::complex<double> walkNode(const std::shared_ptr<ASTNode>& node,
                                         const std::string& variable,
                                         const std::complex<double>& value) {
        using C = std::complex<double>;
        if (!node) throw std::runtime_error("Ekspresi kompleks terpotong.");

        switch (node->type) {
        case NodeType::NUMBER:
            return C{node->value, 0.0};

        case NodeType::PARENTHESES:
            return walkNode(node->left, variable, value);

        case NodeType::PLACEHOLDER:
            throw std::runtime_error("Ekspresi kompleks memiliki kotak kosong.");

        case NodeType::VARIABLE: {
            const std::string name = lowerCopy(node->text);
            if (name == lowerCopy(variable)) return value;
            if (name == "i") return C{0.0, 1.0};
            if (name == "pi") return C{std::numbers::pi_v<double>, 0.0};
            if (name == "e") return C{std::numbers::e_v<double>, 0.0};
            if (name == "g") return C{9.80665, 0.0};
            if (name == "c") return C{299792458.0, 0.0};
            if (name == "eps0") return C{8.8541878128e-12, 0.0};
            if (name == "mu0") return C{1.25663706212e-6, 0.0};
            if (name == "qe") return C{1.602176634e-19, 0.0};
            if (name == "h") return C{6.62607015e-34, 0.0};
            if (name == "hbar") return C{1.054571817e-34, 0.0};
            if (name == "kb") return C{1.380649e-23, 0.0};
            if (name == "me") return C{9.1093837015e-31, 0.0};
            if (name == "mp") return C{1.67262192369e-27, 0.0};
            if (name == "r") return C{8.314462618, 0.0};
            if (name == "na") return C{6.02214076e23, 0.0};
            if (name == "ans") return C{0.0, 0.0};
            throw std::runtime_error("Variabel tidak dikenal: " + node->text);
        }

        case NodeType::UNARY_FUNC: {
            const std::string fn = lowerCopy(node->text);
            const C a = walkNode(node->left, variable, value);

            if (fn == "sin") return std::sin(a);
            if (fn == "cos") return std::cos(a);
            if (fn == "tan") return std::tan(a);
            if (fn == "asin") return std::asin(a);
            if (fn == "acos") return std::acos(a);
            if (fn == "atan") return std::atan(a);
            if (fn == "sinh") return std::sinh(a);
            if (fn == "cosh") return std::cosh(a);
            if (fn == "tanh") return std::tanh(a);
            if (fn == "asinh") return std::asinh(a);
            if (fn == "acosh") return std::acosh(a);
            if (fn == "atanh") return std::atanh(a);
            if (fn == "sqrt") return std::sqrt(a);
            if (fn == "cbrt") return std::pow(a, C{1.0 / 3.0, 0.0});
            if (fn == "exp") return std::exp(a);
            if (fn == "ln") return std::log(a);
            if (fn == "log") return std::log(a) / std::log(C{10.0, 0.0});
            if (fn == "abs") return C{std::abs(a), 0.0};
            if (fn == "conj") return std::conj(a);
            if (fn == "re") return C{a.real(), 0.0};
            if (fn == "im") return C{a.imag(), 0.0};
            if (fn == "arg") return C{std::arg(a), 0.0};
            if (fn == "fact") {
                if (!std::isfinite(a.real()) || a.imag() != 0.0 ||
                    a.real() < 0.0 || std::floor(a.real()) != a.real())
                    throw std::runtime_error("Faktorial kompleks hanya untuk bilangan bulat tak negatif.");
                if (a.real() > 170.0)
                    throw std::runtime_error("Faktorial melebihi batas presisi (maks 170).");
                double f = 1.0;
                for (int n = 2; n <= static_cast<int>(a.real()); ++n) f *= n;
                return C{f, 0.0};
            }
            if (fn == "floor" || fn == "ceil" || fn == "round") {
                if (a.imag() != 0.0)
                    throw std::runtime_error("Fungsi " + fn + " hanya untuk bilangan real.");
                if (fn == "floor") return C{std::floor(a.real()), 0.0};
                if (fn == "ceil") return C{std::ceil(a.real()), 0.0};
                return C{std::round(a.real()), 0.0};
            }
            throw std::runtime_error("Fungsi kompleks tidak didukung: " + node->text);
        }

        case NodeType::NTH_ROOT: {
            const C degree = walkNode(node->left, variable, value);
            const C radicand = walkNode(node->right, variable, value);
            if (std::abs(degree) == 0.0)
                throw std::runtime_error("Derajat akar tidak boleh nol.");
            return std::pow(radicand, C{1.0, 0.0} / degree);
        }

        case NodeType::BINARY_OP: {
            const C l = walkNode(node->left, variable, value);
            const C r = walkNode(node->right, variable, value);
            if (node->text == "+") return l + r;
            if (node->text == "-") return l - r;
            if (node->text == "*") return l * r;
            if (node->text == "/") return l / r;   // biarkan inf/nan untuk pole
            if (node->text == "^") return std::pow(l, r);
            if (node->text == "%") {
                if (l.imag() != 0.0 || r.imag() != 0.0 || r.real() == 0.0)
                    throw std::runtime_error("Modulo hanya untuk bilangan real tak nol.");
                return C{std::fmod(l.real(), r.real()), 0.0};
            }
            throw std::runtime_error("Operator kompleks tidak didukung: " + node->text);
        }
        }

        throw std::runtime_error("Tipe ekspresi kompleks tidak dikenal.");
    }

    explicit ComplexExpressionEngine(const std::string& expression) : expression_(expression) {}

    std::complex<double> parseExpression() {
        auto value = parseTerm();
        while (true) {
            skipSpaces();
            if (consume('+')) value += parseTerm();
            else if (consume('-')) value -= parseTerm();
            else return value;
        }
    }

    std::complex<double> parseTerm() {
        auto value = parseUnary();
        while (true) {
            skipSpaces();
            if (consume('*')) {
                value *= parseUnary();
            } else if (consume('/')) {
                const auto divisor = parseUnary();
                if (std::abs(divisor) == 0.0) throw std::runtime_error("Pembagian kompleks dengan nol.");
                value /= divisor;
            } else if (startsFactor()) {
                value *= parseUnary();
            } else {
                return value;
            }
        }
    }

    std::complex<double> parseUnary() {
        skipSpaces();
        if (consume('+')) return parseUnary();
        if (consume('-')) return -parseUnary();
        return parsePower();
    }

    std::complex<double> parsePower() {
        auto base = parseFactor();
        skipSpaces();
        if (consume('^')) {
            const auto exponent = parseUnary();
            if (exponent.imag() != 0.0 || !std::isfinite(exponent.real()) ||
                std::floor(exponent.real()) != exponent.real() ||
                std::abs(exponent.real()) > 10000.0)
                throw std::runtime_error("Pangkat bilangan kompleks harus berupa integer hingga 10000.");
            base = std::pow(base, static_cast<int>(exponent.real()));
        }
        if (!std::isfinite(base.real()) || !std::isfinite(base.imag()))
            throw std::runtime_error("Hasil kompleks di luar rentang.");
        return base;
    }

    std::complex<double> parseFactor() {
        skipSpaces();
        if (consume('(')) {
            auto value = parseExpression();
            skipSpaces();
            if (!consume(')')) throw std::runtime_error("Kurung tutup ')' hilang.");
            return value;
        }
        if (position_ < expression_.size() &&
            (expression_[position_] == 'i' || expression_[position_] == 'I')) {
            ++position_;
            return {0.0, 1.0};
        }
        if (position_ >= expression_.size()) throw std::runtime_error("Ekspresi kompleks terpotong.");

        char* end = nullptr;
        const char* begin = expression_.c_str() + position_;
        const double number = std::strtod(begin, &end);
        if (end == begin || !std::isfinite(number))
            throw std::runtime_error("Angka kompleks tidak valid dekat posisi " +
                                     std::to_string(position_ + 1));
        position_ += static_cast<std::size_t>(end - begin);
        return {number, 0.0};
    }

    bool startsFactor() {
        if (position_ >= expression_.size()) return false;
        const char ch = expression_[position_];
        return ch == '(' || ch == 'i' || ch == 'I' ||
               std::isdigit(static_cast<unsigned char>(ch)) || ch == '.';
    }

    bool consume(char expected) {
        if (position_ < expression_.size() && expression_[position_] == expected) {
            ++position_;
            return true;
        }
        return false;
    }

    void skipSpaces() {
        while (position_ < expression_.size() &&
               std::isspace(static_cast<unsigned char>(expression_[position_]))) ++position_;
    }

    const std::string& expression_;
    std::size_t position_ = 0;
};

} // namespace Vektorix
