#pragma once
#include "parser.hpp"
#include "solver.hpp"
#include <cmath>
#include <sstream>
#include <iomanip>

namespace Vektorix {

class CalculusEngine {
public:
    static double evalAt(const std::shared_ptr<ASTNode>& function, double xVal, Solver& solver, bool deg = false) {
        auto res = solver.evaluate(function, deg, {{"x", xVal}});
        if (!res.success) throw std::runtime_error(res.errorMessage);
        return res.finalValue;
    }

    static double evalAt(const std::string& exprTemplate, double xVal, Solver& solver, bool deg = false) {
        return evalAt(Parser::parse(exprTemplate), xVal, solver, deg);
    }

    // Turunan Numerik Presisi Tinggi (Central Difference 5-Point Stencil) + Langkah
    static SolveResult derivativeAt(const std::string& funcExpr, double x0, Solver& solver, bool deg = false) {
        SolveResult res;
        try {
            auto function = Parser::parse(funcExpr);
            double h = 1e-5;
            double f_m2 = evalAt(function, x0 - 2 * h, solver, deg);
            double f_m1 = evalAt(function, x0 - h, solver, deg);
            double f_p1 = evalAt(function, x0 + h, solver, deg);
            double f_p2 = evalAt(function, x0 + 2 * h, solver, deg);

            double deriv = (-f_p2 + 8.0 * f_p1 - 8.0 * f_m1 + f_m2) / (12.0 * h);
            if (std::abs(deriv) < 1e-11) deriv = 0.0;

            res.steps.push_back("Fungsi target: f(x) = " + funcExpr);
            res.steps.push_back("Titik evaluasi turunan: x = " + std::to_string(x0));
            res.steps.push_back("Metode: Central Difference 5-Titik (h = 1e-5)");
            res.steps.push_back("f(x - h) = " + std::to_string(f_m1) + " | f(x + h) = " + std::to_string(f_p1));
            res.steps.push_back("Gradien garis singgung dy/dx = " + std::to_string(deriv));
            res.finalValue = deriv;
            res.success = true;
        } catch (const std::exception& e) {
            res.success = false;
            res.errorMessage = e.what();
        }
        return res;
    }

    // Integral Tentu (Composite Simpson's Rule) + Langkah
    static SolveResult definiteIntegral(const std::string& funcExpr, double a, double b, Solver& solver, bool deg = false) {
        SolveResult res;
        try {
            auto function = Parser::parse(funcExpr);
            int n = 1000; // Harus genap
            double h = (b - a) / n;
            double fa = evalAt(function, a, solver, deg);
            double fb = evalAt(function, b, solver, deg);
            double sumOdd = 0.0, sumEven = 0.0;

            for (int i = 1; i < n; i += 2) sumOdd += evalAt(function, a + i * h, solver, deg);
            for (int i = 2; i < n - 1; i += 2) sumEven += evalAt(function, a + i * h, solver, deg);

            double integral = (h / 3.0) * (fa + 4.0 * sumOdd + 2.0 * sumEven + fb);
            if (std::abs(integral) < 1e-11) integral = 0.0;

            res.steps.push_back("Hitung integral tentu: int(" + funcExpr + ") dx dari a=" + std::to_string(a) + " ke b=" + std::to_string(b));
            res.steps.push_back("Metode: Aturan Simpson Komposit (n = 1000 partisi, h = " + std::to_string(h) + ")");
            res.steps.push_back("Nilai batas bawah f(a) = " + std::to_string(fa) + ", batas atas f(b) = " + std::to_string(fb));
            res.steps.push_back("Akumulasi luas partisi = " + std::to_string(integral));
            res.finalValue = integral;
            res.success = true;
        } catch (const std::exception& e) {
            res.success = false;
            res.errorMessage = e.what();
        }
        return res;
    }
};

} // namespace Vektorix