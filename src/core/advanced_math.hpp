#pragma once
#include "ast.hpp"
#include "solver.hpp"
#include <Eigen/Dense>
#include <string>
#include <vector>
#include <sstream>
#include <iomanip>
#include <cmath>
#include <stdexcept>
#include <functional>

namespace Vektorix {

// 1. Modul Matriks Ilmiah (Eigen-based)
class MatrixEngine {
public:
    struct Matrix3x3Result {
        bool success = false;
        double determinant = 0.0;
        Eigen::Matrix3d inverse = Eigen::Matrix3d::Zero();
        Eigen::Matrix3d product = Eigen::Matrix3d::Zero();
        Eigen::Vector3d solution = Eigen::Vector3d::Zero();
        std::string errorMessage;
    };

    static double computeDeterminant3x3(const Eigen::Matrix3d& A) {
        return A.determinant();
    }

    static double computeTrace3x3(const Eigen::Matrix3d& A) {
        return A.trace();
    }

    static Eigen::Matrix3d transpose3x3(const Eigen::Matrix3d& A) {
        return A.transpose();
    }

    static bool invertMatrix3x3(const Eigen::Matrix3d& A, Eigen::Matrix3d& outInv, std::string& err) {
        double det = A.determinant();
        if (std::abs(det) < 1e-12) {
            err = "Matriks singular (determinan = 0), tidak memiliki invers";
            return false;
        }
        outInv = A.inverse();
        return true;
    }

    static Eigen::Matrix3d multiply3x3(const Eigen::Matrix3d& A, const Eigen::Matrix3d& B) {
        return A * B;
    }
    
    static Eigen::Matrix3d add3x3(const Eigen::Matrix3d& A, const Eigen::Matrix3d& B) {
        return A + B;
    }

    // Menyelesaikan sistem persamaan linear Ax = B
    static bool solveLinearSystem3x3(const Eigen::Matrix3d& A, const Eigen::Vector3d& B, Eigen::Vector3d& outX, std::string& err) {
        if (std::abs(A.determinant()) < 1e-12) {
            err = "Matriks singular (determinan = 0), tidak memiliki solusi unik";
            return false;
        }
        outX = A.colPivHouseholderQr().solve(B);
        return true;
    }

    static std::string formatMatrix3x3(const Eigen::Matrix3d& M, int precision = 4) {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(precision);
        for (int r = 0; r < 3; ++r) {
            oss << "[ ";
            for (int c = 0; c < 3; ++c) {
                oss << std::setw(9) << M(r, c) << " ";
            }
            oss << " ]\n";
        }
        return oss.str();
    }
    
    static std::string formatVector3(const Eigen::Vector3d& V, int precision = 4) {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(precision);
        oss << "[ " << std::setw(9) << V(0) << " ]\n";
        oss << "[ " << std::setw(9) << V(1) << " ]\n";
        oss << "[ " << std::setw(9) << V(2) << " ]\n";
        return oss.str();
    }
};

class SequenceEngine {
public:
    static double factorial(int value) {
        if (value < 0) throw std::invalid_argument("Faktorial membutuhkan bilangan tidak negatif");
        if (value > 170) throw std::out_of_range("Faktorial melebihi rentang bilangan real");
        double result = 1.0;
        for (int i = 2; i <= value; ++i) result *= static_cast<double>(i);
        if (!std::isfinite(result)) throw std::out_of_range("Hasil faktorial di luar rentang");
        return result;
    }

    static double evaluateSigma(const std::shared_ptr<ASTNode>& expression,
                                const std::string& variable,
                                int start,
                                int end,
                                Solver& solver,
                                bool degreeMode = false) {
        if (!expression) throw std::invalid_argument("Ekspresi deret kosong");
        if (start > end) throw std::invalid_argument("Batas awal sigma harus lebih kecil");
        validateTermCount(start, end);
        double result = 0.0;
        for (long long i = start; i <= end; ++i) {
            auto value = solver.evaluate(expression, degreeMode, {{variable, static_cast<double>(i)}});
            if (!value.success) throw std::runtime_error(value.errorMessage);
            result += value.finalValue;
            if (!std::isfinite(result))
                throw std::runtime_error("Hasil sigma di luar rentang bilangan real");
        }
        return result;
    }

    static double evaluateProduct(const std::shared_ptr<ASTNode>& expression,
                                  const std::string& variable,
                                  int start,
                                  int end,
                                  Solver& solver,
                                  bool degreeMode = false) {
        if (!expression) throw std::invalid_argument("Ekspresi perkalian kosong");
        if (start > end) throw std::invalid_argument("Batas awal produk harus lebih kecil");
        validateTermCount(start, end);
        double result = 1.0;
        for (long long i = start; i <= end; ++i) {
            auto value = solver.evaluate(expression, degreeMode, {{variable, static_cast<double>(i)}});
            if (!value.success) throw std::runtime_error(value.errorMessage);
            result *= value.finalValue;
            if (!std::isfinite(result))
                throw std::runtime_error("Hasil produk di luar rentang bilangan real");
        }
        return result;
    }

private:
    static void validateTermCount(int start, int end) {
        constexpr long long maxTerms = 1000000;
        const long long termCount = static_cast<long long>(end) - start + 1;
        if (termCount > maxTerms)
            throw std::invalid_argument("Rentang deret melebihi batas 1000000 suku.");
    }
};

struct RootSolveResult {
    bool success = false;
    double root = 0.0;
    std::string errorMessage;
};

class RootSolverEngine {
public:
    static RootSolveResult findRoot(const std::shared_ptr<ASTNode>& expression,
                                    double lower,
                                    double upper,
                                    Solver& solver,
                                    bool degreeMode = false,
                                    double tolerance = 1e-10) {
        if (!expression) return {false, 0.0, "Ekspresi akar kosong"};
        if (!std::isfinite(lower) || !std::isfinite(upper) || lower >= upper)
            return {false, 0.0, "Batas pencarian akar tidak valid"};
        if (!(tolerance > 0.0)) return {false, 0.0, "Toleransi tidak valid"};

        auto evaluateAt = [&](double x) {
            auto result = solver.evaluate(expression, degreeMode, {{"x", x}});
            if (!result.success) throw std::runtime_error(result.errorMessage);
            return result.finalValue;
        };

        try {
            double fa = evaluateAt(lower);
            double fb = evaluateAt(upper);
            if (!std::isfinite(fa) || !std::isfinite(fb))
                return {false, 0.0, "Nilai fungsi di luar rentang"};
            if (fa == 0.0) return {true, lower, {}};
            if (fb == 0.0) return {true, upper, {}};
            if (std::signbit(fa) == std::signbit(fb))
                return {false, 0.0, "Akar tidak dijamin berada di antara kedua batas"};

            double a = lower;
            double b = upper;
            for (int i = 0; i < 200; ++i) {
                double midpoint = a + (b - a) * 0.5;
                double fm = evaluateAt(midpoint);
                if (!std::isfinite(fm))
                    return {false, 0.0, "Nilai fungsi di luar rentang"};
                if (std::abs(fm) <= tolerance || std::abs(b - a) * 0.5 <= tolerance)
                    return {true, midpoint, {}};
                if (std::signbit(fa) == std::signbit(fm)) {
                    a = midpoint;
                    fa = fm;
                } else {
                    b = midpoint;
                }
            }
            return {true, a + (b - a) * 0.5, {}};
        } catch (const std::exception& error) {
            return {false, 0.0, error.what()};
        }
    }
};

} // namespace Vektorix