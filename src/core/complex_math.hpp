#pragma once

#include <cmath>
#include <cctype>
#include <complex>
#include <cstdlib>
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

private:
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
