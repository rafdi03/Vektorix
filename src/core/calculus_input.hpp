#pragma once

#include "advanced_calculus.hpp"
#include "advanced_math.hpp"
#include "calculus.hpp"
#include "complex_math.hpp"
#include "parser.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace Vektorix {

class CalculusInputEngine {
public:
    // Periksa apakah ekspresi dimulai dengan fungsi kalkulus di tingkat atas
    static bool isCalculusExpression(const std::string& input) {
        std::string expression = trim(input);
        if (!isSingleTopLevelCall(expression)) return false;
        const std::size_t open = expression.find('(');
        if (open == std::string::npos) return false;
        std::string name = trim(expression.substr(0, open));
        toLower(name);
        return isCalculusFunction(name);
    }

    // Coba evaluasi ekspresi kalkulus; kembalikan false jika bukan kalkulus
    static bool tryEvaluate(const std::string& input, Solver& solver, bool degreeMode,
                            SolveResult& result) {
        const std::string expression = trim(input);
        
        // Harus merupakan satu panggilan fungsi top-level, tidak boleh ada teks sebelum/setelah
        if (!isSingleTopLevelCall(expression)) return false;
        
        const std::size_t open = expression.find('(');
        if (open == std::string::npos) return false;

        std::string name = trim(expression.substr(0, open));
        toLower(name);
        if (!isCalculusFunction(name)) return false;

        result = SolveResult{};
        try {
            const std::vector<std::string> arguments = parseArguments(expression, open);
            
            if (name == "limit" || name == "lim") {
                requireArity(name, arguments, 2, 3);
                std::string funcExpr = arguments[0];
                double point = 0.0;
                std::string varName = "x";
                if (arguments.size() == 3) {
                    requireVariable(arguments, 1);
                    varName = trim(arguments[1]);
                    point = evaluateScalar(arguments[2], solver, degreeMode);
                } else {
                    // Cek apakah argumen ke-2 adalah "inf" atau nama variabel
                    std::string arg1 = trim(arguments[1]);
                    if (isLimitInfinity(arg1)) {
                        // Hitung limit ke tak hingga via substitusi t = 1/x
                        point = evaluateScalar(arg1, solver, degreeMode);
                        // Gunakan pendekatan berbeda: evaluasi di nilai besar
                        result = evaluateLimitAtInfinity(funcExpr, varName, solver);
                        return true;
                    }
                    point = evaluateScalar(arg1, solver, degreeMode);
                }
                result = LimitEngine::evaluate(funcExpr, point, solver);
            } else if (name == "derivative" || name == "deriv" || name == "diff") {
                requireArity(name, arguments, 2, 3);
                std::string funcExpr = arguments[0];
                double point = 0.0;
                if (arguments.size() == 3) {
                    requireVariable(arguments, 1);
                    point = evaluateScalar(arguments[2], solver, degreeMode);
                } else {
                    point = evaluateScalar(arguments[1], solver, degreeMode);
                }
                result = CalculusEngine::derivativeAt(funcExpr, point, solver, degreeMode);
            } else if (name == "integral" || name == "int") {
                if (arguments.size() == 4) {
                    // integral(f, x, a, b)
                    requireVariable(arguments, 1);
                    const std::string upper = trim(arguments[3]);
                    if (isInfinity(upper)) {
                        const double lower = evaluateScalar(arguments[2], solver, degreeMode);
                        result = ImproperIntegralEngine::integrateToInfinity(arguments[0], lower, solver);
                        result.steps.insert(result.steps.begin(), "Integral tak wajar ∫ dari " + 
                            arguments[2] + " sampai ∞ dari " + arguments[0]);
                    } else {
                        const double lower = evaluateScalar(arguments[2], solver, degreeMode);
                        const double upperVal = evaluateScalar(upper, solver, degreeMode);
                        result = CalculusEngine::definiteIntegral(arguments[0], lower, upperVal, solver, degreeMode);
                    }
                } else if (arguments.size() == 3) {
                    std::string arg1 = trim(arguments[1]);
                    // Cek apakah arg1 nama variabel atau batas bawah
                    bool arg1IsVar = isSingleLetter(arg1);
                    std::string arg2 = trim(arguments[2]);
                    
                    if (arg1IsVar) {
                        // integral(f, x, b) — integrasi dari 0 sampai b dengan variabel x
                        if (isInfinity(arg2)) {
                            result = ImproperIntegralEngine::integrateToInfinity(arguments[0], 0.0, solver);
                        } else {
                            const double upperVal = evaluateScalar(arg2, solver, degreeMode);
                            result = CalculusEngine::definiteIntegral(arguments[0], 0.0, upperVal, solver, degreeMode);
                        }
                    } else {
                        // integral(f, a, b)
                        if (isInfinity(arg2)) {
                            const double lower = evaluateScalar(arg1, solver, degreeMode);
                            result = ImproperIntegralEngine::integrateToInfinity(arguments[0], lower, solver);
                            result.steps.insert(result.steps.begin(), "Integral tak wajar ∫ dari " + 
                                arg1 + " sampai ∞ dari " + arguments[0]);
                        } else {
                            const double lower = evaluateScalar(arg1, solver, degreeMode);
                            const double upperVal = evaluateScalar(arg2, solver, degreeMode);
                            result = CalculusEngine::definiteIntegral(arguments[0], lower, upperVal, solver, degreeMode);
                        }
                    }
                } else if (arguments.size() == 2) {
                    std::string arg1 = trim(arguments[1]);
                    std::string func = arguments[0];
                    if (func.empty()) func = "x";
                    // integral(f, x) — tak tentu, numerik dari 0 ke 1
                    if (func.rfind("integral", 0) == 0 || func.rfind("int", 0) == 0) {
                        SolveResult innerRes;
                        if (tryEvaluate(func, solver, degreeMode, innerRes)) {
                            result = innerRes;
                            result.steps.push_back("Evaluasi multiple integral lipat berhasil diselesaikan.");
                            return true;
                        }
                    }
                    // Coba integrasi simbolik terlebih dahulu
                    auto symbolic = SymbolicIntegrator::integrate(func, isSingleLetter(arg1) ? arg1 : "x");
                    if (symbolic.success) {
                        result.success = true;
                        result.isTextResult = true;
                        result.textValue = symbolic.expression + " + C";
                        result.steps.push_back("Integral tak tentu: ∫ " + func + " d" + arg1);
                        result.steps.push_back("Dekomposisi pecahan parsial dan integrasi analitik.");
                        result.steps.push_back("Hasil antiderivatif: " + symbolic.expression + " + C");
                    } else {
                        result = CalculusEngine::definiteIntegral(func, 0.0, 1.0, solver, degreeMode);
                        result.steps.insert(result.steps.begin(), "Integral ∫ " + func + " d" + arg1 + " (rentang numerik [0, 1])");
                    }
                } else if (arguments.size() == 1) {
                    result = CalculusEngine::definiteIntegral(arguments[0], 0.0, 1.0, solver, degreeMode);
                } else {
                    throw std::runtime_error("Format integral tidak sesuai; periksa jumlah argumen.");
                }
            } else if (name == "sum" || name == "sigma") {
                std::string var = "k";
                std::string startStr, endStr;
                std::string func = arguments[0];
                if (arguments.size() == 4) {
                    var = trim(arguments[1]);
                    startStr = trim(arguments[2]);
                    endStr = trim(arguments[3]);
                } else if (arguments.size() == 3) {
                    startStr = trim(arguments[1]);
                    endStr = trim(arguments[2]);
                } else {
                    throw std::runtime_error("Format sum/sigma: sum(ekspresi, start, end) atau sum(ekspresi, var, start, end)");
                }
                const int start = evaluateIntegerScalar(startStr, solver, degreeMode);
                // Periksa apakah batas atas adalah tak hingga
                if (isInfinity(endStr)) {
                    // Deret tak hingga via InfiniteSeriesEngine
                    const auto ast = Parser::parse(func);
                    result = InfiniteSeriesEngine::sum(ast, var, start, solver);
                    result.steps.insert(result.steps.begin(), "Deret tak hingga Σ " + func + " untuk " + var + " mulai dari " + startStr);
                } else {
                    const int end = evaluateIntegerScalar(endStr, solver, degreeMode);
                    const auto ast = Parser::parse(func);
                    result.finalValue = SequenceEngine::evaluateSigma(
                        ast, var, start, end, solver, degreeMode);
                    result.steps.push_back("Sigma Σ " + func + " untuk " + var + " = " + 
                        std::to_string(start) + " sampai " + std::to_string(end));
                    result.steps.push_back("Nilai hasil = " + std::to_string(result.finalValue));
                    result.success = std::isfinite(result.finalValue);
                    if (!result.success) throw std::runtime_error("Hasil sigma di luar rentang bilangan real.");
                }
            } else if (name == "product") {
                requireArity(name, arguments, 1, 4);
                std::string var = (arguments.size() >= 2 && !arguments[1].empty()) ? trim(arguments[1]) : "k";
                const int start = (arguments.size() >= 3)
                    ? evaluateIntegerScalar(arguments[2], solver, degreeMode) : 1;
                const int end = (arguments.size() >= 4)
                    ? evaluateIntegerScalar(arguments[3], solver, degreeMode) : 5;
                const auto ast = Parser::parse(arguments[0]);
                result.finalValue = SequenceEngine::evaluateProduct(ast, var, start, end, solver, degreeMode);
                result.steps.push_back("Product Π " + arguments[0] + " dari " + 
                    std::to_string(start) + " ke " + std::to_string(end));
                result.success = true;
            } else if (name == "findroot" || name == "root_find" || name == "solve") {
                // findroot(ekspresi, batas_bawah, batas_atas) — cari akar persamaan
                requireArity(name, arguments, 3, 3);
                const double lower = evaluateScalar(arguments[1], solver, degreeMode);
                const double upper = evaluateScalar(arguments[2], solver, degreeMode);
                const auto ast = Parser::parse(arguments[0]);
                auto rootResult = RootSolverEngine::findRoot(ast, lower, upper, solver, degreeMode);
                if (!rootResult.success) throw std::runtime_error(rootResult.errorMessage);
                result.finalValue = rootResult.root;
                result.success = true;
                result.steps.push_back("Mencari akar " + arguments[0] + " = 0 pada [" + 
                    arguments[1] + ", " + arguments[2] + "]");
                result.steps.push_back("Akar ditemukan: x = " + std::to_string(rootResult.root));
            } else if (name == "ode2" || name == "ode") {
                // ode2(a, b, f_coeff, f_exp, y0, dy0) — y'' + a*y' + b*y = f_coeff*exp(f_exp*x)
                requireArity(name, arguments, 6, 6);
                double a = evaluateScalar(arguments[0], solver, degreeMode);
                double b = evaluateScalar(arguments[1], solver, degreeMode);
                double fc = evaluateScalar(arguments[2], solver, degreeMode);
                double fe = evaluateScalar(arguments[3], solver, degreeMode);
                double y0 = evaluateScalar(arguments[4], solver, degreeMode);
                double dy0 = evaluateScalar(arguments[5], solver, degreeMode);
                auto odeResult = ConstantCoefficientODEEngine::solveSecondOrderExponential(a, b, fc, fe, y0, dy0);
                if (!odeResult.success) throw std::runtime_error(odeResult.errorMessage);
                result.success = true;
                result.isTextResult = true;
                result.textValue = "y(x) = " + odeResult.expression;
                result.steps.push_back("Bentuk umum: y'' + " + std::to_string(a) + "y' + " + std::to_string(b) + "y = " + std::to_string(fc) + "*e^(" + std::to_string(fe) + "x)");
                result.steps.push_back("Kondisi batas: y(0) = " + std::to_string(y0) + ", y'(0) = " + std::to_string(dy0));
                result.steps.push_back("Solusi partikular + homogen: y(x) = " + odeResult.expression);
            }
        } catch (const std::exception& error) {
            result.success = false;
            result.errorMessage = error.what();
            result.steps.clear();
        }
        return true;
    }

private:
    // Periksa apakah seluruh string adalah satu pemanggilan fungsi (name(...)) tanpa teks sebelum/sesudah
    static bool isSingleTopLevelCall(const std::string& expr) {
        if (expr.empty()) return false;
        // Harus dimulai dengan huruf atau underscore
        if (!std::isalpha(static_cast<unsigned char>(expr[0])) && expr[0] != '_') return false;
        // Temukan pembuka kurung
        std::size_t open = std::string::npos;
        for (std::size_t i = 0; i < expr.size(); ++i) {
            if (expr[i] == '(') { open = i; break; }
            if (!std::isalnum(static_cast<unsigned char>(expr[i])) && expr[i] != '_') return false;
        }
        if (open == std::string::npos) return false;
        // Periksa kurung bersarang dan pastikan karakter terakhir adalah ')'
        int depth = 0;
        for (std::size_t i = open; i < expr.size(); ++i) {
            if (expr[i] == '(') ++depth;
            else if (expr[i] == ')') {
                --depth;
                if (depth == 0) {
                    // Pastikan ini adalah karakter terakhir (abaikan spasi)
                    for (std::size_t j = i + 1; j < expr.size(); ++j) {
                        if (!std::isspace(static_cast<unsigned char>(expr[j]))) return false;
                    }
                    return true;
                }
            }
        }
        return false;
    }

    static bool isCalculusFunction(const std::string& name) {
        return name == "limit" || name == "lim" ||
               name == "derivative" || name == "deriv" || name == "diff" ||
               name == "integral" || name == "int" ||
               name == "sum" || name == "sigma" || name == "product" ||
               name == "findroot" || name == "root_find" || name == "solve" ||
               name == "ode2" || name == "ode";
    }

    static bool isInfinity(const std::string& s) {
        std::string t = trim(s);
        toLower(t);
        return t == "inf" || t == "infinity" || t == "+inf" || t == "∞";
    }

    static bool isLimitInfinity(const std::string& s) {
        return isInfinity(s);
    }

    static bool isSingleLetter(const std::string& s) {
        std::string t = trim(s);
        return t.size() == 1 && std::isalpha(static_cast<unsigned char>(t[0]));
    }

    static void toLower(std::string& s) {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char ch) {
            return static_cast<char>(std::tolower(ch));
        });
    }

    static std::string trim(const std::string& value) {
        const auto first = std::find_if_not(value.begin(), value.end(), [](unsigned char ch) {
            return std::isspace(ch) != 0;
        });
        const auto last = std::find_if_not(value.rbegin(), value.rend(), [](unsigned char ch) {
            return std::isspace(ch) != 0;
        }).base();
        if (first >= last) return {};
        return std::string(first, last);
    }

    static std::vector<std::string> parseArguments(const std::string& expression,
                                                   std::size_t open) {
        int depth = 0;
        std::vector<std::string> arguments;
        std::size_t argumentStart = open + 1;
        for (std::size_t index = open; index < expression.size(); ++index) {
            if (expression[index] == '(') {
                ++depth;
            } else if (expression[index] == ')') {
                if (--depth < 0)
                    throw std::runtime_error("Kurung kalkulus tidak berpasangan.");
                if (depth == 0) {
                    arguments.push_back(trim(expression.substr(argumentStart, index - argumentStart)));
                    return arguments;
                }
            } else if (expression[index] == ',' && depth == 1) {
                arguments.push_back(trim(expression.substr(argumentStart, index - argumentStart)));
                argumentStart = index + 1;
            }
        }
        throw std::runtime_error("Kurung kalkulus tidak berpasangan.");
    }

    static void requireArity(const std::string& name, const std::vector<std::string>& arguments,
                             std::size_t minimum, std::size_t maximum) {
        if (arguments.size() < minimum || arguments.size() > maximum)
            throw std::runtime_error("Format " + name + " tidak sesuai; periksa jumlah argumennya.");
    }

    static void requireVariable(const std::vector<std::string>& arguments, int variableIndex) {
        if (variableIndex >= 0 && variableIndex < static_cast<int>(arguments.size())) {
            std::string var = trim(arguments[static_cast<std::size_t>(variableIndex)]);
            if (var != "x" && var != "X")
                throw std::runtime_error("Untuk saat ini variabel kalkulus yang didukung adalah x.");
        }
    }

    static double evaluateScalar(const std::string& expression, Solver& solver, bool degreeMode) {
        if (expression.empty() || expression == "?")
            throw std::runtime_error("Nilai batas atau titik evaluasi belum diisi.");
        // Jika nilai adalah "inf" kembalikan infinity
        if (isInfinity(expression)) return std::numeric_limits<double>::infinity();
        const SolveResult value = solver.evaluate(Parser::parse(expression), degreeMode);
        if (!value.success) throw std::runtime_error(value.errorMessage);
        if (!std::isfinite(value.finalValue))
            throw std::runtime_error("Nilai batas atau titik evaluasi harus berhingga.");
        return value.finalValue;
    }

    static int evaluateIntegerScalar(const std::string& expression, Solver& solver, bool degreeMode) {
        const double value = evaluateScalar(expression, solver, degreeMode);
        if (std::floor(value) != value ||
            value < static_cast<double>(std::numeric_limits<int>::lowest()) ||
            value > static_cast<double>(std::numeric_limits<int>::max()))
            throw std::runtime_error("Batas deret harus bilangan bulat dalam rentang integer.");
        return static_cast<int>(value);
    }

    // Hitung limit ke tak hingga dengan substitusi t = 1/x (atau evaluasi di nilai besar)
    static SolveResult evaluateLimitAtInfinity(const std::string& funcExpr, 
                                               const std::string& var, Solver& solver) {
        SolveResult result;
        try {
            const auto ast = Parser::parse(funcExpr);
            // Coba evaluasi di berbagai titik besar dan periksa konvergensi
            double prev = std::numeric_limits<double>::quiet_NaN();
            double candidate = 0.0;
            int stable = 0;
            for (double x = 1e4; x <= 1e14; x *= 10.0) {
                auto eval = solver.evaluate(ast, false, {{var, x}});
                if (!eval.success) throw std::runtime_error(eval.errorMessage);
                candidate = eval.finalValue;
                if (std::isfinite(prev) && 
                    std::abs(candidate - prev) <= 1e-6 * std::max(1.0, std::abs(candidate))) {
                    if (++stable >= 2) {
                        result.finalValue = candidate;
                        result.success = true;
                        result.steps.push_back("Estimasi limit ke +∞ secara numerik.");
                        result.steps.push_back("lim = " + std::to_string(candidate));
                        return result;
                    }
                } else { stable = 0; }
                prev = candidate;
            }
            throw std::runtime_error("Limit ke ∞ tidak konvergen.");
        } catch (const std::exception& e) {
            result.success = false;
            result.errorMessage = e.what();
        }
        return result;
    }
};

} // namespace Vektorix
