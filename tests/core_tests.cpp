#include "core/calculus.hpp"
#include "core/calculus_input.hpp"
#include "core/advanced_calculus.hpp"
#include "core/complex_math.hpp"
#include "core/photon_energy.hpp"
#include "core/electrical.hpp"
#include "core/embedded_qalculate.hpp"
#include "core/advanced_math.hpp"
#include "core/function_table.hpp"
#include "core/parser.hpp"
#include "core/solver.hpp"
#include "ocr/tesseract_engine.hpp"
#include "ocr/math_text.hpp"
#include "ocr/problem_detector.hpp"
#include "ocr/image_loader.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <numbers>
#include <fstream>
#include <map>
#include <sstream>
#include <filesystem>
#include <stdexcept>
#include <string>

namespace {

int failures = 0;

void check(bool condition, const std::string& name) {
    if (!condition) {
        std::cerr << "FAIL: " << name << '\n';
        ++failures;
    }
}

void checkValue(const std::string& expression, double expected, bool degreeMode = false) {
    Vektorix::Solver solver;
    auto result = solver.evaluate(Vektorix::Parser::parse(expression), degreeMode);
    check(result.success && std::abs(result.finalValue - expected) < 1e-9,
          expression + " evaluates to expected value");
}

void checkRejected(const std::string& expression) {
    Vektorix::Solver solver;
    try {
        auto result = solver.evaluate(Vektorix::Parser::parse(expression));
        check(!result.success, expression + " is rejected");
    } catch (const std::exception&) {
        check(true, expression + " is rejected");
    }
}

template <typename Function>
void checkOutOfRange(Function&& function, const std::string& name) {
    try {
        function();
        check(false, name);
    } catch (const std::out_of_range&) {
        check(true, name);
    } catch (const std::exception&) {
        check(false, name + " throws the expected exception type");
    }
}

}

int main() {
    const std::filesystem::path imageTestDirectory = std::filesystem::temp_directory_path() /
        ("vektorix_image_test_" + std::to_string(GetCurrentProcessId()));
    bool imageLoaded = false;
    std::string imageTestError;
    try {
        std::filesystem::create_directory(imageTestDirectory);
        const std::filesystem::path bitmapPath = imageTestDirectory / L"pixel.bmp";
        const unsigned char bitmap[] = {
            0x42, 0x4D, 0x3A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x36, 0x00, 0x00, 0x00,
            0x28, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00,
            0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x13, 0x0B, 0x00, 0x00,
            0x13, 0x0B, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0x00,
            0x00, 0x00
        };
        std::ofstream bitmapFile(bitmapPath, std::ios::binary);
        bitmapFile.write(reinterpret_cast<const char*>(bitmap), sizeof(bitmap));
        bitmapFile.close();
        const auto decoded = Vektorix::loadRgbaImage(bitmapPath);
        imageLoaded = decoded.width == 1 && decoded.height == 1 &&
                      decoded.pixels.size() == 4 && decoded.pixels[2] == 255 &&
                      decoded.pixels[3] == 255;
        if (!imageLoaded) {
            imageTestError = "decoded " + std::to_string(decoded.width) + "x" +
                std::to_string(decoded.height) + ", RGBA=" +
                (decoded.pixels.size() == 4
                    ? std::to_string(decoded.pixels[0]) + "," + std::to_string(decoded.pixels[1]) +
                      "," + std::to_string(decoded.pixels[2]) + "," +
                      std::to_string(decoded.pixels[3])
                    : std::to_string(decoded.pixels.size()) + " bytes");
        }
    } catch (const std::exception& error) {
        imageLoaded = false;
        imageTestError = error.what();
    }
    std::error_code imageCleanupError;
    std::filesystem::remove_all(imageTestDirectory, imageCleanupError);
    check(imageLoaded, "Windows Imaging Component decodes a BMP to RGBA" +
                       (imageTestError.empty() ? std::string() : ": " + imageTestError));

    auto invalidOcrLanguage = Vektorix::TesseractEngine::recognize({}, "eng;invalid");
    check(!invalidOcrLanguage.success &&
          invalidOcrLanguage.errorMessage.find("tidak valid") != std::string::npos,
          "OCR rejects invalid language identifiers");
    try {
        if (Vektorix::TesseractEngine::executablePath().empty()) {
            const auto unavailableOcr = Vektorix::TesseractEngine::recognize(L"missing-image.png");
            check(!unavailableOcr.success &&
                  unavailableOcr.errorMessage.find("Tesseract tidak ditemukan") != std::string::npos,
                  "OCR reports a missing local Tesseract installation");
        }
    } catch (const std::exception& error) {
        check(false, std::string("Tesseract availability check: ") + error.what());
    }
    if (const char* ocrTestImage = std::getenv("VEKTORIX_OCR_TEST_IMAGE")) {
        const auto actualOcr = Vektorix::TesseractEngine::recognize(
            std::filesystem::path(ocrTestImage));
        check(actualOcr.success && !actualOcr.text.empty(),
              "Tesseract engine recognizes the configured local image" +
                  (actualOcr.errorMessage.empty() ? std::string() : ": " + actualOcr.errorMessage));
    }
    check(Vektorix::MathTextNormalizer::normalize("\\frac{x^2+1}{x^3-3x}") ==
              "(x^2+1)/(x^3-3x)",
          "OCR LaTeX fractions normalize to parser input");
    check(Vektorix::MathTextNormalizer::normalize("(-1)^{k+1}") == "(-1)^(k+1)",
          "OCR braced exponents normalize");
    check(Vektorix::MathTextNormalizer::normalize("x⁻²") == "x^-2",
          "OCR negative superscript normalizes");
    check(Vektorix::MathTextNormalizer::normalize("sin³ x cos² x") ==
              "sin(x)^3 cos(x)^2",
          "OCR superscript function powers normalize");
    check(Vektorix::MathTextNormalizer::normalize("1 + 1/2!") == "1 + 1/fact(2)",
          "OCR factorial notation normalizes");
    Vektorix::Solver normalizerSolver;
    auto normalizedValue = normalizerSolver.evaluate(Vektorix::Parser::parse(
        Vektorix::MathTextNormalizer::normalize("1 + 1/2!")));
    check(normalizedValue.success && normalizedValue.finalValue == 1.5,
          "normalized OCR expression evaluates");

    const auto detectedProblems = Vektorix::ProblemDetector::splitNumberedProblems(
        "1. Limit lim x->0\n   sin(x)/x\n2) det(A)\ncontinuation");
    check(detectedProblems.size() == 2 && detectedProblems[0].number == 1 &&
          detectedProblems[0].text.find("sin(x)/x") != std::string::npos &&
          Vektorix::ProblemDetector::classify(detectedProblems[0].text) == "limit" &&
          Vektorix::ProblemDetector::classify(detectedProblems[1].text) == "determinant",
          "OCR numbered problems split and classify");
    check(Vektorix::ProblemDetector::classify("Integral dx of (x^2+1)/(x^3-3*x)") ==
              "integral_indefinite", "OCR classifies indefinite integrals");
    const std::string definiteIntegralKind =
        Vektorix::ProblemDetector::classify("Integral from 0 to pi/2");
    check(definiteIntegralKind == "integral",
          "OCR classifies definite integrals: " + definiteIntegralKind);
    check(Vektorix::ProblemDetector::classify("Integral from 0 to infinity") ==
              "improper_integral", "OCR classifies improper integrals");
    check(Vektorix::ProblemDetector::classify("d^2y/dx^2+4dy/dx=exp(-2x)") ==
              "differential_equation", "OCR prioritizes second-order ODE classification");
    check(Vektorix::ProblemDetector::classify("sum n=1 to 1000 n^3") == "finite_series",
          "OCR classifies finite sums");
    check(Vektorix::ProblemDetector::classify("sum k=1 to infinity 1/k^2") == "series",
          "OCR classifies infinite series");
    check(Vektorix::ProblemDetector::classify("1+1/2!+...+1/20!") == "factorial_sum",
          "OCR classifies factorial sums");
    check(Vektorix::ProblemDetector::classify("Solve for x: x^5-3*x^3+2*x-1=0") == "root",
          "OCR classifies root problems");
    check(Vektorix::ProblemDetector::classify("(3-2i)(1+i)^4") == "complex",
          "OCR classifies complex expressions");
    check(Vektorix::ProblemDetector::classify("Photon energy, wavelength 532 nm") == "photon_energy",
          "OCR classifies photon energy");

    auto limit = Vektorix::LimitEngine::evaluate("sin(x)/x", 0.0, normalizerSolver);
    check(limit.success && std::abs(limit.finalValue - 1.0) < 1e-6,
          "two-sided numerical limit");
    auto worksheetLimit = Vektorix::LimitEngine::evaluate(
        "(sin(5*x)-5*x*cos(2*x))/x^3", 0.0, normalizerSolver, 1e-5);
    check(worksheetLimit.success && std::abs(worksheetLimit.finalValue + 65.0 / 6.0) < 1e-4,
          "worksheet limit with cancellation");
    auto divergentLimit = Vektorix::LimitEngine::evaluate("1/x", 0.0, normalizerSolver);
    check(!divergentLimit.success, "two-sided limit rejects unequal one-sided limits");

    auto improperIntegral = Vektorix::ImproperIntegralEngine::integrateToInfinity(
        "x^2*exp(-x)", 0.0, normalizerSolver, 1e-7);
    check(improperIntegral.success && std::abs(improperIntegral.finalValue - 2.0) < 1e-5,
          "improper integral converges for x^2 exp(-x)");
    normalizerSolver.constants["a"] = 2.0;
    auto worksheetImproperIntegral = Vektorix::ImproperIntegralEngine::integrateToInfinity(
        "x^2*exp(-a*x)", 0.0, normalizerSolver, 1e-7);
    check(worksheetImproperIntegral.success &&
          std::abs(worksheetImproperIntegral.finalValue - 0.25) < 1e-5,
          "worksheet improper integral accepts a positive parameter");
    auto infiniteSeries = Vektorix::InfiniteSeriesEngine::sum(
        Vektorix::Parser::parse("(-1)^(k+1)/(k*(2*k+1))"), "k", 1,
        normalizerSolver, 1e-10);
    check(infiniteSeries.success &&
          std::abs(infiniteSeries.finalValue - (std::log(2.0) - 2.0 * (1.0 - std::acos(-1.0) / 4.0))) < 1e-8,
          "infinite alternating series converges");

    auto worksheetIntegral = Vektorix::CalculusEngine::definiteIntegral(
        "sin(x)^3*cos(x)^2", 0.0, std::acos(-1.0) / 2.0, normalizerSolver);
    check(worksheetIntegral.success && std::abs(worksheetIntegral.finalValue - 2.0 / 15.0) < 1e-9,
          "worksheet definite trigonometric integral");
    auto worksheetDerivative = Vektorix::CalculusEngine::derivativeAt(
        "x^2*exp(3*x)*sin(2*x)", 0.0, normalizerSolver);
    check(worksheetDerivative.success && std::abs(worksheetDerivative.finalValue) < 1e-8,
          "worksheet derivative");
    auto scientificResult = normalizerSolver.evaluate(Vektorix::Parser::parse(
        "9.87654321e-12*3.21098765e8/2.34567891e-6"));
    check(scientificResult.success &&
          std::abs(scientificResult.finalValue -
                   (9.87654321e-12 * 3.21098765e8 / 2.34567891e-6)) < 1e-10,
          "worksheet scientific-notation expression");
    auto factorialSeries = Vektorix::SequenceEngine::evaluateSigma(
        Vektorix::Parser::parse("1/fact(n)"), "n", 0, 20, normalizerSolver);
    check(std::abs(1.0 / factorialSeries - std::exp(-1.0)) < 1e-12,
          "worksheet factorial sum");

    const auto complexResult = Vektorix::ComplexExpressionEngine::evaluate(
        "(3-2i)(1+i)^4+(4+5i)/(2-i)");
    const std::complex<double> expectedComplex =
        std::complex<double>(3.0, -2.0) * std::pow(std::complex<double>(1.0, 1.0), 4) +
        std::complex<double>(4.0, 5.0) / std::complex<double>(2.0, -1.0);
    check(complexResult.success && std::abs(complexResult.value - expectedComplex) < 1e-12,
          "worksheet complex expression");

    {
        using ComplexEngine = Vektorix::ComplexExpressionEngine;
        const std::complex<double> z(0.3, -0.7);
        auto matches = [&](const char* expression,
                           const std::complex<double>& expected,
                           double tolerance = 1e-12) {
            auto parsed = ComplexEngine::parseWithVariable(expression, "z");
            auto evaluated = ComplexEngine::evaluateAt(parsed, z);
            check(evaluated.success && std::abs(evaluated.value - expected) < tolerance,
                  std::string("complex AST walker: ") + expression);
        };

        matches("z", z, 1e-15);
        matches("z^2", z * z);
        matches("1/z", 1.0 / z);
        matches("sin(z)", std::sin(z));
        matches("exp(z)", std::exp(z));
        matches("z^3 - 1", std::pow(z, 3) - 1.0);
        matches("(z+1)/(z-1)", (z + 1.0) / (z - 1.0));
        matches("2i*z", std::complex<double>(0.0, 2.0) * z);
        matches("pi", std::complex<double>(std::numbers::pi_v<double>, 0.0), 1e-15);

        auto unknown = ComplexEngine::parseWithVariable("z + q", "z");
        auto unknownResult = ComplexEngine::evaluateAt(unknown, z);
        check(!unknownResult.success && !unknownResult.errorMessage.empty(),
              "complex AST walker rejects unknown variables");
    }
    const auto photonEnergy = Vektorix::PhotonEnergyEngine::energyInElectronVolts(532.0);
    check(photonEnergy.success &&
          std::abs(photonEnergy.finalValue -
                   (6.62607015e-34 * 2.99792458e8 / (532e-9 * 1.602176634e-19))) < 1e-12,
          "worksheet photon energy conversion");

    auto antiderivative = Vektorix::SymbolicIntegrator::integrate("x^2+3*x+cos(2*x)");
    auto antiderivativeDerivative = antiderivative.success
        ? Vektorix::CalculusEngine::derivativeAt(antiderivative.expression, 1.5, normalizerSolver)
        : Vektorix::SolveResult{};
    auto integrandAtPoint = normalizerSolver.evaluate(Vektorix::Parser::parse("x^2+3*x+cos(2*x)"),
                                                       false, {{"x", 1.5}});
    check(antiderivative.success && antiderivativeDerivative.success && integrandAtPoint.success &&
          std::abs(antiderivativeDerivative.finalValue - integrandAtPoint.finalValue) < 1e-6,
          "symbolic antiderivative differentiates to its integrand");
    check(!Vektorix::SymbolicIntegrator::integrate("sqrt(x)").success,
          "symbolic integrator reports unsupported forms");
    auto rationalAntiderivative =
        Vektorix::SymbolicIntegrator::integrate("(x^2+1)/(x^3-3*x)");
    auto rationalDerivative = rationalAntiderivative.success
        ? Vektorix::CalculusEngine::derivativeAt(rationalAntiderivative.expression, 2.0,
                                                 normalizerSolver)
        : Vektorix::SolveResult{};
    auto rationalIntegrand = normalizerSolver.evaluate(
        Vektorix::Parser::parse("(x^2+1)/(x^3-3*x)"), false, {{"x", 2.0}});
    check(rationalAntiderivative.success && rationalDerivative.success && rationalIntegrand.success &&
          std::abs(rationalDerivative.finalValue - rationalIntegrand.finalValue) < 1e-6,
          "partial fractions integrate the worksheet rational function");

    auto ode = Vektorix::ConstantCoefficientODEEngine::solveSecondOrderExponential(
        4.0, 5.0, 1.0, -2.0, 1.0, 0.0);
    auto odeAst = ode.success ? Vektorix::Parser::parse(ode.expression) : nullptr;
    auto odeAtZero = odeAst ? normalizerSolver.evaluate(odeAst, false, {{"x", 0.0}}) :
                              Vektorix::SolveResult{};
    auto odeAtSmall = odeAst ? normalizerSolver.evaluate(odeAst, false, {{"x", 0.25}}) :
                               Vektorix::SolveResult{};
    const double odeH = 1e-4;
    auto odePlus = odeAst ? normalizerSolver.evaluate(odeAst, false, {{"x", 0.25 + odeH}}) :
                            Vektorix::SolveResult{};
    auto odeMinus = odeAst ? normalizerSolver.evaluate(odeAst, false, {{"x", 0.25 - odeH}}) :
                             Vektorix::SolveResult{};
    const double odeSecondDerivative = (odePlus.finalValue - 2.0 * odeAtSmall.finalValue +
                                        odeMinus.finalValue) / (odeH * odeH);
    check(ode.success && odeAtZero.success && std::abs(odeAtZero.finalValue - 1.0) < 1e-10 &&
          std::abs(odeSecondDerivative + 4.0 * (odePlus.finalValue - odeMinus.finalValue) /
                    (2.0 * odeH) + 5.0 * odeAtSmall.finalValue - std::exp(-0.5)) < 1e-5,
          "closed-form ODE solution satisfies initial value and equation");

    checkValue("2 + 3 * 4", 14.0);
    checkValue("2^3^2", 512.0);
    checkValue("-2^2", -4.0);
    checkValue("2(3 + 4)", 14.0);
    checkValue("2pi", 2.0 * 3.14159265358979323846);
    checkValue("1e3 + 2", 1002.0);
    checkValue("sin(90)", 1.0, true);
    checkValue("exp(1)", std::exp(1.0));
    checkValue("5!", 120.0);
    checkValue("-3!", -6.0);
    checkValue("3!^2", 36.0);
    checkValue("50%", 0.5);
    checkValue("200 * 10%", 20.0);
    checkValue("10 % 3", 1.0);
    checkValue("sinh(0)", 0.0);
    checkValue("cosh(0)", 1.0);
    checkValue("tanh(0)", 0.0);
    checkValue("asinh(0)", 0.0);
    checkValue("floor(1.8) + ceil(1.2) + round(1.5)", 5.0);

    Vektorix::Solver solver;
    auto xSquared = Vektorix::Parser::parse("x^2");
    auto atFour = solver.evaluate(xSquared, false, {{"x", 4.0}});
    check(atFour.success && atFour.finalValue == 16.0, "variable binding evaluates x");
    check(!solver.evaluate(xSquared, false, {{"x", std::numeric_limits<double>::infinity()}}).success,
          "non-finite variable binding is rejected");

    checkRejected("1..2");
    checkRejected("1e+");
    checkRejected("(1 + 2");
    checkRejected("unknown");
    checkRejected("1 / 0");
    checkRejected("sqrt(-1)");
    checkRejected("asin(2)");
    checkRejected("atanh(1)");
    checkRejected("acosh(0)");
    checkRejected("10 % 0");
    checkRejected("10^10000");
    checkRejected("(-2)^0.5");

    auto derivative = Vektorix::CalculusEngine::derivativeAt("x^3 - 3*x + 2", 2.0, solver);
    check(derivative.success && std::abs(derivative.finalValue - 9.0) < 1e-6,
          "five-point derivative");
    auto integral = Vektorix::CalculusEngine::definiteIntegral("x^2", 0.0, 3.0, solver);
    check(integral.success && std::abs(integral.finalValue - 9.0) < 1e-9,
          "Simpson definite integral");
    checkValue("cbrt(-27)", -3.0);
    checkValue("64^(1/3)", 4.0);
    checkValue("root(3, 27)", 3.0);
    checkValue("root(4, 16)", 2.0);
    checkValue("sqrt(16)", 4.0);
    checkValue("9/3", 3.0);
    checkRejected("sqrt(?)");
    checkRejected("root(0, 16)");
    checkRejected("root(2, -16)");
    checkRejected("root(2147483648, -1)");
    Vektorix::SolveResult typedCalculus;
    check(Vektorix::CalculusInputEngine::tryEvaluate(
              "limit(sin(x)/x, x, 0)", solver, false, typedCalculus) &&
          typedCalculus.success && std::abs(typedCalculus.finalValue - 1.0) < 1e-6,
          "typed limit expression");
    check(Vektorix::CalculusInputEngine::tryEvaluate(
              "derivative(x^2, x, 3)", solver, false, typedCalculus) &&
          typedCalculus.success && std::abs(typedCalculus.finalValue - 6.0) < 1e-6,
          "typed derivative expression");
    check(Vektorix::CalculusInputEngine::tryEvaluate(
              "integral(x^2, x, 0, 3)", solver, false, typedCalculus) &&
          typedCalculus.success && std::abs(typedCalculus.finalValue - 9.0) < 1e-9,
          "typed integral expression");
    check(Vektorix::CalculusInputEngine::tryEvaluate(
              "sum(k^2, k, 1, 3)", solver, false, typedCalculus) &&
          typedCalculus.success && typedCalculus.finalValue == 14.0,
          "typed sigma expression");
    check(Vektorix::CalculusInputEngine::tryEvaluate(
              "sum(k, k, 1.5, 3)", solver, false, typedCalculus) &&
          !typedCalculus.success,
          "typed sigma rejects fractional bounds");
    check(Vektorix::CalculusInputEngine::tryEvaluate(
              "product(k, k, 1, 3)", solver, false, typedCalculus) &&
          typedCalculus.success && typedCalculus.finalValue == 6.0,
          "typed product expression");
    check(Vektorix::CalculusInputEngine::tryEvaluate(
              "product(k, k, 1, 2147483648)", solver, false, typedCalculus) &&
          !typedCalculus.success,
          "typed product rejects out-of-range bounds");
    check(!Vektorix::SymbolicIntegrator::integrate("root(3, x)*x").success,
          "symbolic integrator does not treat variable roots as constants");
    check(Vektorix::CalculusInputEngine::tryEvaluate(
              "limit(sin(x)/x, y, 0)", solver, false, typedCalculus) &&
          !typedCalculus.success,
          "typed calculus rejects unsupported variables");
    auto table = Vektorix::FunctionTable::generate(Vektorix::Parser::parse("x^2"), -2.0, 1.0, 5, solver);
    check(table.size() == 5 && table[0].success && table[0].x == -2.0 &&
          table[0].value == 4.0 && table[4].x == 2.0 && table[4].value == 4.0,
          "function table rows and values");
    auto partialTable = Vektorix::FunctionTable::generate(Vektorix::Parser::parse("1/x"), -1.0, 1.0, 3, solver);
    check(partialTable[1].success == false && partialTable[0].success && partialTable[2].success,
          "function table reports domain errors per row");

    // Validasi Fisika & Elektro
    checkValue("qe", 1.602176634e-19);
    checkValue("h", 6.62607015e-34);
    checkValue("kb", 1.380649e-23);
    checkValue("me", 9.1093837015e-31);

    // Phasor test: (3 + 4j) magnitude is 5, phase is ~53.13 deg
    Vektorix::ComplexPhasor z1(3.0, 4.0);
    check(std::abs(z1.magnitude() - 5.0) < 1e-9, "phasor magnitude");
    check(std::abs(z1.phaseDeg() - 53.13010235) < 1e-4, "phasor phase");

    // Parallel impedance: (10 || 10) = 5
    Vektorix::ComplexPhasor zRes1(10.0, 0.0);
    Vektorix::ComplexPhasor zRes2(10.0, 0.0);
    auto zPar = Vektorix::ComplexPhasor::parallel(zRes1, zRes2);
    check(std::abs(zPar.real() - 5.0) < 1e-9, "parallel impedance");

    // RLC Resonance: L = 10mH (0.01 H), C = 100uF (0.0001 F) -> f0 = 1 / (2*pi*sqrt(1e-6)) = 1000 / (2*pi) ~= 159.1549 Hz
    auto rlc = Vektorix::ElectricalEngine::rlcResonance(10.0, 0.01, 0.0001);
    check(std::abs(rlc.f0 - 159.154943) < 1e-4, "RLC resonance frequency");

    // AC Power test: 220V, 5A, phase difference 30 deg -> S = 1100 VA, P = 1100 * cos(30) = 952.6279 W
    auto power = Vektorix::ElectricalEngine::calculateACPower(220.0, 5.0, 30.0);
    check(std::abs(power.apparentPower - 1100.0) < 1e-6, "AC Apparent power");
    check(std::abs(power.realPower - 952.627944) < 1e-4, "AC Real power");
    check(std::abs(power.powerFactor - 0.866025) < 1e-4, "AC Power factor");

    // Engineering notation test
    check(Vektorix::ElectricalEngine::toEngineeringString(0.0000047, "F") == "4.700 uF", "engineering notation uF");
    check(Vektorix::ElectricalEngine::toEngineeringString(15000.0, "Ohm") == "15.000 kOhm", "engineering notation kOhm");

    // Kalkulator elektrikal terpadu (konversi daya, baterai, embedded)
    {
        using namespace Vektorix::ElectricalCalc;
        auto dc = ampsToWatts(10.0, 12.0, CircuitType::DC, 1.0);
        check(dc.success && std::abs(dc.value - 120.0) < 1e-9,
              "elektrikal: amps to watts DC");

        auto ac3 = ampsToKw(10.0, 380.0, CircuitType::AC_3PHASE, 0.8);
        check(ac3.success && std::abs(ac3.value - 5.26543) < 0.01,
              "elektrikal: amps to kW AC 3-phase");

        auto current = wattsToAmps(1200.0, 220.0, CircuitType::AC_1PHASE, 0.9);
        check(current.success && std::abs(current.value - 6.060606) < 1e-5,
              "elektrikal: watts to amps AC 1-phase");

        auto kvaCurrent = kvaToAmps(10.0, 380.0, CircuitType::AC_3PHASE);
        check(kvaCurrent.success &&
              std::abs(kvaCurrent.value -
                       10000.0 / (std::sqrt(3.0) * 380.0)) < 1e-9,
              "elektrikal: kVA to amps AC 3-phase");

        auto energy = mahToWh(5000.0, 3.7);
        check(energy.success && std::abs(energy.value - 18.5) < 1e-9,
              "elektrikal: mAh to Wh");
        auto capacity = whToMah(18.5, 3.7);
        check(capacity.success && std::abs(capacity.value - 5000.0) < 1e-6,
              "elektrikal: Wh to mAh");

        auto divider = voltageDivider(12.0, 10000.0, 4700.0);
        check(divider.success &&
              std::abs(divider.value - 3.83673469) < 1e-6,
              "elektrikal: voltage divider");

        auto led = ledResistor(5.0, 2.0, 20.0);
        check(led.success && std::abs(led.value - 150.0) < 1e-9,
              "elektrikal: LED resistor");

        auto runtime = batteryRuntime(2000.0, 200.0, 85.0);
        check(runtime.success && std::abs(runtime.value - 8.5) < 1e-9,
              "elektrikal: battery runtime");

        check(std::abs(dbmToMw(0.0).value - 1.0) < 1e-12,
              "elektrikal: dBm to mW");
        check(std::abs(mwToDbm(100.0).value - 20.0) < 1e-12,
              "elektrikal: mW to dBm");

        check(!voltsToAmps(5.0, 0.0).success,
              "elektrikal: reject zero resistance");
        check(calculatorSpecs().size() >= 30,
              "elektrikal: registry has 30+ calculators");
    }

    // Fase 5: sensor/ADC, PCB design, dan thermal.
    {
        using namespace Vektorix::ElectricalCalc;

        // 12-bit, Vref 3.3 V -> 3.3 / 4095 = 0.00080586 V/LSB
        auto lsb = adcResolution(3.3, 12.0);
        check(lsb.success && std::abs(lsb.value - 3.3 / 4095.0) < 1e-12,
              "adc: resolution 12-bit 3.3V");
        check(!adcResolution(3.3, 0.0).success,
              "adc: reject zero bits");

        auto code = adcCodeToVolt(2048.0, 3.3, 12.0);
        check(code.success &&
              std::abs(code.value - 2048.0 * 3.3 / 4095.0) < 1e-9,
              "adc: code to voltage");
        check(!adcCodeToVolt(5000.0, 3.3, 12.0).success,
              "adc: reject code out of range");

        // R1 = 1000 * (12 / 3.3 - 1) = 2636.36 Ohm
        auto dividerR1 = adcDividerR1(12.0, 3.3, 1000.0);
        check(dividerR1.success &&
              std::abs(dividerR1.value - 2636.363636) < 1e-5,
              "adc: divider R1");
        check(!adcDividerR1(3.3, 5.0, 1000.0).success,
              "adc: reject Vin <= Vadc");

        // 50 mV / 2 A = 25 mOhm, disipasi 0.1 W
        auto shunt = shuntResistor(50.0, 2.0);
        check(shunt.success && std::abs(shunt.value - 0.025) < 1e-12,
              "shunt: 50mV at 2A = 25 mOhm");
        check(shunt.note.find("0.1") != std::string::npos,
              "shunt: dissipation note");

        auto loop = currentLoop420(250.0);
        check(loop.success && std::abs(loop.value - 5.0) < 1e-12,
              "sensor: 4-20mA into 250 Ohm = 5 V");
        check(loop.note.find("1 V") != std::string::npos,
              "sensor: 4-20mA lower bound note");

        // Rp_max = 300 ns / (0.8473 * 200 pF) = 1.7703 kOhm
        auto i2c = i2cPullupMax(300.0, 200.0);
        check(i2c.success && std::abs(i2c.value - 1770.33) < 0.2,
              "i2c: max pull-up");

        // IPC-2221: 2 A, 10 degC, 1 oz eksternal ~= 0.78 mm
        auto traceExt = ipcTraceWidth(2.0, 10.0, 1.0, false);
        check(traceExt.success && traceExt.value > 0.74 &&
              traceExt.value < 0.82,
              "pcb: IPC-2221 external trace width");
        auto traceInt = ipcTraceWidth(2.0, 10.0, 1.0, true);
        check(traceInt.success && traceInt.value > traceExt.value * 1.9,
              "pcb: inner layer needs ~2x width");
        check(!ipcTraceWidth(0.0, 10.0, 1.0, false).success,
              "pcb: reject zero current");

        // 0.3 mm via, 25 um plating, dT 10 -> ~1.8 A
        auto via = viaCurrent(0.3, 25.0, 10.0);
        check(via.success && via.value > 1.7 && via.value < 1.9,
              "pcb: via current capacity");

        // 50 Ohm microstrip ~= 0.2/0.36/0.035 mm on Er 4.4
        auto z0 = microstripZ0(0.2, 0.36, 0.035, 4.4);
        check(z0.success && z0.value > 45.0 && z0.value < 50.0,
              "pcb: microstrip impedance");
        check(!microstripZ0(0.2, 0.36, 0.035, 1.0).success,
              "pcb: reject Er <= 1");

        // 100 mm x 1 mm, 1 oz -> 49.14 mOhm
        auto traceR = traceResistance(100.0, 1.0, 1.0, 1.0);
        check(traceR.success &&
              std::abs(traceR.value - 1.72e-8 * 0.1 / (0.001 * 35e-6)) < 1e-9,
              "pcb: copper trace resistance");

        auto tj = junctionTemperature(25.0, 1.0, 50.0, 125.0);
        check(tj.success && std::abs(tj.value - 75.0) < 1e-12,
              "thermal: junction temperature");
        check(tj.note.find("aman") != std::string::npos,
              "thermal: margin note when safe");
        auto tjHot = junctionTemperature(25.0, 3.0, 50.0, 125.0);
        check(tjHot.value == 175.0 &&
              tjHot.note.find("MELEBIHI") != std::string::npos,
              "thermal: over-temperature warning");

        auto cRate = batteryCRate(1000.0, 2000.0);
        check(cRate.success && std::abs(cRate.value - 0.5) < 1e-12,
              "battery: C-rate");
        check(cRate.note.find("2") != std::string::npos,
              "battery: C-rate runtime note");

        // Registry: >= 40 kalkulator dan flag input integer untuk bit ADC.
        check(calculatorSpecs().size() >= 40,
              "registry: 40+ calculators after phase 5");
        bool adcBitsIsInteger = false;
        for (const auto& spec : calculatorSpecs()) {
            if (std::string(spec.name) == "ADC Resolusi (LSB)")
                adcBitsIsInteger = spec.integerInputs[1];
        }
        check(adcBitsIsInteger, "registry: ADC bits marked as integer input");
    }

    // Fase 6: power elektronika dan sensor lanjutan.
    {
        using namespace Vektorix::ElectricalCalc;

        // Buck: D = (5 + 0.5) / (12 + 0.5) = 0.44
        auto buck = buckDutyCycle(12.0, 5.0, 0.5);
        check(buck.success && std::abs(buck.value - 0.44) < 1e-12,
              "buck: duty cycle 12V->5V");
        check(!buckDutyCycle(5.0, 12.0, 0.5).success,
              "buck: reject Vout >= Vin");

        // Boost: D = 1 - (5 - 0.5) / (12 - 0.5) = 0.6087
        auto boost = boostDutyCycle(5.0, 12.0, 0.5);
        check(boost.success &&
              std::abs(boost.value - (1.0 - 4.5 / 11.5)) < 1e-12,
              "boost: duty cycle 5V->12V");
        check(!boostDutyCycle(12.0, 5.0, 0.5).success,
              "boost: reject Vout <= Vin");

        // NTC: R = R0 harus menghasilkan tepat 25 degC
        auto ntcRoom = ntcBeta(10000.0, 3950.0, 10000.0);
        check(ntcRoom.success && std::abs(ntcRoom.value - 25.0) < 1e-6,
              "ntc: R = R0 -> 25 degC");
        auto ntcHot = ntcBeta(10000.0, 3950.0, 1000.0);
        check(ntcHot.success && ntcHot.value > 80.0 && ntcHot.value < 95.0,
              "ntc: 1k from 10k/3950 is ~88 degC");
        check(!ntcBeta(0.0, 3950.0, 1000.0).success,
              "ntc: reject zero R0");

        // 4-20 mA scaling ke 0-100 %
        check(std::abs(currentLoopScaling(12.0, 0.0, 100.0).value - 50.0) < 1e-12,
              "loop: 12 mA -> 50 %");
        check(std::abs(currentLoopScaling(20.0, 0.0, 100.0).value - 100.0) < 1e-12,
              "loop: 20 mA -> 100 %");
        check(std::abs(currentLoopScaling(4.0, 0.0, 100.0).value - 0.0) < 1e-12,
              "loop: 4 mA -> 0 %");
        check(currentLoopScaling(3.0, 0.0, 100.0).note.find("PERINGATAN") !=
                  std::string::npos,
              "loop: under-range warning");

        // PT100
        check(std::abs(pt100Temperature(100.0).value) < 1e-9,
              "pt100: 100 Ohm -> 0 degC");
        auto pt100Hot = pt100Temperature(138.5055);
        check(pt100Hot.success && std::abs(pt100Hot.value - 100.0) < 0.05,
              "pt100: 138.5055 Ohm -> 100 degC");
        check(!pt100Temperature(0.0).success,
              "pt100: reject zero resistance");

        // Divider worst-case: nominal 12 * 4.7k / 14.7k
        auto worst = dividerWorstCase(12.0, 10000.0, 4700.0, 1.0);
        const double nominal = 12.0 * 4700.0 / 14700.0;
        check(worst.success && std::abs(worst.value - nominal) < 1e-12,
              "divider: worst-case nominal");
        check(worst.note.find("min") != std::string::npos &&
              worst.note.find("max") != std::string::npos,
              "divider: worst-case range note");
        check(!dividerWorstCase(12.0, 10000.0, 4700.0, 100.0).success,
              "divider: reject tolerance >= 100%");

        check(calculatorSpecs().size() >= 45,
              "registry: 45+ calculators after phase 6");
    }

    // Fase 7: feedback divider, load cell, dan Steinhart-Hart.
    {
        using namespace Vektorix::ElectricalCalc;

        // R1 = 10000 * (5 / 1.25 - 1) = 30000 Ohm
        auto fb = feedbackDividerR1(5.0, 1.25, 10000.0);
        check(fb.success && std::abs(fb.value - 30000.0) < 1e-9,
              "feedback: 5V from 1.25V ref, 10k bottom");
        check(!feedbackDividerR1(1.0, 1.25, 10000.0).success,
              "feedback: reject Vout <= Vref");

        // Load cell 5V, 2 mV/V, 10 kg -> FS 10 mV; 10 mV = 10 kg
        auto lc = loadCellWeight(5.0, 2.0, 10.0, 10.0);
        check(lc.success && std::abs(lc.value - 10.0) < 1e-9,
              "loadcell: full scale reading");
        auto lcHalf = loadCellWeight(5.0, 2.0, 10.0, 5.0);
        check(lcHalf.success && std::abs(lcHalf.value - 5.0) < 1e-9,
              "loadcell: half scale reading");
        check(lcHalf.note.find("10 mV") != std::string::npos,
              "loadcell: full-scale note");
        check(!loadCellWeight(0.0, 2.0, 10.0, 5.0).success,
              "loadcell: reject zero excitation");

        // Steinhart-Hart 10k NTC -> ~25 degC
        auto sh = ntcSteinhartHart(10000.0, 1.129148e-3, 2.34125e-4,
                                   8.76741e-8);
        check(sh.success && std::abs(sh.value - 25.0) < 0.1,
              "ntc: steinhart-hart 10k -> 25 degC");
        check(!ntcSteinhartHart(0.0, 1.129148e-3, 2.34125e-4,
                                8.76741e-8).success,
              "ntc: steinhart-hart reject zero R");

        check(calculatorSpecs().size() >= 50,
              "registry: 50+ calculators after phase 7");
    }

    // Fase 8: oversampling, annular ring, dan kalibrasi 2 titik.
    {
        using namespace Vektorix::ElectricalCalc;

        // 12-bit + 2 bit -> OSR 16, resolusi efektif 14-bit, +12.04 dB
        auto os = adcOversampling(12.0, 2.0);
        check(os.success && std::abs(os.value - 16.0) < 1e-12,
              "oversampling: 2 extra bits -> OSR 16");
        check(os.note.find("14-bit") != std::string::npos,
              "oversampling: effective resolution note");
        check(std::abs(adcOversampling(12.0, 0.0).value - 1.0) < 1e-12,
              "oversampling: zero extra bits -> OSR 1");
        check(!adcOversampling(0.0, 2.0).success,
              "oversampling: reject base bits 0");
        check(!adcOversampling(12.0, 9.0).success,
              "oversampling: reject extra bits > 8");

        // (0.6 - 0.3)/2 - 0.05 = 0.10 mm
        auto ring = annularRing(0.6, 0.3, 0.05);
        check(ring.success && std::abs(ring.value - 0.10) < 1e-12,
              "ring: 0.6/0.3 pad-drill -> 0.10 mm");
        auto ringThin = annularRing(0.30, 0.25, 0.02);
        check(ringThin.success &&
              ringThin.note.find("PERINGATAN") != std::string::npos,
              "ring: warn when below 0.05 mm");
        check(!annularRing(0.3, 0.4, 0.02).success,
              "ring: reject pad <= drill");

        // m = 0.125, b = -12.5
        auto cal = sensorCalibration(100.0, 0.0, 900.0, 100.0);
        check(cal.success && std::abs(cal.value - 0.125) < 1e-12,
              "calibration: slope");
        check(cal.note.find("-12.5") != std::string::npos,
              "calibration: offset note");
        check(!sensorCalibration(100.0, 0.0, 100.0, 100.0).success,
              "calibration: reject identical raw points");

        check(calculatorSpecs().size() >= 55,
              "registry: 55+ calculators after phase 8");
    }

    // Fase 9: induktor SMPS dan konfigurasi timer PWM.
    {
        using namespace Vektorix::ElectricalCalc;

        // Buck 12->5 V, 500 kHz, ripple 0.5 A -> 11.667 uH
        auto buckL = buckInductor(12.0, 5.0, 500.0, 0.5);
        check(buckL.success && std::abs(buckL.value - 11.6667) < 0.01,
              "inductor: buck 12->5V 500kHz");
        check(!buckInductor(5.0, 12.0, 500.0, 0.5).success,
              "inductor: reject buck with Vout >= Vin");

        // Boost 5->12 V, 500 kHz, ripple 0.3 A -> 19.444 uH
        auto boostL = boostInductor(5.0, 12.0, 500.0, 0.3);
        check(boostL.success && std::abs(boostL.value - 19.4444) < 0.01,
              "inductor: boost 5->12V 500kHz");
        check(!boostInductor(12.0, 5.0, 500.0, 0.3).success,
              "inductor: reject boost with Vout <= Vin");

        // 72 MHz / 72 / 10 kHz -> ARR 99, CCR 50 @ 50 %
        auto pwm = pwmTimerConfig(72.0, 72.0, 10.0, 50.0);
        check(pwm.success && std::abs(pwm.value - 99.0) < 1e-12,
              "pwm: ARR for 72MHz/72/10kHz");
        check(pwm.note.find("ARR = 99") != std::string::npos,
              "pwm: ARR in note");
        check(pwm.note.find("CCR = 50") != std::string::npos,
              "pwm: CCR in note for 50%");

        auto pwm25 = pwmTimerConfig(72.0, 72.0, 10.0, 25.0);
        check(pwm25.note.find("CCR = 25") != std::string::npos,
              "pwm: CCR in note for 25%");

        check(!pwmTimerConfig(72.0, 0.0, 10.0, 50.0).success,
              "pwm: reject prescaler 0");
        check(!pwmTimerConfig(72.0, 72.0, 10.0, 101.0).success,
              "pwm: reject duty > 100%");
        check(!pwmTimerConfig(72.0, 1.0, 0.5, 50.0).success,
              "pwm: reject ARR overflow 16-bit");

        check(calculatorSpecs().size() >= 58,
              "registry: 58+ calculators after phase 9");
    }

    // Fase 10: output filter, efisiensi, dan timer input capture.
    {
        using namespace Vektorix::ElectricalCalc;

        // C = 0.5 / (8 * 500k * 0.01) = 12.5 uF
        auto bCap = buckOutputCap(0.5, 500.0, 10.0);
        check(bCap.success && std::abs(bCap.value - 12.5) < 1e-9,
              "cap: buck output 12.5 uF");

        // D = 1 - 5/12; C = 1 * D / (500k * 0.01) = 116.667 uF
        auto boostCap = boostOutputCap(5.0, 12.0, 1.0, 500.0, 10.0);
        check(boostCap.success &&
              std::abs(boostCap.value - 116.6667) < 0.01,
              "cap: boost output 116.667 uF");
        check(!boostOutputCap(12.0, 5.0, 1.0, 500.0, 10.0).success,
              "cap: reject boost with Vout <= Vin");

        // 12 W in, 10 W out -> 83.33 %
        auto eff = converterEfficiency(12.0, 1.0, 5.0, 2.0);
        check(eff.success && std::abs(eff.value - 83.3333) < 0.01,
              "efficiency: 12W -> 10W");
        check(eff.note.find("2") != std::string::npos,
              "efficiency: loss note");
        check(!converterEfficiency(12.0, 1.0, 12.0, 2.0).success,
              "efficiency: reject Pout > Pin");

        // 72 MHz / 72 / (99 + 1) = 10 kHz, duty 25 / 100 = 25 %
        auto cap = timerInputCapture(72.0, 72.0, 99.0, 25.0);
        check(cap.success && std::abs(cap.value - 10.0) < 1e-9,
              "capture: 72MHz/72/ARR99 -> 10 kHz");
        check(cap.note.find("25%") != std::string::npos,
              "capture: duty 25% in note");
        check(!timerInputCapture(72.0, 72.0, 99.0, 100.0).success,
              "capture: reject CCR > ARR");
        check(!timerInputCapture(72.0, 72.5, 99.0, 25.0).success,
              "capture: reject fractional prescaler");

        // Spec 5 input (boost cap) harus terdaftar dengan inputCount 5.
        bool boostCapFiveInputs = false;
        for (const auto& spec : calculatorSpecs()) {
            if (std::string(spec.name) == "Boost Output Cap (C)")
                boostCapFiveInputs = (spec.inputCount == 5);
        }
        check(boostCapFiveInputs, "registry: boost cap has 5 inputs");

        check(calculatorSpecs().size() >= 62,
              "registry: 62+ calculators after phase 10");
    }

    // Fase 11: filter RC, EMA, dan PID.
    {
        using namespace Vektorix::ElectricalCalc;

        // R 10k, C 100 nF -> fc = 159.1549 Hz
        auto lpf = rcLowPassFilter(10000.0, 100000.0);
        check(lpf.success && std::abs(lpf.value - 159.154943) < 1e-3,
              "filter: RC low-pass cutoff 10k/100nF");
        check(!rcLowPassFilter(0.0, 100000.0).success,
              "filter: reject zero resistance");

        // alpha = 1 / (10 + 1)
        auto ema = emaAlpha(10.0, 1.0);
        check(ema.success && std::abs(ema.value - 1.0 / 11.0) < 1e-12,
              "ema: alpha for RC 10ms / Ts 1ms");
        check(!emaAlpha(10.0, 0.0).success,
              "ema: reject zero sampling time");

        // Ku 10, Tu 2 -> Kp 6, Ti 1, Td 0.25
        auto zn = pidZieglerNichols(10.0, 2.0);
        check(zn.success && std::abs(zn.value - 6.0) < 1e-12,
              "pid: Ziegler-Nichols Kp");
        check(zn.note.find("Ti = 1") != std::string::npos,
              "pid: ZN Ti note");
        check(zn.note.find("Td = 0.25") != std::string::npos,
              "pid: ZN Td note");
        check(!pidZieglerNichols(0.0, 2.0).success,
              "pid: reject zero Ku");

        // Ki = 6 * 0.01 / 1 = 0.06, Kd = 6 * 0.25 / 0.01 = 150
        auto disc = pidDiscrete(6.0, 1.0, 0.25, 10.0);
        check(disc.success && std::abs(disc.value - 6.0) < 1e-12,
              "pid: discrete Kp passthrough");
        check(disc.note.find("Ki = 0.06") != std::string::npos,
              "pid: discrete Ki");
        check(disc.note.find("Kd = 150") != std::string::npos,
              "pid: discrete Kd");
        check(pidDiscrete(6.0, 1.0, 0.0, 10.0).success,
              "pid: Td = 0 allowed");
        check(!pidDiscrete(6.0, 0.0, 0.25, 10.0).success,
              "pid: reject zero Ti");

        check(calculatorSpecs().size() >= 66,
              "registry: 66+ calculators after phase 11");
    }

    // Fase 12: anti-windup, trace L/C, ESR loss.
    {
        using namespace Vektorix::ElectricalCalc;

        // I_max = 255 / 0.06 = 4250
        auto aw = pidAntiWindup(6.0, 0.06, 255.0, -255.0);
        check(aw.success && std::abs(aw.value - 4250.0) < 1e-9,
              "anti-windup: clamp integral");
        check(aw.note.find("Clamp I_term") != std::string::npos,
              "anti-windup: clamp note");
        check(!pidAntiWindup(6.0, 0.0, 255.0, -255.0).success,
              "anti-windup: reject zero Ki");

        // L = Z0 * sqrt(Er_eff) / 11.8 ≈ 9.1 nH/inch
        auto lc = traceLC(0.2, 0.2, 0.035, 4.4);
        check(lc.success && lc.value > 5.0 && lc.value < 10.0,
              "trace L/C: inductance range");
        check(lc.note.find("Z0") != std::string::npos,
              "trace L/C: impedance note");
        check(!traceLC(0.2, 0.2, 0.035, 1.0).success,
              "trace L/C: reject Er <= 1");

        // I_rms = 0.5 / sqrt(12) = 0.1443 A; P = 0.0010417 W
        auto esr = buckCapRmsLoss(0.5, 50.0);
        check(esr.success && std::abs(esr.value - 0.0010417) < 1e-5,
              "esr loss: buck cap RMS");
        check(esr.note.find("0.144") != std::string::npos,
              "esr loss: I_rms note");
        check(!buckCapRmsLoss(0.0, 50.0).success,
              "esr loss: reject zero ripple");

        check(calculatorSpecs().size() >= 69,
              "registry: 69+ calculators after phase 12");
    }

    // Fase 13: boost ESR loss dan differential pair impedance.
    {
        using namespace Vektorix::ElectricalCalc;

        // D = 1 - 5/12 = 0.5833; I_rms = 1 * sqrt(0.5833/0.4167) = 1.1832 A
        // P = 1.1832^2 * 0.05 = 0.0700 W
        auto boostEsr = boostCapRmsLoss(5.0, 12.0, 1.0, 50.0);
        check(boostEsr.success && std::abs(boostEsr.value - 0.0700) < 0.001,
              "boost esr: 0.0700 W");
        check(boostEsr.note.find("I_rms") != std::string::npos,
              "boost esr: I_rms note");
        check(!boostCapRmsLoss(12.0, 5.0, 1.0, 50.0).success,
              "boost esr: reject Vout <= Vin");

        // Z_diff = 2 * 50 * (1 - 0.48 * exp(-0.96 * 1)) = 81.62
        auto diff = diffPairImpedance(50.0, 0.2, 0.2);
        check(diff.success && std::abs(diff.value - 81.62) < 0.1,
              "diff pair: 81.62 Ohm");
        check(diff.note.find("90 Ohm") != std::string::npos,
              "diff pair: target note");
        check(!diffPairImpedance(50.0, 0.0, 0.2).success,
              "diff pair: reject zero spacing");

        check(calculatorSpecs().size() >= 76,
              "registry: 76+ calculators final");
    }

    // Validasi Qalculate & Embedded Engine
    // 1. Parser Hexadecimal & Binary
    checkValue("0x10 + 5", 21.0);
    checkValue("0b1010 + 0b0101", 15.0);
    checkValue("0o17", 15.0);
    checkValue("0xFF", 255.0);

    // 2. Bitwise Registers
    using WS = Vektorix::EmbeddedBitwiseEngine::WordSize;
    uint64_t reg = 0xAA; // 10101010
    check(Vektorix::EmbeddedBitwiseEngine::toHexString(reg, WS::U8) == "0xAA", "hex format U8");
    check(Vektorix::EmbeddedBitwiseEngine::setBit(reg, 0, WS::U8) == 0xAB, "set bit 0");
    check(Vektorix::EmbeddedBitwiseEngine::clearBit(reg, 1, WS::U8) == 0xA8, "clear bit 1");
    check(Vektorix::EmbeddedBitwiseEngine::shiftLeft(0x80, 1, WS::U8) == 0,
          "left shift is masked to word size");
    check(Vektorix::EmbeddedBitwiseEngine::shiftRight(0x80, 7, WS::U8) == 1,
          "right shift within word size");
    check(Vektorix::EmbeddedBitwiseEngine::toggleBit(0, 63, WS::U64) == (1ULL << 63),
          "toggle highest U64 bit");
    checkOutOfRange([] { Vektorix::EmbeddedBitwiseEngine::shiftLeft(1, -1, WS::U8); },
                    "negative left shift is rejected");
    checkOutOfRange([] { Vektorix::EmbeddedBitwiseEngine::shiftRight(1, 8, WS::U8); },
                    "shift by word width is rejected");
    checkOutOfRange([] { Vektorix::EmbeddedBitwiseEngine::shiftLeft(1, 64, WS::U64); },
                    "U64 shift by 64 is rejected");
    checkOutOfRange([] { Vektorix::EmbeddedBitwiseEngine::shiftRight(1, -1, WS::U64); },
                    "negative right shift is rejected");
    checkOutOfRange([] { Vektorix::EmbeddedBitwiseEngine::setBit(0, -1, WS::U8); },
                    "negative bit position is rejected");
    checkOutOfRange([] { Vektorix::EmbeddedBitwiseEngine::clearBit(0, 8, WS::U8); },
                    "bit position at word width is rejected");
    checkOutOfRange([] { Vektorix::EmbeddedBitwiseEngine::toggleBit(0, 64, WS::U64); },
                    "U64 bit position 64 is rejected");

    // 3. Dimensional Unit Conversion
    double resConvert = 0.0;
    check(Vektorix::UnitConversionEngine::convert(47.0, "uF", "pF", resConvert) && std::abs(resConvert - 47000000.0) < 1e-3, "convert uF to pF");
    check(Vektorix::UnitConversionEngine::convert(1.5, "kOhm", "Ohm", resConvert) && std::abs(resConvert - 1500.0) < 1e-3, "convert kOhm to Ohm");
    check(Vektorix::UnitConversionEngine::convert(2500.0, "mV", "V", resConvert) && std::abs(resConvert - 2.5) < 1e-6, "convert mV to V");
    check(Vektorix::UnitConversionEngine::convert(180.0, "deg", "rad", resConvert) &&
          std::abs(resConvert - std::acos(-1.0)) < 1e-12, "convert degrees to radians");
    check(Vektorix::UnitConversionEngine::convert(100.0, "rad", "Gy", resConvert) &&
          std::abs(resConvert - 1.0) < 1e-12, "resolve duplicate rad symbols by dimension");
    check(Vektorix::UnitConversionEngine::convert(12.0, "in", "cm", resConvert) &&
          std::abs(resConvert - 30.48) < 1e-12, "convert inches to centimeters");
    check(Vektorix::UnitConversionEngine::convert(1.0, "kWh", "J", resConvert) &&
          std::abs(resConvert - 3.6e6) < 1e-6, "convert kilowatt-hours to joules");
    check(Vektorix::UnitConversionEngine::convert(0.0, "degC", "degF", resConvert) &&
          std::abs(resConvert - 32.0) < 1e-10, "convert Celsius to Fahrenheit");
    check(Vektorix::UnitConversionEngine::convert(32.0, "degF", "degC", resConvert) &&
          std::abs(resConvert) < 1e-10, "convert Fahrenheit to Celsius");
    check(Vektorix::UnitConversionEngine::convert(1.0, "KiB", "B", resConvert) &&
          std::abs(resConvert - 1024.0) < 1e-12, "convert kibibytes to bytes");
    check(Vektorix::UnitConversionEngine::convert(1.0, "Ci", "Bq", resConvert) &&
          std::abs(resConvert - 3.7e10) < 1e-3, "convert curies to becquerels");
    check(Vektorix::UnitConversionEngine::convert(100.0, "percent", "ratio", resConvert) &&
          std::abs(resConvert - 1.0) < 1e-12, "convert percent to ratio");
    check(Vektorix::UnitConversionEngine::convert(72.0, "pt", "in", resConvert) &&
          std::abs(resConvert - 1.0) < 1e-12, "convert typography points to inches");
    check(!Vektorix::UnitConversionEngine::convert(10.0, "V", "Ohm", resConvert), "reject mismatched unit dimensions");

    // 4. Timer & ADC MCU
    // 72MHz / ((71 + 1) * (999 + 1)) = 72e6 / 72000 = 1000 Hz
    double pwmFreq = Vektorix::EmbeddedCalculators::timerFrequency(72000000.0, 71, 999);
    check(std::abs(pwmFreq - 1000.0) < 1e-4, "MCU timer PWM frequency calculation");
    // 12-bit ADC at 3.3V, val 2048 -> ~1.65V
    double adcVolt = Vektorix::EmbeddedCalculators::adcToVoltage(2048, 12, 3.3);
    check(std::abs(adcVolt - 1.6504) < 1e-2, "12-bit ADC voltage reading");

    // 5. Validasi Fitur Lanjutan: Faktorial, Matriks 3x3 (Soal 6 & 7), Sigma (Soal 5), dan Root Finder (Soal 9)
    // A. Faktorial fact(5) = 120
    checkValue("fact(5)", 120.0);
    check(Vektorix::SequenceEngine::factorial(6) == 720.0, "SequenceEngine::factorial(6)");
    bool factorialNegativeRejected = false;
    try {
        (void)Vektorix::SequenceEngine::factorial(-1);
    } catch (const std::invalid_argument&) {
        factorialNegativeRejected = true;
    }
    check(factorialNegativeRejected, "SequenceEngine rejects negative factorial");
    bool factorialOverflowRejected = false;
    try {
        (void)Vektorix::SequenceEngine::factorial(171);
    } catch (const std::out_of_range&) {
        factorialOverflowRejected = true;
    }
    check(factorialOverflowRejected, "SequenceEngine rejects factorial overflow");

    // B. Matriks Soal No. 6:
    // A = [[2, -1, 3], [0, 4, -2], [1, 5, 1]] -> det(A) = 2*(4*1 - (-2)*5) - (-1)*(0*1 - (-2)*1) + 3*(0*5 - 4*1) = 2*(14) + 1*(2) + 3*(-4) = 28 + 2 - 12 = 18
    Eigen::Matrix3d matSoal6;
    matSoal6 << 2, -1,  3,
                0,  4, -2,
                1,  5,  1;
    double det6 = Vektorix::MatrixEngine::computeDeterminant3x3(matSoal6);
    check(std::abs(det6 - 18.0) < 1e-9, "Soal 6: det(Matrix3x3) == 18");

    // C. Matriks Soal No. 7: Invers A dan A^(-1)*B
    Eigen::Matrix3d matA, matB, invA;
    matA << 1,  2, -1,
            0,  3,  4,
            2, -2,  5;
    matB << 3, -1,  2,
            1,  0, -2,
            4,  1,  3;
    std::string invErr;
    check(Vektorix::MatrixEngine::invertMatrix3x3(matA, invA, invErr), "Soal 7: Matrix A is invertible");
    Eigen::Matrix3d prod = Vektorix::MatrixEngine::multiply3x3(invA, matB);
    // Verifikasi bahwa A * prod == B
    Eigen::Matrix3d checkB = matA * prod;
    check((checkB - matB).norm() < 1e-9, "Soal 7: A * (A^-1 * B) == B");

    // D. Deret Sigma Soal No. 5: sum(n=1 to 1000) n^3 = (1000 * 1001 / 2)^2 = 500500^2 = 250500250000
    auto nCubed = Vektorix::Parser::parse("n^3");
    double sigma5 = Vektorix::SequenceEngine::evaluateSigma(nCubed, "n", 1, 1000, solver);
    check(std::abs(sigma5 - 250500250000.0) < 1.0, "Soal 5: Sigma sum(n=1 to 1000) n^3 == 250500250000");

    // E. Root Finder Soal No. 9: x^5 - 3x^3 + 2x - 1 = 0
    auto poly9 = Vektorix::Parser::parse("x^5 - 3*x^3 + 2*x - 1");
    auto rootRes = Vektorix::RootSolverEngine::findRoot(poly9, 1.0, 2.0, solver, false, 1e-12);
    check(rootRes.success, "Soal 9: Root finder converges");
    // Cek f(root) ~ 0
    auto checkF = solver.evaluate(poly9, false, {{"x", rootRes.root}});
    check(checkF.success && std::abs(checkF.finalValue) < 1e-10, "Soal 9: Root evaluates to zero");

    // Fase A: IEEE-754, two's complement, UART BRR.
    {
        auto r1 = Vektorix::EmbeddedCalc::ieee754FloatToHex(1.0f);
        check(r1.success && std::abs(r1.value - 0x3F800000u) < 1.0,
              "embedded: IEEE-754 1.0f -> 0x3F800000");
        check(r1.note.find("0x3F800000") != std::string::npos,
              "embedded: IEEE-754 hex note");

        auto r2 = Vektorix::EmbeddedCalc::twosComplement(-1, 8);
        check(r2.success && std::abs(r2.value - 255.0) < 1e-9,
              "embedded: two's complement -1 (8-bit) -> 255");
        check(r2.note.find("0xFF") != std::string::npos,
              "embedded: two's complement hex note");

        auto r3 = Vektorix::EmbeddedCalc::uartBaudRate(72.0, 115200.0);
        check(r3.success, "embedded: UART BRR success");
        check(r3.note.find("Error:") != std::string::npos,
              "embedded: UART BRR error note");
        check(!Vektorix::EmbeddedCalc::uartBaudRate(0.0, 115200.0).success,
              "embedded: UART reject zero clock");
    }

    // Fase B: Radio & RF.
    {
        using namespace Vektorix::RFCalc;

        // FSPL: 1 km, 100 MHz -> 20log(1)+20log(100)+32.44 = 0+40+32.44 = 72.44 dB
        auto fs = fspl(1.0, 100.0);
        check(fs.success && std::abs(fs.value - 72.44) < 1e-9,
              "rf: FSPL 1km 100MHz");
        check(!fspl(0.0, 100.0).success, "rf: FSPL reject zero distance");

        // VSWR 2.0 -> RL = -20log(1/3) = 9.542 dB
        auto rl = vswrToReturnLoss(2.0);
        check(rl.success && std::abs(rl.value - 9.5424) < 0.001,
              "rf: VSWR 2 -> RL 9.54 dB");
        check(!vswrToReturnLoss(0.5).success, "rf: VSWR reject < 1");

        // NF 3 dB -> T = 290*(10^0.3 - 1) = 290*(1.995-1) = 288.6 K
        auto nt = nfToNoiseTemp(3.0);
        check(nt.success && std::abs(nt.value - 288.6) < 1.0,
              "rf: NF 3dB -> noise temp");

        // Antenna: 100 MHz, VF 0.95 -> lambda = 2.848 m; quarter = 0.712 m
        auto ant = antennaLength(100.0, 0.95);
        check(ant.success && ant.value > 2.8 && ant.value < 2.9,
              "rf: antenna wavelength 100MHz");
        check(ant.note.find("Quarter-wave") != std::string::npos,
              "rf: antenna quarter-wave note");
    }

    // Komponen standar E24/E96.
    {
        using namespace Vektorix::ElectricalCalc;
        // 10k -> E24 nearest 10k (exact)
        auto e24 = findNearestStandardResistor(10000.0, 24);
        check(e24.success && std::abs(e24.value - 10000.0) < 1e-9,
              "e24: 10k exact");
        // 12345 Ohm -> nearest E24 ~ 12000
        auto e24b = findNearestStandardResistor(12345.0, 24);
        check(e24b.success && e24b.value > 11000 && e24b.value < 13000,
              "e24: 12345 -> ~12k");
        // E96 12345 -> closer (12.4k)
        auto e96 = findNearestStandardResistor(12345.0, 96);
        check(e96.success && e96.value > 12000 && e96.value < 12600,
              "e96: 12345 -> ~12.4k");
        check(e96.value >= e24b.value - 1000, "e96 at least as close");
        check(!findNearestStandardResistor(0.0, 24).success,
              "e24: reject zero target");
    }

    // Brutal Testing Tier 1: Boundary Safety
    {
        using namespace Vektorix::ElectricalCalc;
        using CT = Vektorix::ElectricalCalc::CircuitType;

        const double edges[] = {
            0.0, -0.0, 1e-300, -1e-300, 1e300, -1e300,
            std::numeric_limits<double>::infinity(),
            -std::numeric_limits<double>::infinity(),
            std::numeric_limits<double>::quiet_NaN(),
            1e-15, 1e15, 42.0
        };

        for (double v : edges) {
            // Power
            auto r1 = ampsToWatts(v, 12.0, CT::DC, 1.0);
            check(r1.success || !r1.errorMsg.empty(), "boundary: ampsToWatts no crash");
            
            auto r2 = ampsToKw(v, 12.0, CT::DC, 1.0);
            check(r2.success || !r2.errorMsg.empty(), "boundary: ampsToKw no crash");
            
            auto r3 = wattsToAmps(v, 12.0, CT::DC, 1.0);
            check(r3.success || !r3.errorMsg.empty(), "boundary: wattsToAmps no crash");
            
            auto r4 = ampsToVa(v, 12.0, CT::DC);
            check(r4.success || !r4.errorMsg.empty(), "boundary: ampsToVa no crash");
            
            auto r5 = ampsToKva(v, 12.0, CT::DC);
            check(r5.success || !r5.errorMsg.empty(), "boundary: ampsToKva no crash");
            
            auto r6 = kwToAmps(v, 12.0, CT::DC, 1.0);
            check(r6.success || !r6.errorMsg.empty(), "boundary: kwToAmps no crash");
            
            auto r7 = vaToWatts(v, CT::DC, 1.0);
            check(r7.success || !r7.errorMsg.empty(), "boundary: vaToWatts no crash");
            
            auto r8 = kwToKva(v, 1.0);
            check(r8.success || !r8.errorMsg.empty(), "boundary: kwToKva no crash");
            
            auto r9 = kvaToKw(v, 1.0);
            check(r9.success || !r9.errorMsg.empty(), "boundary: kvaToKw no crash");
            
            auto r10 = kvaToAmps(v, 12.0, CT::DC);
            check(r10.success || !r10.errorMsg.empty(), "boundary: kvaToAmps no crash");
            
            auto r11 = wattsToKwh(v, 2.0);
            check(r11.success || !r11.errorMsg.empty(), "boundary: wattsToKwh no crash");
            
            auto r12 = kwhToWatts(v, 2.0);
            check(r12.success || !r12.errorMsg.empty(), "boundary: kwhToWatts no crash");
            
            auto r13 = hpToWatts(v);
            check(r13.success || !r13.errorMsg.empty(), "boundary: hpToWatts no crash");
            
            auto r14 = wattsToHp(v);
            check(r14.success || !r14.errorMsg.empty(), "boundary: wattsToHp no crash");
            

            // Ohm
            auto o1 = voltsToAmps(v, 100.0);
            check(o1.success || !o1.errorMsg.empty(), "boundary: voltsToAmps no crash");
            
            auto o2 = ampsToVolts(v, 100.0);
            check(o2.success || !o2.errorMsg.empty(), "boundary: ampsToVolts no crash");
            
            auto o3 = voltsToWattsResistive(v, 100.0);
            check(o3.success || !o3.errorMsg.empty(), "boundary: voltsToWattsResistive no crash");
            
            auto o4 = ampsToWattsResistive(v, 10.0);
            check(o4.success || !o4.errorMsg.empty(), "boundary: ampsToWattsResistive no crash");
            

            // Battery
            auto b1 = mahToWh(v, 3.7);
            check(b1.success || !b1.errorMsg.empty(), "boundary: mahToWh no crash");
            
            auto b2 = whToMah(v, 3.7);
            check(b2.success || !b2.errorMsg.empty(), "boundary: whToMah no crash");
            
            auto b3 = ahToWh(v, 12.0);
            check(b3.success || !b3.errorMsg.empty(), "boundary: ahToWh no crash");
            
            auto b4 = whToAh(v, 12.0);
            check(b4.success || !b4.errorMsg.empty(), "boundary: whToAh no crash");
            
            auto b5 = ahToCoulombs(v);
            check(b5.success || !b5.errorMsg.empty(), "boundary: ahToCoulombs no crash");
            
            auto b6 = coulombsToAh(v);
            check(b6.success || !b6.errorMsg.empty(), "boundary: coulombsToAh no crash");
            
            auto b7 = voltsToJoules(v, 10.0);
            check(b7.success || !b7.errorMsg.empty(), "boundary: voltsToJoules no crash");
            
            auto b8 = batteryRuntime(v, 200.0, 85.0);
            check(b8.success || !b8.errorMsg.empty(), "boundary: batteryRuntime no crash");
            
            auto b9 = batteryCRate(v, 2000.0);
            check(b9.success || !b9.errorMsg.empty(), "boundary: batteryCRate no crash");
            

            // Embedded
            auto e1 = voltageDivider(v, 10000.0, 4700.0);
            check(e1.success || !e1.errorMsg.empty(), "boundary: voltageDivider no crash");
            
            auto e2 = ledResistor(5.0, 2.0, v);
            check(e2.success || !e2.errorMsg.empty(), "boundary: ledResistor no crash");
            
            auto e3 = dbmToMw(v);
            check(e3.success || !e3.errorMsg.empty(), "boundary: dbmToMw no crash");
            
            auto e4 = mwToDbm(v > 0 ? v : 1.0);
            check(e4.success || !e4.errorMsg.empty(), "boundary: mwToDbm no crash");
            
            auto e5 = adcResolution(3.3, v);
            check(e5.success || !e5.errorMsg.empty(), "boundary: adcResolution no crash");
            
            auto e6 = adcCodeToVolt(v, 3.3, 12.0);
            check(e6.success || !e6.errorMsg.empty(), "boundary: adcCodeToVolt no crash");
            
            auto e7 = adcDividerR1(v, 3.3, 1000.0);
            check(e7.success || !e7.errorMsg.empty(), "boundary: adcDividerR1 no crash");
            
            auto e8 = shuntResistor(v > 0 ? v : 50.0, v > 0 ? v : 2.0);
            check(e8.success || !e8.errorMsg.empty(), "boundary: shuntResistor no crash");
            
            auto e9 = currentLoop420(v > 0 ? v : 250.0);
            check(e9.success || !e9.errorMsg.empty(), "boundary: currentLoop420 no crash");
            
            auto e10 = i2cPullupMax(v > 0 ? v : 300.0, v > 0 ? v : 200.0);
            check(e10.success || !e10.errorMsg.empty(), "boundary: i2cPullupMax no crash");
            
            auto e11 = adcOversampling(v > 0 ? 12.0 : 12.0, v > 0 ? 2.0 : 2.0);
            check(e11.success || !e11.errorMsg.empty(), "boundary: adcOversampling no crash");
            
            auto e12 = sensorCalibration(v, 0.0, v + 1.0, 100.0);
            check(e12.success || !e12.errorMsg.empty(), "boundary: sensorCalibration no crash");
            
            auto e13 = dividerWorstCase(12.0, 10000.0, 4700.0, v > 0 && v < 100 ? v : 1.0);
            check(e13.success || !e13.errorMsg.empty(), "boundary: dividerWorstCase no crash");
            
            auto e14 = ntcBeta(10000.0, 3950.0, v > 0 ? v : 10000.0);
            check(e14.success || !e14.errorMsg.empty(), "boundary: ntcBeta no crash");
            
            auto e15 = ntcSteinhartHart(v > 0 ? v : 10000.0, 1.129148e-3, 2.34125e-4, 8.76741e-8);
            check(e15.success || !e15.errorMsg.empty(), "boundary: ntcSteinhartHart no crash");
            
            auto e16 = pt100Temperature(v > 0 ? v : 100.0);
            check(e16.success || !e16.errorMsg.empty(), "boundary: pt100Temperature no crash");
            
            auto e17 = loadCellWeight(5.0, 2.0, 10.0, v);
            check(e17.success || !e17.errorMsg.empty(), "boundary: loadCellWeight no crash");
            
            auto e18 = currentLoopScaling(v > 0 && v < 25 ? v : 12.0, 0.0, 100.0);
            check(e18.success || !e18.errorMsg.empty(), "boundary: currentLoopScaling no crash");
            

            // PCB
            auto p1 = ipcTraceWidth(v > 0 ? v : 2.0, 10.0, 1.0, false);
            check(p1.success || !p1.errorMsg.empty(), "boundary: ipcTraceWidth no crash");
            
            auto p2 = viaCurrent(v > 0 ? v : 0.3, 25.0, 10.0);
            check(p2.success || !p2.errorMsg.empty(), "boundary: viaCurrent no crash");
            
            auto p3 = microstripZ0(0.2, 0.36, 0.035, v > 1 ? v : 4.4);
            check(p3.success || !p3.errorMsg.empty(), "boundary: microstripZ0 no crash");
            
            auto p4 = traceResistance(100.0, 1.0, 1.0, v > 0 ? v : 1.0);
            check(p4.success || !p4.errorMsg.empty(), "boundary: traceResistance no crash");
            
            auto p5 = annularRing(v > 0 ? 0.6 : 0.6, 0.3, 0.05);
            check(p5.success || !p5.errorMsg.empty(), "boundary: annularRing no crash");
            
            auto p6 = traceLC(0.2, 0.2, 0.035, v > 1 ? v : 4.4);
            check(p6.success || !p6.errorMsg.empty(), "boundary: traceLC no crash");
            
            auto p7 = diffPairImpedance(50.0, v > 0 ? v : 0.2, 0.2);
            check(p7.success || !p7.errorMsg.empty(), "boundary: diffPairImpedance no crash");
            

            // Power Elec
            auto pe1 = buckDutyCycle(12.0, v > 0 && v < 12 ? v : 5.0, 0.5);
            check(pe1.success || !pe1.errorMsg.empty(), "boundary: buckDutyCycle no crash");
            
            auto pe2 = boostDutyCycle(5.0, v > 5 ? v : 12.0, 0.5);
            check(pe2.success || !pe2.errorMsg.empty(), "boundary: boostDutyCycle no crash");
            
            auto pe3 = feedbackDividerR1(v > 1.25 ? v : 5.0, 1.25, 10000.0);
            check(pe3.success || !pe3.errorMsg.empty(), "boundary: feedbackDividerR1 no crash");
            
            auto pe4 = buckInductor(12.0, 5.0, 500.0, v > 0 ? v : 0.5);
            check(pe4.success || !pe4.errorMsg.empty(), "boundary: buckInductor no crash");
            
            auto pe5 = boostInductor(5.0, 12.0, 500.0, v > 0 ? v : 0.3);
            check(pe5.success || !pe5.errorMsg.empty(), "boundary: boostInductor no crash");
            
            auto pe6 = buckOutputCap(v > 0 ? v : 0.5, 500.0, 10.0);
            check(pe6.success || !pe6.errorMsg.empty(), "boundary: buckOutputCap no crash");
            
            auto pe7 = boostOutputCap(5.0, 12.0, 1.0, 500.0, v > 0 ? v : 10.0);
            check(pe7.success || !pe7.errorMsg.empty(), "boundary: boostOutputCap no crash");
            
            auto pe8 = converterEfficiency(12.0, 1.0, 5.0, v > 0 ? v : 2.0);
            check(pe8.success || !pe8.errorMsg.empty(), "boundary: converterEfficiency no crash");
            
            auto pe9 = buckCapRmsLoss(v > 0 ? v : 0.5, 50.0);
            check(pe9.success || !pe9.errorMsg.empty(), "boundary: buckCapRmsLoss no crash");
            
            auto pe10 = boostCapRmsLoss(5.0, 12.0, 1.0, v > 0 ? v : 50.0);
            check(pe10.success || !pe10.errorMsg.empty(), "boundary: boostCapRmsLoss no crash");
            

            // Thermal
            auto t1 = junctionTemperature(25.0, v > 0 ? v : 1.0, 50.0, 125.0);
            check(t1.success || !t1.errorMsg.empty(), "boundary: junctionTemperature no crash");
            

            // Control
            auto c1 = rcLowPassFilter(v > 0 ? v : 10000.0, 100000.0);
            check(c1.success || !c1.errorMsg.empty(), "boundary: rcLowPassFilter no crash");
            
            auto c2 = emaAlpha(v > 0 ? v : 10.0, 1.0);
            check(c2.success || !c2.errorMsg.empty(), "boundary: emaAlpha no crash");
            
            auto c3 = pidZieglerNichols(v > 0 ? v : 10.0, 2.0);
            check(c3.success || !c3.errorMsg.empty(), "boundary: pidZieglerNichols no crash");
            
            auto c4 = pidDiscrete(6.0, 1.0, 0.25, v > 0 ? v : 10.0);
            check(c4.success || !c4.errorMsg.empty(), "boundary: pidDiscrete no crash");
            
            auto c5 = pidAntiWindup(6.0, v > 0 ? 0.06 : 0.06, 255.0, -255.0);
            check(c5.success || !c5.errorMsg.empty(), "boundary: pidAntiWindup no crash");
            

            // Timer
            auto tm1 = pwmTimerConfig(72.0, 72.0, 10.0, v > 0 && v <= 100 ? v : 50.0);
            check(tm1.success || !tm1.errorMsg.empty(), "boundary: pwmTimerConfig no crash");
            
            auto tm2 = timerInputCapture(72.0, 72.0, 99.0, v > 0 && v <= 99 ? v : 25.0);
            check(tm2.success || !tm2.errorMsg.empty(), "boundary: timerInputCapture no crash");
            

            // RF
            auto rf1 = Vektorix::RFCalc::fspl(v > 0 ? v : 1.0, 100.0);
            check(rf1.success || !rf1.errorMsg.empty(), "boundary: fspl no crash");
            
            auto rf2 = Vektorix::RFCalc::vswrToReturnLoss(v > 1 ? v : 2.0);
            check(rf2.success || !rf2.errorMsg.empty(), "boundary: vswrToReturnLoss no crash");
            
            auto rf3 = Vektorix::RFCalc::nfToNoiseTemp(v);
            check(rf3.success || !rf3.errorMsg.empty(), "boundary: nfToNoiseTemp no crash");
            
            auto rf4 = Vektorix::RFCalc::antennaLength(v > 0 ? v : 100.0, 0.95);
            check(rf4.success || !rf4.errorMsg.empty(), "boundary: antennaLength no crash");
            

            // Components
            auto comp = findNearestStandardResistor(v > 0 ? v : 10000.0, 24);
            check(comp.success || !comp.errorMsg.empty(), "boundary: findNearestStandardResistor no crash");
            
        }
    }

    // Brutal Testing Tier 1: Round-Trip Properties
    {
        using namespace Vektorix::ElectricalCalc;
        using CT = Vektorix::ElectricalCalc::CircuitType;

        // A -> W -> A
        for (double amps : {0.1, 1.0, 5.0, 100.0}) {
            auto toW = ampsToWatts(amps, 12.0, CT::DC, 1.0);
            auto backA = wattsToAmps(toW.value, 12.0, CT::DC, 1.0);
            check(std::abs(backA.value - amps) < 1e-9, "roundtrip: amps->watts->amps");
        }
        // mAh -> Wh -> mAh
        for (double mah : {100.0, 2000.0, 10000.0}) {
            auto toWh = mahToWh(mah, 3.7);
            auto backMah = whToMah(toWh.value, 3.7);
            check(std::abs(backMah.value - mah) < 1e-6, "roundtrip: mAh->Wh->mAh");
        }
        // Ah -> Wh -> Ah
        for (double ah : {1.0, 5.0, 50.0}) {
            auto toWh = ahToWh(ah, 12.0);
            auto backAh = whToAh(toWh.value, 12.0);
            check(std::abs(backAh.value - ah) < 1e-9, "roundtrip: Ah->Wh->Ah");
        }
        // dBm -> mW -> dBm
        for (double dBm : {-30.0, 0.0, 10.0, 30.0}) {
            auto mw = dbmToMw(dBm);
            auto backDb = mwToDbm(mw.value);
            check(std::abs(backDb.value - dBm) < 1e-9, "roundtrip: dBm->mW->dBm");
        }
        // Volts -> Amps -> Volts (Ohm)
        for (double v : {1.0, 5.0, 12.0, 48.0}) {
            auto toA = voltsToAmps(v, 100.0);
            auto backV = ampsToVolts(toA.value, 100.0);
            check(std::abs(backV.value - v) < 1e-9, "roundtrip: V->A->V (Ohm)");
        }
        // Wh -> kWh -> Wh (via watts)
        for (double wh : {100.0, 1000.0}) {
            auto toW = kwhToWatts(wh / 1000.0, 1.0);
            auto backWh = wattsToKwh(toW.value, 1.0);
            check(std::abs(backWh.value - wh / 1000.0) < 1e-9, "roundtrip: kWh->W->kWh");
        }
        // HP -> W -> HP
        for (double hp : {0.5, 1.0, 5.0}) {
            auto toW = hpToWatts(hp);
            auto backHp = wattsToHp(toW.value);
            check(std::abs(backHp.value - hp) < 1e-9, "roundtrip: HP->W->HP");
        }
        // VA -> W -> VA (DC, PF=1)
        for (double va : {100.0, 1000.0}) {
            auto toW = vaToWatts(va, CT::DC, 1.0);
            // VA = W / PF for DC
            check(std::abs(toW.value - va) < 1e-9, "roundtrip: VA->W (DC)");
        }
        // kVA -> kW -> kVA
        for (double kva : {1.0, 5.0, 10.0}) {
            auto toKw = kvaToKw(kva, 0.85);
            auto backKva = kwToKva(toKw.value, 0.85);
            check(std::abs(backKva.value - kva) < 1e-9, "roundtrip: kVA->kW->kVA");
        }
        // Coulombs -> Ah -> Coulombs
        for (double c : {3600.0, 7200.0, 36000.0}) {
            auto toAh = coulombsToAh(c);
            auto backC = ahToCoulombs(toAh.value);
            check(std::abs(backC.value - c) < 1e-9, "roundtrip: C->Ah->C");
        }
        // Volts -> Joules -> (no inverse, skip)
        // ADC: code -> volts -> code (approx)
        for (int code : {0, 1024, 2048, 4095}) {
            auto v = adcCodeToVolt(static_cast<double>(code), 3.3, 12.0);
            // round-trip via resolution
            auto lsb = adcResolution(3.3, 12.0);
            double backCode = v.value / lsb.value;
            check(std::abs(backCode - code) < 1.0, "roundtrip: ADC code->V->code");
        }
    }

    // Brutal Testing Tier 1: Parser Adversarial
    {
        const char* badInputs[] = {
            "", " ", "((((", "))))", "2++3", "sin(", "sin)",
            "2**3", "1..2", "..", "1e", "1e+", "()", "sin()",
            "*2", "2*", "^2", "2^", "1/0", "0/0",
            "log(0)", "log(-1)", "asin(2)", "sqrt(-1)",
            "2^1000000", "999999999999999999999"
        };
        for (const char* bad : badInputs) {
            try {
                auto ast = Vektorix::Parser::parse(bad);
                if (ast) {
                    auto result = Vektorix::Solver{}.evaluate(ast, false);
                    check(!result.success || std::isfinite(result.finalValue),
                          "parser adversarial: finite result");
                }
            } catch (const std::exception&) {
                // Exception is acceptable for malformed input
            } catch (...) {
                check(false, "parser adversarial: non-std exception");
            }
        }

        // Deep nesting test
        std::string deepParens;
        for (int i = 0; i < 500; ++i) deepParens += "(";
        deepParens += "1";
        for (int i = 0; i < 500; ++i) deepParens += ")";
        try {
            auto ast = Vektorix::Parser::parse(deepParens);
            if (ast) {
                auto result = Vektorix::Solver{}.evaluate(ast, false);
                check(result.success && std::abs(result.finalValue - 1.0) < 1e-9,
                      "parser adversarial: deep nesting");
            }
        } catch (...) {
            // Stack overflow acceptable
        }
    }

    // Tier 4: Golden Snapshot regression test.
    {
        std::ifstream gf("tests/golden_snapshot.txt");
        if (!gf) gf.open("../tests/golden_snapshot.txt");
        if (!gf) gf.open("golden_snapshot.txt");
            std::map<std::string, const Vektorix::ElectricalCalc::CalculatorSpec*> gdisp;
            for (const auto& s : Vektorix::ElectricalCalc::calculatorSpecs())
                gdisp[s.name] = &s;
            std::string gline;
            int gtotal = 0, gbad = 0;
            while (std::getline(gf, gline)) {
                if (gline.empty() || gline[0] == '#') continue;
                std::stringstream gss(gline);
                std::vector<std::string> gc;
                std::string cell;
                while (std::getline(gss, cell, '|')) gc.push_back(cell);
                if (gc.size() < 8) continue;
                std::string gname = gc[0];
                int gn = 0;
                double gin[5] = {0,0,0,0,0};
                double gexp = 0.0;
                try {
                    gn = std::stoi(gc[1]);
                    for (int i = 0; i < 5; ++i) gin[i] = std::stod(gc[2 + i]);
                    gexp = std::stod(gc[7]);
                } catch (...) { continue; }
                auto git = gdisp.find(gname);
                if (git == gdisp.end()) continue;
                auto gr = git->second->compute(gin, Vektorix::ElectricalCalc::CircuitType::DC, 1.0);
                ++gtotal;
                if (!gr.success || !std::isfinite(gr.value)) { ++gbad; continue; }
                double rel = (std::abs(gexp) < 1e-15) ? std::abs(gr.value - gexp) : std::abs((gr.value - gexp) / gexp);
                if (rel > 1e-9) { ++gbad; if (gbad < 10) std::cerr << "GOLDEN MISMATCH: " << gname << " got " << gr.value << " exp " << gexp << "\n"; }
            }
            check(gbad == 0, "golden: snapshot regression (bad=" + std::to_string(gbad) + "/" + std::to_string(gtotal) + ")");
    }

    // RF Systems & EMC (Phase 15).
    {
        using namespace Vektorix::RFCalc;

        auto ofdm = ofdmParams(20.0, 1024.0, 0.25);
        check(ofdm.success && std::abs(ofdm.value - 19.53125) < 1e-9, "rf2: OFDM SCS");
        check(ofdm.note.find("CP length") != std::string::npos, "rf2: OFDM note");
        check(!ofdmParams(20.0, 0, 0.25).success, "rf2: OFDM reject zero FFT");

        auto gsm = gsmTimeSlot(0.577, 30.5, 156.25);
        check(gsm.success && gsm.value > 200 && gsm.value < 300, "rf2: GSM time slot bit rate");
        check(!gsmTimeSlot(0.577, 600, 156.25).success, "rf2: GSM guard >= slot");

        auto fdma = fdmaCapacity(200.0, 25.0, 5.0);
        check(fdma.success && std::abs(fdma.value - 6.0) < 1e-9, "rf2: FDMA 6 channels");

        auto fft = fftParameters(48.0, 1024);
        check(fft.success && std::abs(fft.value - 46.875) < 1e-9, "rf2: FFT resolution");
        check(fft.note.find("Nyquist") != std::string::npos, "rf2: FFT nyquist note");
        check(!fftParameters(48.0, 1000).success, "rf2: FFT reject non-power-of-2");

        auto se = shieldingEffectiveness(100.0, 1.0, 1.0);
        check(se.success && se.value > 200, "rf2: shielding effectiveness");
        check(!shieldingEffectiveness(100.0, 0, 1.0).success, "rf2: SE reject zero thickness");

        auto re = radiatedEmission(100.0, 1.0, 10.0, 3.0);
        check(re.success && re.value > 0, "rf2: radiated emission");
        check(!radiatedEmission(100.0, 1.0, 10.0, 0.0).success, "rf2: radiated reject zero distance");

        auto xt = crosstalkNext(0.2, 0.2, 1.0, 0.5);
        check(xt.success, "rf2: crosstalk NEXT");
        check(xt.note.find("s/h") != std::string::npos, "rf2: crosstalk note");

        check(Vektorix::ElectricalCalc::calculatorSpecs().size() >= 83, "registry: 83+ calculators after RF2");
    }

    if (failures != 0) {
        std::cerr << failures << " test(s) failed\n";
        return EXIT_FAILURE;
    }
    std::cout << "All core tests passed\n";
    return EXIT_SUCCESS;
}
