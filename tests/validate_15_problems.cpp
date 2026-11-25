#include <iostream>
#include <iomanip>
#include <cmath>
#include <cassert>
#include <string>

#include "core/parser.hpp"
#include "core/solver.hpp"
#include "core/calculus.hpp"
#include "core/calculus_input.hpp"
#include "core/advanced_calculus.hpp"
#include "core/advanced_math.hpp"
#include "core/complex_math.hpp"
#include "core/photon_energy.hpp"

using namespace Vektorix;

int main() {
    Solver solver;
    std::cout << "===== VALIDASI 15 SOAL UJI VEKTORIX =====\n\n";

    // SOAL 1: integral(sin(x)^3 * cos(x)^2, x, 0, pi/2)
    // Nilai analitik: 2/15 = 0.1333333333...
    {
        std::cout << "[Soal 1] int_0^(pi/2) sin^3(x)*cos^2(x) dx\n";
        SolveResult res;
        bool ok = CalculusInputEngine::tryEvaluate("integral(sin(x)^3 * cos(x)^2, 0, pi/2)", solver, false, res);
        std::cout << "  Input: integral(sin(x)^3 * cos(x)^2, 0, pi/2)\n";
        std::cout << "  Hasil: " << std::setprecision(10) << res.finalValue << " (Ekspektasi: 2/15 = 0.1333333333)\n";
        std::cout << "  Status: " << (res.success && std::abs(res.finalValue - 2.0/15.0) < 1e-4 ? "PASS" : "FAIL") << "\n\n";
    }

    // SOAL 2: integral((x^2 + 1)/(x^3 - 3*x), x)
    // Antiderivatif analitik: -(1/3)*ln|x| + (2/3)*ln|x^2 - 3|
    {
        std::cout << "[Soal 2] int (x^2 + 1)/(x^3 - 3*x) dx\n";
        auto res = SymbolicIntegrator::integrate("(x^2 + 1)/(x^3 - 3*x)", "x");
        std::cout << "  Input: (x^2 + 1)/(x^3 - 3*x)\n";
        std::cout << "  Hasil Simbolik: " << res.expression << " + C\n";
        std::cout << "  Status: " << (res.success ? "PASS" : "FAIL") << "\n\n";
    }

    // SOAL 3: lim(x->0) (sin(5x) - 5x*cos(2x)) / x^3
    // Deret Taylor:
    // sin(5x) = 5x - (125/6)x^3 + ...
    // 5x*cos(2x) = 5x*(1 - 2x^2 + ...) = 5x - 10x^3 + ...
    // sin(5x) - 5x*cos(2x) = (-125/6 + 10) x^3 = (-65/6) x^3 ≈ -10.8333333
    {
        std::cout << "[Soal 3] lim(x->0) [sin(5x) - 5x*cos(2x)] / x^3\n";
        SolveResult res;
        bool ok = CalculusInputEngine::tryEvaluate("limit((sin(5*x) - 5*x*cos(2*x))/x^3, 0)", solver, false, res);
        std::cout << "  Input: limit((sin(5*x) - 5*x*cos(2*x))/x^3, 0)\n";
        std::cout << "  Hasil: " << std::setprecision(10) << res.finalValue << " (Ekspektasi: -65/6 = -10.8333333)\n";
        std::cout << "  Status: " << (res.success && std::abs(res.finalValue - (-65.0/6.0)) < 1e-3 ? "PASS" : "FAIL") << "\n\n";
    }

    // SOAL 4: sum((-1)^(k+1) / (k*(2*k+1)), k=1 to inf)
    // Nilai analitik:
    // 1 / (k*(2k+1)) = 1/k - 2/(2k+1)
    // sum_{k=1}^inf (-1)^(k+1)/k = ln(2)
    // sum_{k=1}^inf (-1)^(k+1)/(2k+1) = 1 - pi/4
    // Total = ln(2) - 2*(1 - pi/4) = ln(2) - 2 + pi/2 ≈ 0.26394350735
    {
        std::cout << "[Soal 4] sum_{k=1}^inf (-1)^(k+1)/(k*(2k+1))\n";
        SolveResult res;
        bool ok = CalculusInputEngine::tryEvaluate("sum((-1)^(k+1)/(k*(2*k+1)), k, 1, inf)", solver, false, res);
        double expected = std::log(2.0) - 2.0 + 3.14159265358979323846 / 2.0;
        std::cout << std::defaultfloat << std::setprecision(10);
        std::cout << "  Input: sum((-1)^(k+1)/(k*(2*k+1)), k, 1, inf)\n";
        std::cout << "  Hasil: " << res.finalValue << " (Ekspektasi: " << expected << ")\n";
        std::cout << "  Status: " << (res.success && std::abs(res.finalValue - expected) < 1e-4 ? "PASS" : "FAIL") << "\n\n";
    }

    // SOAL 5: sum_{n=1}^{1000} n^3
    // Nilai analitik: (1000 * 1001 / 2)^2 = 500500^2 = 250500250000
    {
        std::cout << "[Soal 5] sum_{n=1}^{1000} n^3\n";
        SolveResult res;
        bool ok = CalculusInputEngine::tryEvaluate("sum(n^3, n, 1, 1000)", solver, false, res);
        double expected = 250500250000.0;
        std::cout << "  Input: sum(n^3, n, 1, 1000)\n";
        std::cout << "  Hasil: " << std::fixed << std::setprecision(0) << res.finalValue << " (Ekspektasi: " << expected << ")\n";
        std::cout << "  Status: " << (res.success && std::abs(res.finalValue - expected) < 1.0 ? "PASS" : "FAIL") << "\n\n";
    }

    // SOAL 6: det([[2, -1, 3], [0, 4, -2], [1, 5, 1]])
    // det = 2*(4*1 - (-2)*5) - (-1)*(0*1 - (-2)*1) + 3*(0*5 - 4*1)
    //     = 2*(14) + 1*(-2) + 3*(-4) = 28 - 2 - 12 = 14 ? Tunggu:
    // Baris 1: 2, -1, 3
    // Baris 2: 0, 4, -2
    // Baris 3: 1, 5, 1
    // Ekspansi baris 1:
    // 2*(4*1 - (-2)*5) = 2*(4 + 10) = 28
    // - (-1)*(0*1 - (-2)*1) = +1 * (2) = +2
    // + 3*(0*5 - 4*1) = 3*(-4) = -12
    // 28 + 2 - 12 = 18!
    {
        std::cout << std::defaultfloat << std::setprecision(10);
        std::cout << "[Soal 6] det([[2, -1, 3], [0, 4, -2], [1, 5, 1]])\n";
        Eigen::Matrix3d M;
        M << 2, -1, 3,
             0,  4, -2,
             1,  5,  1;
        double det = MatrixEngine::computeDeterminant3x3(M);
        std::cout << "  Hasil Det: " << det << " (Ekspektasi: 18)\n";
        std::cout << "  Status: " << (std::abs(det - 18.0) < 1e-9 ? "PASS" : "FAIL") << "\n\n";
    }

    // SOAL 7: A = [[1, 2, -1], [0, 3, 4], [2, -2, 5]], B = [[3, -1, 2], [1, 0, -2], [4, 1, 3]], hitung A^(-1)*B
    {
        std::cout << std::defaultfloat;
        std::cout << "[Soal 7] A^(-1) * B\n";
        Eigen::Matrix3d A, B, Ainv;
        A << 1, 2, -1,
             0, 3,  4,
             2, -2, 5;
        B << 3, -1,  2,
             1,  0, -2,
             4,  1,  3;
        std::string err;
        bool ok = MatrixEngine::invertMatrix3x3(A, Ainv, err);
        Eigen::Matrix3d prod = MatrixEngine::multiply3x3(Ainv, B);
        std::cout << "  A^(-1) * B =\n" << MatrixEngine::formatMatrix3x3(prod, 4);
        std::cout << "  Status: " << (ok ? "PASS" : "FAIL") << "\n\n";
    }

    // SOAL 8: (3 - 2i)(1 + i)^4 + (4 + 5i)/(2 - i)
    // (1 + i)^2 = 2i, (1 + i)^4 = (2i)^2 = -4
    // (3 - 2i)(-4) = -12 + 8i
    // (4 + 5i)/(2 - i) = (4 + 5i)(2 + i) / 5 = (8 + 4i + 10i - 5) / 5 = (3 + 14i) / 5 = 0.6 + 2.8i
    // Total = (-12 + 0.6) + (8 + 2.8)i = -11.4 + 10.8i
    {
        std::cout << std::defaultfloat << std::setprecision(4);
        std::cout << "[Soal 8] (3 - 2i)(1 + i)^4 + (4 + 5i)/(2 - i)\n";
        auto res = ComplexExpressionEngine::evaluate("(3 - 2*i)*(1 + i)^4 + (4 + 5*i)/(2 - i)");
        std::cout << "  Hasil: " << res.value.real() << " + " << res.value.imag() << "i (Ekspektasi: -11.4 + 10.8i)\n";
        std::cout << "  Status: " << (res.success && std::abs(res.value.real() - (-11.4)) < 1e-6 &&
                                      std::abs(res.value.imag() - 10.8) < 1e-6 ? "PASS" : "FAIL") << "\n\n";
    }

    // SOAL 9: Selesaikan untuk x: x^5 - 3x^3 + 2x - 1 = 0
    {
        std::cout << "[Soal 9] Root of x^5 - 3x^3 + 2x - 1 = 0\n";
        SolveResult res;
        bool ok = CalculusInputEngine::tryEvaluate("findroot(x^5 - 3*x^3 + 2*x - 1, 1.0, 2.0)", solver, false, res);
        std::cout << "  Hasil: x = " << std::setprecision(11) << res.finalValue << "\n";
        // Verifikasi f(akar) ≈ 0
        double x = res.finalValue;
        double fx = std::pow(x, 5) - 3*std::pow(x, 3) + 2*x - 1;
        std::cout << "  f(x) = " << fx << "\n";
        std::cout << "  Status: " << (res.success && std::abs(fx) < 1e-6 ? "PASS" : "FAIL") << "\n\n";
    }

    // SOAL 10: d/dx (x^2 * e^(3x) * sin(2x)) pada x=1
    // f(x) = x^2 * e^(3x) * sin(2x)
    // f'(x) = 2x*e^(3x)*sin(2x) + 3x^2*e^(3x)*sin(2x) + 2x^2*e^(3x)*cos(2x)
    // Pada x=1: e^3 * [ 2*sin(2) + 3*sin(2) + 2*cos(2) ] = e^3 * [ 5*sin(2) + 2*cos(2) ]
    // sin(2 rad) ≈ 0.9092974268, cos(2 rad) ≈ -0.4161468365
    // 5*sin(2) + 2*cos(2) = 4.546487134 - 0.832293673 = 3.714193461
    // e^3 ≈ 20.085536923
    // f'(1) ≈ 74.60156
    {
        std::cout << "[Soal 10] d/dx [x^2 * e^(3x) * sin(2x)] at x=1\n";
        SolveResult res;
        bool ok = CalculusInputEngine::tryEvaluate("derivative(x^2 * exp(3*x) * sin(2*x), 1.0)", solver, false, res);
        double expected = std::exp(3.0) * (5.0 * std::sin(2.0) + 2.0 * std::cos(2.0));
        std::cout << "  Hasil: " << std::setprecision(10) << res.finalValue << " (Ekspektasi: " << expected << ")\n";
        std::cout << "  Status: " << (res.success && std::abs(res.finalValue - expected) < 1e-3 ? "PASS" : "FAIL") << "\n\n";
    }

    // SOAL 11: int_0^inf x^2 * e^(-a*x) dx, a>0 -> misal a=2 -> 2 / a^3 = 2/8 = 0.25
    {
        std::cout << "[Soal 11] int_0^inf x^2 * e^(-2x) dx\n";
        SolveResult res;
        bool ok = CalculusInputEngine::tryEvaluate("integral(x^2 * exp(-2*x), 0, inf)", solver, false, res);
        std::cout << "  Hasil: " << std::setprecision(10) << res.finalValue << " (Ekspektasi: 2/2^3 = 0.25)\n";
        std::cout << "  Status: " << (res.success && std::abs(res.finalValue - 0.25) < 1e-4 ? "PASS" : "FAIL") << "\n\n";
    }

    // SOAL 12: (9.87654321e-12 * 3.21098765e8) / 2.34567891e-6
    // = 9.87654321 * 3.21098765 / 2.34567891 * 10^(-12 + 8 - (-6))
    // = 13.52042735... * 10^2 = 1.352042735...e3
    {
        std::cout << "[Soal 12] Notasi Ilmiah\n";
        auto ast = Parser::parse("(9.87654321e-12 * 3.21098765e8) / 2.34567891e-6");
        auto res = solver.evaluate(ast);
        double expected = (9.87654321e-12 * 3.21098765e8) / 2.34567891e-6;
        std::cout << "  Hasil: " << std::scientific << std::setprecision(10) << res.finalValue << " (Ekspektasi: " << expected << ")\n";
        std::cout << "  Status: " << (res.success && std::abs(res.finalValue - expected) < 1e-6 ? "PASS" : "FAIL") << "\n\n";
    }

    // SOAL 13: ODE y'' + 4y' + 5y = e^(-2x), y(0)=1, y'(0)=0
    {
        std::cout << "[Soal 13] ODE y'' + 4y' + 5y = e^(-2x)\n";
        auto sol = ConstantCoefficientODEEngine::solveSecondOrderExponential(4.0, 5.0, 1.0, -2.0, 1.0, 0.0);
        std::cout << "  Hasil ODE: y(x) = " << sol.expression << "\n";
        std::cout << "  Status: " << (sol.success ? "PASS" : "FAIL") << "\n\n";
    }

    // SOAL 14: (1 + 1/2! + 1/3! + ... + 1/20!)^(-1)
    // S = sum_{k=0}^{20} 1/k! - 1/0! + 1 = e - 1 + 1... tunggu:
    // Deret: 1 + 1/2! + 1/3! + ... + 1/20!
    // Catatan: suku 1/1! tidak ada di teks (teksnya: 1 + 1/2! + 1/3! + ... + 1/20!)
    // Atau 1 = 1/0! = 1/1!
    // Mari hitung nilainya:
    {
        std::cout << "[Soal 14] (1 + 1/2! + 1/3! + ... + 1/20!)^(-1)\n";
        double sum = 1.0;
        double fact = 1.0;
        for (int k = 2; k <= 20; ++k) {
            fact *= k;
            sum += 1.0 / fact;
        }
        double val = 1.0 / sum;
        std::cout << "  Nilai analitik: " << std::setprecision(10) << val << "\n";
        // Coba via parser Vektorix
        // sum = 1 + sum(1/fact(k), k, 2, 20)
        SolveResult sumRes;
        CalculusInputEngine::tryEvaluate("sum(1/fact(k), k, 2, 20)", solver, false, sumRes);
        double totalVal = 1.0 / (1.0 + sumRes.finalValue);
        std::cout << "  Hasil Vektorix: " << std::setprecision(10) << totalVal << "\n";
        std::cout << "  Status: " << (std::abs(totalVal - val) < 1e-9 ? "PASS" : "FAIL") << "\n\n";
    }

    // SOAL 15: Energi foton E = hc / lambda dalam eV, lambda = 532 nm
    // h = 6.62607015e-34, c = 2.99792458e8, qe = 1.602176634e-19
    // E = (h * c / (532e-9)) / qe ≈ 2.3305267 eV
    {
        std::cout << "[Soal 15] Energi Foton lambda = 532 nm dalam eV\n";
        auto ast = Parser::parse("(h * c) / (532e-9 * qe)");
        auto res = solver.evaluate(ast);
        double expected = PhotonEnergyEngine::energyInElectronVolts(532.0).finalValue;
        std::cout << "  Hasil: " << std::setprecision(10) << res.finalValue << " eV (Ekspektasi: " << expected << " eV)\n";
        std::cout << "  Status: " << (res.success && std::abs(res.finalValue - expected) < 1e-6 ? "PASS" : "FAIL") << "\n\n";
    }

    std::cout << "=========================================\n";
    return 0;
}
