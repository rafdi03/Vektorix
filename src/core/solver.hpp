#pragma once
#include "ast.hpp"
#include <unordered_map>
#include <sstream>
#include <iomanip>
#include <cmath>
#include <algorithm>
#include <string>

namespace Vektorix {

class Solver {
public:
    std::unordered_map<std::string, double> constants = {
        {"pi", 3.14159265358979323846},
        {"e",  2.71828182845904523536},
        {"g",  9.80665},              // Percepatan gravitasi (m/s^2)
        {"c",  299792458.0},          // Cepat rambat cahaya (m/s)
        {"eps0", 8.8541878128e-12},   // Permitivitas ruang hampa (F/m)
        {"mu0",  1.25663706212e-6},   // Permeabilitas ruang hampa (H/m)
        {"qe",   1.602176634e-19},    // Muatan elementer elektron (C)
        {"h",    6.62607015e-34},     // Konstanta Planck (J*s)
        {"hbar", 1.054571817e-34},    // Dirac / reduced Planck (J*s)
        {"kb",   1.380649e-23},       // Konstanta Boltzmann (J/K)
        {"me",   9.1093837015e-31},   // Massa diam elektron (kg)
        {"mp",   1.67262192369e-27},  // Massa diam proton (kg)
        {"R",    8.314462618},        // Konstanta gas ideal (J/(mol*K))
        {"NA",   6.02214076e23},      // Bilangan Avogadro (1/mol)
        {"lambda", 532e-9},           // Panjang gelombang default 532 nm (m)
        {"Ans", 0.0},
    };

    SolveResult evaluate(const std::shared_ptr<ASTNode>& root, bool degreeMode = false,
                         const std::unordered_map<std::string, double>& variables = {}) {
        SolveResult res;
        try {
            if (!root) throw std::runtime_error("Ekspresi kosong");
            res.finalValue = evalNode(root, res.steps, degreeMode, variables);
            res.success = true;
        } catch (const std::exception& ex) {
            res.success = false;
            res.errorMessage = ex.what();
        }
        return res;
    }

private:
    static std::string fmt(double val) {
        std::ostringstream oss;
        oss << std::setprecision(10) << val;
        return oss.str();
    }

    double evalNode(const std::shared_ptr<ASTNode>& node, std::vector<std::string>& steps, bool deg,
                    const std::unordered_map<std::string, double>& variables) {
        if (!node) throw std::runtime_error("Ekspresi tidak lengkap");

        if (node->type == NodeType::PLACEHOLDER)
            throw std::runtime_error("Isi nilai pada kotak template terlebih dahulu");

        if (node->type == NodeType::NUMBER) {
            if (!std::isfinite(node->value)) throw std::runtime_error("Angka di luar rentang");
            return node->value;
        }

        if (node->type == NodeType::PARENTHESES) {
            return evalNode(node->left, steps, deg, variables);
        }

        if (node->type == NodeType::VARIABLE) {
            // Coba pencarian sensitif huruf terlebih dahulu
            auto variable = variables.find(node->text);
            if (variable != variables.end()) {
                if (!std::isfinite(variable->second))
                    throw std::runtime_error("Nilai variabel tidak valid: " + node->text);
                return variable->second;
            }
            // Coba pencarian case-insensitive (X == x, PI == pi, dll.)
            std::string lowerText = node->text;
            std::transform(lowerText.begin(), lowerText.end(), lowerText.begin(),
                [](unsigned char c){ return static_cast<char>(std::tolower(c)); });
            auto varLower = variables.find(lowerText);
            if (varLower != variables.end()) {
                if (!std::isfinite(varLower->second))
                    throw std::runtime_error("Nilai variabel tidak valid: " + lowerText);
                return varLower->second;
            }
            auto it = constants.find(node->text);
            if (it != constants.end()) {
                steps.push_back("Substitusi konstanta " + node->text + " = " + fmt(it->second));
                return it->second;
            }
            // Coba konstanta case-insensitive
            auto itLower = constants.find(lowerText);
            if (itLower != constants.end()) {
                steps.push_back("Substitusi konstanta " + lowerText + " = " + fmt(itLower->second));
                return itLower->second;
            }
            throw std::runtime_error("Variabel tidak dikenal: " + node->text);
        }

        if (node->type == NodeType::UNARY_FUNC) {
            double arg = evalNode(node->left, steps, deg, variables);
            double rad = deg ? (arg * 3.14159265358979323846 / 180.0) : arg;
            double out = 0.0;

            if (node->text == "sin") out = std::sin(rad);
            else if (node->text == "cos") out = std::cos(rad);
            else if (node->text == "tan") out = std::tan(rad);
            else if (node->text == "asin") { out = std::asin(arg); if (deg) out = out * 180.0 / 3.14159265358979323846; }
            else if (node->text == "acos") { out = std::acos(arg); if (deg) out = out * 180.0 / 3.14159265358979323846; }
            else if (node->text == "atan") { out = std::atan(arg); if (deg) out = out * 180.0 / 3.14159265358979323846; }
            else if (node->text == "sinh") out = std::sinh(arg);
            else if (node->text == "cosh") out = std::cosh(arg);
            else if (node->text == "tanh") out = std::tanh(arg);
            else if (node->text == "asinh") out = std::asinh(arg);
            else if (node->text == "acosh") {
                if (arg < 1.0) throw std::runtime_error("Domain acosh harus >= 1");
                out = std::acosh(arg);
            } else if (node->text == "atanh") {
                if (std::abs(arg) >= 1.0) throw std::runtime_error("Domain atanh harus di antara -1 dan 1");
                out = std::atanh(arg);
            }
            else if (node->text == "sqrt") {
                if (arg < 0) throw std::runtime_error("Akar bilangan negatif (gunakan mode kompleks)");
                out = std::sqrt(arg);
            } else if (node->text == "cbrt") {
                out = std::cbrt(arg);
            } else if (node->text == "exp") {
                out = std::exp(arg);
            } else if (node->text == "ln") {
                if (arg <= 0) throw std::runtime_error("Domain ln harus positif");
                out = std::log(arg);
            } else if (node->text == "log") {
                if (arg <= 0) throw std::runtime_error("Domain log10 harus positif");
                out = std::log10(arg);
            } else if (node->text == "abs") {
                out = std::abs(arg);
            } else if (node->text == "fact") {
                if (arg < 0.0 || std::floor(arg) != arg) throw std::runtime_error("Faktorial (fact) hanya untuk bilangan bulat tak negatif");
                if (arg > 170.0) throw std::runtime_error("Faktorial melebihi batas presisi (maks 170)");
                double fVal = 1.0;
                int n = (int)arg;
                for (int i = 2; i <= n; ++i) fVal *= (double)i;
                out = fVal;
            } else if (node->text == "floor") {
                out = std::floor(arg);
            } else if (node->text == "ceil") {
                out = std::ceil(arg);
            } else if (node->text == "round") {
                out = std::round(arg);
            } else {
                throw std::runtime_error("Fungsi tidak dikenal: " + node->text);
            }
            if ((node->text == "asin" || node->text == "acos") && std::abs(arg) > 1.0)
                throw std::runtime_error("Argumen " + node->text + " harus berada di antara -1 dan 1");
            if (!std::isfinite(out)) throw std::runtime_error("Hasil fungsi di luar domain bilangan real");

            steps.push_back("Hitung fungsi " + node->text + "(" + fmt(arg) + ") = " + fmt(out));
            return out;
        }

        if (node->type == NodeType::NTH_ROOT) {
            double degree = evalNode(node->left, steps, deg, variables);
            double radicand = evalNode(node->right, steps, deg, variables);
            if (!std::isfinite(degree) || degree == 0.0)
                throw std::runtime_error("Derajat akar tidak boleh nol");
            if (std::floor(degree) != degree)
                throw std::runtime_error("Derajat akar harus bilangan bulat");
            if (radicand < 0.0 && std::fmod(std::abs(degree), 2.0) == 0.0)
                throw std::runtime_error("Akar genap dari bilangan negatif tidak terdefinisi");
            double out = radicand < 0.0
                ? -std::pow(-radicand, 1.0 / degree)
                : std::pow(radicand, 1.0 / degree);
            if (!std::isfinite(out))
                throw std::runtime_error("Hasil akar di luar rentang bilangan real");
            steps.push_back("Akar pangkat " + fmt(degree) + " dari " + fmt(radicand) + " = " + fmt(out));
            return out;
        }

        if (node->type == NodeType::BINARY_OP) {
            double l = evalNode(node->left, steps, deg, variables);
            double r = evalNode(node->right, steps, deg, variables);
            double out = 0.0;

            if (node->text == "+") out = l + r;
            else if (node->text == "-") out = l - r;
            else if (node->text == "*") out = l * r;
            else if (node->text == "/") {
                if (r == 0.0) throw std::runtime_error("Pembagian dengan nol tidak terdefinisi");
                out = l / r;
            } else if (node->text == "%") {
                if (r == 0.0) throw std::runtime_error("Modulo dengan nol tidak terdefinisi");
                out = std::fmod(l, r);
            } else if (node->text == "^") {
                out = std::pow(l, r);
            } else {
                throw std::runtime_error("Operator tidak dikenal: " + node->text);
            }
            if (!std::isfinite(out)) throw std::runtime_error("Hasil operasi di luar rentang bilangan real");

            steps.push_back("Operasi: " + fmt(l) + " " + node->text + " " + fmt(r) + " = " + fmt(out));
            return out;
        }

        throw std::runtime_error("Tipe ekspresi tidak dikenal");
    }
};

} // namespace Vektorix