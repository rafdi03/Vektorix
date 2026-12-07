#pragma once

#include "parser.hpp"
#include "solver.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace Vektorix {

class LimitEngine {
public:
    static SolveResult evaluate(const std::string& expression, double x0, Solver& solver,
                                double tolerance = 1e-8) {
        SolveResult result;
        try {
            if (!std::isfinite(x0) || tolerance <= 0.0 || !std::isfinite(tolerance))
                throw std::runtime_error("Invalid limit point or tolerance.");
            const auto ast = Parser::parse(expression);
            const double scale = std::max(1.0, std::abs(x0));
            const double left = sideLimit(ast, x0, scale, -1.0, solver, tolerance);
            const double right = sideLimit(ast, x0, scale, 1.0, solver, tolerance);
            if (std::abs(left - right) > tolerance * std::max(1.0, std::max(std::abs(left), std::abs(right))))
                throw std::runtime_error("Left and right limits differ; two-sided limit does not exist.");
            result.finalValue = (left + right) * 0.5;
            result.steps.push_back("Numerical limit estimation from left and right sides.");
            result.steps.push_back("lim = " + format(result.finalValue));
            result.success = true;
        } catch (const std::exception& error) {
            result.success = false;
            result.errorMessage = error.what();
        }
        return result;
    }

private:
    static double sideLimit(const std::shared_ptr<ASTNode>& ast, double x0, double scale,
                            double direction, Solver& solver, double tolerance) {
        double previous = std::numeric_limits<double>::quiet_NaN();
        double h = scale * 1e-2;
        int stable = 0;
        double candidate = 0.0;
        for (int i = 0; i < 24; ++i, h *= 0.5) {
            const double coarse = evaluateAt(ast, x0 + direction * h, solver);
            const double fine = evaluateAt(ast, x0 + direction * h * 0.5, solver);
            candidate = fine + (fine - coarse) / 3.0;
            if (!std::isfinite(candidate)) throw std::runtime_error("Limit estimate is infinite.");
            if (std::isfinite(previous) &&
                std::abs(candidate - previous) <= tolerance * std::max(1.0, std::abs(candidate))) {
                if (++stable >= 2) return candidate;
            } else {
                stable = 0;
            }
            previous = candidate;
        }
        if (stable == 0) throw std::runtime_error("Limit did not converge within requested tolerance.");
        return candidate;
    }

    static double evaluateAt(const std::shared_ptr<ASTNode>& ast, double x, Solver& solver) {
        const SolveResult value = solver.evaluate(ast, false, {{"x", x}});
        if (!value.success) throw std::runtime_error(value.errorMessage);
        return value.finalValue;
    }

    static std::string format(double value) {
        std::ostringstream stream;
        stream << std::setprecision(12) << value;
        return stream.str();
    }
};

class InfiniteSeriesEngine {
public:
    static SolveResult sum(const std::shared_ptr<ASTNode>& expression, const std::string& variable,
                           int start, Solver& solver, double tolerance = 1e-10,
                           int maxTerms = 1000000) {
        SolveResult result;
        try {
            if (!expression || variable.empty() || maxTerms <= 0 || tolerance <= 0.0)
                throw std::runtime_error("Invalid infinite series parameters.");
            double total = 0.0;
            double compensation = 0.0;
            int smallTermCount = 0;
            for (int index = 0; index < maxTerms; ++index) {
                if (start > std::numeric_limits<int>::max() - index)
                    throw std::runtime_error("Series index exceeds integer limit.");
                const double termIndex = static_cast<double>(start + index);
                const SolveResult term = solver.evaluate(expression, false, {{variable, termIndex}});
                if (!term.success) throw std::runtime_error(term.errorMessage);
                const double adjusted = term.finalValue - compensation;
                const double next = total + adjusted;
                compensation = (next - total) - adjusted;
                total = next;
                if (!std::isfinite(total)) throw std::runtime_error("Series sum out of range.");

                if (index >= 3 && std::abs(term.finalValue) <= tolerance * std::max(1.0, std::abs(total))) {
                    if (++smallTermCount >= 4) {
                        result.finalValue = total;
                        result.steps.push_back("Series sum computed up to term " +
                                               std::to_string(start + index) + ".");
                        result.steps.push_back("Result ≈ " + format(total));
                        result.success = true;
                        return result;
                    }
                } else {
                    smallTermCount = 0;
                }
            }
            throw std::runtime_error("Series did not converge within maximum term limit.");
        } catch (const std::exception& error) {
            result.success = false;
            result.errorMessage = error.what();
            return result;
        }
    }

private:
    static std::string format(double value) {
        std::ostringstream stream;
        stream << std::setprecision(12) << value;
        return stream.str();
    }
};

class ImproperIntegralEngine {
public:
    static SolveResult integrateToInfinity(const std::string& expression, double lower,
                                           Solver& solver, double tolerance = 1e-8) {
        SolveResult result;
        try {
            if (!std::isfinite(lower) || !std::isfinite(tolerance) || tolerance <= 0.0)
                throw std::runtime_error("Invalid integral bounds or tolerance.");
            const auto ast = Parser::parse(expression);
            double total = 0.0;
            double left = lower;
            double width = std::max(1.0, std::abs(lower) * 0.25);
            double previousTail = std::numeric_limits<double>::infinity();
            int smallTails = 0;
            for (int interval = 0; interval < 32; ++interval) {
                const double right = left + width;
                const double coarse = simpson(ast, left, right, 128, solver);
                const double fine = simpson(ast, left, right, 256, solver);
                const double tail = fine + (fine - coarse) / 15.0;
                if (!std::isfinite(tail) || !std::isfinite(total + tail))
                    throw std::runtime_error("Improper integral did not produce a finite value.");
                total += tail;
                if (interval > 0 && std::abs(tail) <= tolerance * std::max(1.0, std::abs(total)) &&
                    std::abs(tail) <= previousTail) {
                    if (++smallTails >= 3) {
                        result.finalValue = total;
                        result.steps.push_back("Improper integral computed with adaptive Simpson per interval.");
                        result.steps.push_back("Approximate integral value = " + format(total));
                        result.success = true;
                        return result;
                    }
                } else {
                    smallTails = 0;
                }
                previousTail = std::abs(tail);
                left = right;
                width *= 2.0;
            }
            throw std::runtime_error("Integral tail did not decay sufficiently to confirm convergence.");
        } catch (const std::exception& error) {
            result.success = false;
            result.errorMessage = error.what();
            return result;
        }
    }

private:
    static double simpson(const std::shared_ptr<ASTNode>& ast, double lower, double upper,
                          int partitions, Solver& solver) {
        const double step = (upper - lower) / partitions;
        double sum = value(ast, lower, solver) + value(ast, upper, solver);
        for (int i = 1; i < partitions; ++i) {
            sum += (i % 2 == 0 ? 2.0 : 4.0) * value(ast, lower + i * step, solver);
        }
        return sum * step / 3.0;
    }

    static double value(const std::shared_ptr<ASTNode>& ast, double x, Solver& solver) {
        const SolveResult evaluated = solver.evaluate(ast, false, {{"x", x}});
        if (!evaluated.success) throw std::runtime_error(evaluated.errorMessage);
        return evaluated.finalValue;
    }

    static std::string format(double value) {
        std::ostringstream stream;
        stream << std::setprecision(12) << value;
        return stream.str();
    }
};

struct AntiderivativeResult {
    bool success = false;
    std::string expression;
    std::string errorMessage;
};

class SymbolicIntegrator {
public:
    static AntiderivativeResult integrate(const std::string& expression,
                                          const std::string& variable = "x") {
        AntiderivativeResult result;
        try {
            if (variable.empty()) throw std::runtime_error("Integration variable name is empty.");
            const auto ast = Parser::parse(expression);
            result.expression = print(integrateNode(ast, variable));
            result.success = true;
        } catch (const std::exception& error) {
            result.errorMessage = error.what();
        }
        return result;
    }

private:
    static std::shared_ptr<ASTNode> number(double value) {
        return ASTNode::makeNumber(value);
    }

    static std::shared_ptr<ASTNode> binary(const std::string& op,
                                           const std::shared_ptr<ASTNode>& left,
                                           const std::shared_ptr<ASTNode>& right) {
        return ASTNode::makeBinary(op, left, right);
    }

    static std::shared_ptr<ASTNode> variable(const std::string& name) {
        return ASTNode::makeVar(name);
    }

    static std::shared_ptr<ASTNode> unwrapParen(const std::shared_ptr<ASTNode>& n) {
        if (!n) return nullptr;
        if (n->type == NodeType::PARENTHESES) return unwrapParen(n->left);
        return n;
    }

    static bool dependsOn(const std::shared_ptr<ASTNode>& node, const std::string& variableName) {
        if (!node) return false;
        auto n = unwrapParen(node);
        if (n->type == NodeType::VARIABLE) return n->text == variableName;
        if (n->type == NodeType::BINARY_OP)
            return dependsOn(n->left, variableName) || dependsOn(n->right, variableName);
        if (n->type == NodeType::UNARY_FUNC) return dependsOn(n->left, variableName);
        if (n->type == NodeType::NTH_ROOT)
            return dependsOn(n->left, variableName) || dependsOn(n->right, variableName);
        if (n->type == NodeType::PLACEHOLDER) return true;
        return false;
    }

    static bool linearForm(const std::shared_ptr<ASTNode>& node, const std::string& variableName,
                           double& coefficient, double& offset) {
        if (!node) return false;
        auto n = unwrapParen(node);
        if (n->type == NodeType::NUMBER) {
            coefficient = 0.0;
            offset = n->value;
            return true;
        }
        if (n->type == NodeType::VARIABLE) {
            if (n->text == variableName) {
                coefficient = 1.0;
                offset = 0.0;
                return true;
            }
            return false;
        }
        if (n->type != NodeType::BINARY_OP) return false;

        double leftCoefficient = 0.0, leftOffset = 0.0;
        double rightCoefficient = 0.0, rightOffset = 0.0;
        const bool leftLinear = linearForm(n->left, variableName, leftCoefficient, leftOffset);
        const bool rightLinear = linearForm(n->right, variableName, rightCoefficient, rightOffset);
        if (!leftLinear || !rightLinear) return false;
        if (n->text == "+") {
            coefficient = leftCoefficient + rightCoefficient;
            offset = leftOffset + rightOffset;
        } else if (n->text == "-") {
            coefficient = leftCoefficient - rightCoefficient;
            offset = leftOffset - rightOffset;
        } else if (n->text == "*" &&
                   (leftCoefficient == 0.0 || rightCoefficient == 0.0)) {
            coefficient = leftCoefficient * rightOffset + rightCoefficient * leftOffset;
            offset = leftOffset * rightOffset;
        } else if (n->text == "/" && rightCoefficient == 0.0 && rightOffset != 0.0) {
            coefficient = leftCoefficient / rightOffset;
            offset = leftOffset / rightOffset;
        } else {
            return false;
        }
        return std::isfinite(coefficient) && std::isfinite(offset);
    }

    static std::shared_ptr<ASTNode> integrateNode(const std::shared_ptr<ASTNode>& nodeRaw,
                                                  const std::string& variableName) {
        auto node = unwrapParen(nodeRaw);
        if (!node) return nullptr;
        if (node->type == NodeType::NUMBER) {
            return binary("*", number(node->value), variable(variableName));
        }
        if (node->type == NodeType::VARIABLE) {
            if (node->text != variableName)
                return binary("*", variable(node->text), variable(variableName));
            return binary("/", binary("^", variable(variableName), number(2.0)), number(2.0));
        }
        if (node->type == NodeType::BINARY_OP) {
            if (node->text == "+" || node->text == "-")
                return binary(node->text, integrateNode(node->left, variableName),
                              integrateNode(node->right, variableName));
            const bool leftDepends = dependsOn(node->left, variableName);
            const bool rightDepends = dependsOn(node->right, variableName);
            if (node->text == "*" && leftDepends != rightDepends) {
                const auto& constant = leftDepends ? node->right : node->left;
                const auto& dependent = leftDepends ? node->left : node->right;
                return binary("*", constant, integrateNode(dependent, variableName));
            }
            if (node->text == "*" && !leftDepends && !rightDepends)
                return binary("*", node, variable(variableName));
            if (node->text == "/" && !rightDepends)
                return binary("/", integrateNode(node->left, variableName), node->right);
            if (node->text == "/") {
                const auto rational = integrateQuadraticOverCubic(
                    unwrapParen(node->left), unwrapParen(node->right), variableName);
                if (rational) return rational;
            }
            if (node->text == "/" && !leftDepends && unwrapParen(node->right)->type == NodeType::VARIABLE &&
                unwrapParen(node->right)->text == variableName) {
                return binary("*", node->left,
                    ASTNode::makeFunc("ln", ASTNode::makeFunc("abs", variable(variableName))));
            }
            auto l = unwrapParen(node->left);
            auto r = unwrapParen(node->right);
            if (node->text == "^" && l->type == NodeType::VARIABLE &&
                l->text == variableName && r->type == NodeType::NUMBER) {
                const double exponent = r->value;
                if (exponent == -1.0)
                    return ASTNode::makeFunc("ln", ASTNode::makeFunc("abs", variable(variableName)));
                const double newExponent = exponent + 1.0;
                if (newExponent == 0.0)
                    throw std::runtime_error("Integrand power cannot be integrated elementarily.");
                return binary("/", binary("^", variable(variableName), number(newExponent)),
                              number(newExponent));
            }
            throw std::runtime_error("Product, quotient, or power form not yet supported by symbolic integrator.");
        }
        if (node->type == NodeType::UNARY_FUNC) {
            double coefficient = 0.0, offset = 0.0;
            if (!linearForm(node->left, variableName, coefficient, offset))
                throw std::runtime_error("Function argument must be linear with respect to integration variable.");
            if (coefficient == 0.0)
                return binary("*", node, variable(variableName));
            if (node->text == "exp")
                return binary("/", node, number(coefficient));
            if (node->text == "sin")
                return binary("*", number(-1.0 / coefficient),
                              ASTNode::makeFunc("cos", node->left));
            if (node->text == "cos")
                return binary("*", number(1.0 / coefficient),
                              ASTNode::makeFunc("sin", node->left));
            if (node->text == "ln" && unwrapParen(node->left)->type == NodeType::VARIABLE &&
                unwrapParen(node->left)->text == variableName) {
                return binary("-", binary("*", variable(variableName),
                    ASTNode::makeFunc("ln", ASTNode::makeFunc("abs", variable(variableName)))),
                    variable(variableName));
            }
            throw std::runtime_error("This function is not yet supported by symbolic integrator.");
        }
        throw std::runtime_error("Expression type not supported by symbolic integrator.");
    }

    static bool polynomial(const std::shared_ptr<ASTNode>& nodeRaw, const std::string& variableName,
                           double& constant, double& linear, double& quadratic) {
        auto node = unwrapParen(nodeRaw);
        if (!node) return false;
        constant = linear = quadratic = 0.0;
        if (node->type == NodeType::NUMBER) {
            constant = node->value;
            return true;
        }
        if (node->type == NodeType::VARIABLE && node->text == variableName) {
            linear = 1.0;
            return true;
        }
        auto pl = unwrapParen(node->left);
        auto pr = unwrapParen(node->right);
        if (node->type == NodeType::BINARY_OP && node->text == "^" &&
            pl && pl->type == NodeType::VARIABLE && pl->text == variableName &&
            pr && pr->type == NodeType::NUMBER && pr->value == 2.0) {
            quadratic = 1.0;
            return true;
        }
        if (node->type != NodeType::BINARY_OP) return false;
        double lc = 0.0, ll = 0.0, lq = 0.0;
        double rc = 0.0, rl = 0.0, rq = 0.0;
        if (!polynomial(node->left, variableName, lc, ll, lq) ||
            !polynomial(node->right, variableName, rc, rl, rq)) return false;
        if (node->text == "+" || node->text == "-") {
            const double sign = node->text == "+" ? 1.0 : -1.0;
            constant = lc + sign * rc;
            linear = ll + sign * rl;
            quadratic = lq + sign * rq;
            return true;
        }
        if (node->text == "*" &&
            (ll == 0.0 && lq == 0.0 || rl == 0.0 && rq == 0.0)) {
            const double factor = ll == 0.0 && lq == 0.0 ? lc : rc;
            const double otherC = ll == 0.0 && lq == 0.0 ? rc : lc;
            const double otherL = ll == 0.0 && lq == 0.0 ? rl : ll;
            const double otherQ = ll == 0.0 && lq == 0.0 ? rq : lq;
            constant = factor * otherC;
            linear = factor * otherL;
            quadratic = factor * otherQ;
            return true;
        }
        return false;
    }

    static bool quadraticParameter(const std::shared_ptr<ASTNode>& nodeRaw,
                                   const std::string& variableName, double& parameter) {
        auto node = unwrapParen(nodeRaw);
        if (!node || node->type != NodeType::BINARY_OP ||
            (node->text != "+" && node->text != "-")) return false;
        auto l = unwrapParen(node->left);
        auto r = unwrapParen(node->right);
        if (!l || l->type != NodeType::BINARY_OP || l->text != "^") return false;
        auto ll = unwrapParen(l->left);
        auto lr = unwrapParen(l->right);
        if (!ll || ll->type != NodeType::VARIABLE || ll->text != variableName) return false;
        if (!lr || lr->type != NodeType::NUMBER || lr->value != 2.0) return false;
        if (!r || r->type != NodeType::NUMBER) return false;
        parameter = r->value * (node->text == "+" ? 1.0 : -1.0);
        return true;
    }

    static bool powerOfVariable(const std::shared_ptr<ASTNode>& nodeRaw,
                                const std::string& variableName, double exponent) {
        auto node = unwrapParen(nodeRaw);
        if (!node || node->type != NodeType::BINARY_OP || node->text != "^") return false;
        auto l = unwrapParen(node->left);
        auto r = unwrapParen(node->right);
        return l && l->type == NodeType::VARIABLE && l->text == variableName &&
               r && r->type == NodeType::NUMBER && r->value == exponent;
    }

    static bool variableCoefficient(const std::shared_ptr<ASTNode>& nodeRaw,
                                    const std::string& variableName, double& coefficient) {
        auto node = unwrapParen(nodeRaw);
        if (!node) return false;
        if (node->type == NodeType::VARIABLE && node->text == variableName) {
            coefficient = 1.0;
            return true;
        }
        if (node->type != NodeType::BINARY_OP || node->text != "*") return false;
        auto l = unwrapParen(node->left);
        auto r = unwrapParen(node->right);
        if (l && l->type == NodeType::NUMBER && r && r->type == NodeType::VARIABLE &&
            r->text == variableName) {
            coefficient = l->value;
            return true;
        }
        if (r && r->type == NodeType::NUMBER && l && l->type == NodeType::VARIABLE &&
            l->text == variableName) {
            coefficient = r->value;
            return true;
        }
        return false;
    }

    static std::shared_ptr<ASTNode> integrateQuadraticOverCubic(
        const std::shared_ptr<ASTNode>& numerator, const std::shared_ptr<ASTNode>& denominator,
        const std::string& variableName) {
        double parameter = 0.0;
        bool supportedDenominator = false;
        if (denominator->type == NodeType::BINARY_OP && denominator->text == "*") {
            const std::shared_ptr<ASTNode>* quadratic = nullptr;
            if (denominator->left->type == NodeType::VARIABLE &&
                denominator->left->text == variableName) quadratic = &denominator->right;
            else if (denominator->right->type == NodeType::VARIABLE &&
                     denominator->right->text == variableName) quadratic = &denominator->left;
            supportedDenominator = quadratic &&
                quadraticParameter(*quadratic, variableName, parameter);
        } else if (denominator->type == NodeType::BINARY_OP &&
                   (denominator->text == "+" || denominator->text == "-") &&
                   powerOfVariable(denominator->left, variableName, 3.0)) {
            double coefficient = 0.0;
            if (variableCoefficient(denominator->right, variableName, coefficient)) {
                parameter = coefficient * (denominator->text == "+" ? 1.0 : -1.0);
                supportedDenominator = true;
            }
        }
        if (!supportedDenominator || parameter == 0.0) return nullptr;
        double constant = 0.0, linear = 0.0, quadraticCoefficient = 0.0;
        if (!polynomial(numerator, variableName, constant, linear, quadraticCoefficient))
            return nullptr;

        const double firstCoefficient = constant / parameter;
        const double secondCoefficient = quadraticCoefficient - firstCoefficient;
        const double root = std::sqrt(std::abs(parameter));
        auto x = variable(variableName);
        auto logAbs = [](const std::shared_ptr<ASTNode>& value) {
            return ASTNode::makeFunc("ln", ASTNode::makeFunc("abs", value));
        };
        auto quadraticExpression = binary(parameter > 0.0 ? "+" : "-",
                                           binary("^", x, number(2.0)), number(std::abs(parameter)));
        std::shared_ptr<ASTNode> integral;
        if (firstCoefficient != 0.0)
            integral = binary("*", number(firstCoefficient), logAbs(x));
        if (secondCoefficient != 0.0) {
            auto logarithmTerm = binary("*", number(secondCoefficient * 0.5),
                                        logAbs(quadraticExpression));
            integral = integral ? binary("+", integral, logarithmTerm) : logarithmTerm;
        }
        if (linear != 0.0) {
            std::shared_ptr<ASTNode> linearTerm;
            if (parameter > 0.0) {
                linearTerm = binary("*", number(linear / root),
                    ASTNode::makeFunc("atan", binary("/", x, number(root))));
            } else {
                auto ratio = binary("/", binary("-", x, number(root)),
                                    binary("+", x, number(root)));
                linearTerm = binary("*", number(linear / (2.0 * root)), logAbs(ratio));
            }
            integral = integral ? binary("+", integral, linearTerm) : linearTerm;
        }
        return integral ? integral : number(0.0);
    }

    static int precedence(const std::string& op) {
        if (op == "+" || op == "-") return 1;
        if (op == "*" || op == "/") return 2;
        if (op == "^") return 3;
        return 4;
    }

    static std::string print(const std::shared_ptr<ASTNode>& node, int parentPrecedence = 0,
                             bool rightChild = false, const std::string& parentOperator = {}) {
        if (node->type == NodeType::NUMBER) {
            std::ostringstream stream;
            stream << std::setprecision(12) << node->value;
            return stream.str();
        }
        if (node->type == NodeType::VARIABLE) return node->text;
        if (node->type == NodeType::UNARY_FUNC)
            return node->text + "(" + print(node->left) + ")";

        const int currentPrecedence = precedence(node->text);
        std::string value = print(node->left, currentPrecedence, false, node->text) +
            node->text + print(node->right, currentPrecedence, true, node->text);
        const bool needsParentheses = currentPrecedence < parentPrecedence ||
            (rightChild && currentPrecedence == parentPrecedence &&
             (parentOperator == "-" || parentOperator == "/" || parentOperator == "^"));
        return needsParentheses ? "(" + value + ")" : value;
    }
};

struct ODESolution {
    bool success = false;
    std::string expression;
    std::string errorMessage;
};

class ConstantCoefficientODEEngine {
public:
    static ODESolution solveSecondOrderExponential(double firstCoefficient, double secondCoefficient,
                                                    double forcingCoefficient, double forcingExponent,
                                                    double initialY, double initialDerivative) {
        ODESolution result;
        const double values[] = {firstCoefficient, secondCoefficient, forcingCoefficient,
                                 forcingExponent, initialY, initialDerivative};
        for (double value : values) {
            if (!std::isfinite(value)) {
                result.errorMessage = "ODE coefficients and initial conditions must be finite.";
                return result;
            }
        }

        const double denominator = forcingExponent * forcingExponent +
                                   firstCoefficient * forcingExponent + secondCoefficient;
        const double scale = std::max(1.0, std::abs(secondCoefficient) +
                                           std::abs(firstCoefficient * forcingExponent) +
                                           forcingExponent * forcingExponent);
        double particularCoefficient = 0.0;
        bool firstOrderResonance = false;
        bool secondOrderResonance = false;
        if (std::abs(denominator) > 1e-12 * scale) {
            particularCoefficient = forcingCoefficient / denominator;
        } else {
            const double derivative = 2.0 * forcingExponent + firstCoefficient;
            if (std::abs(derivative) > 1e-12 * scale) {
                particularCoefficient = forcingCoefficient / derivative;
                firstOrderResonance = true;
            } else {
                particularCoefficient = forcingCoefficient * 0.5;
                secondOrderResonance = true;
            }
        }

        const double discriminant = firstCoefficient * firstCoefficient - 4.0 * secondCoefficient;
        const double discriminantScale = std::max(1.0, firstCoefficient * firstCoefficient +
                                                       4.0 * std::abs(secondCoefficient));
        const double yParticularAtZero = secondOrderResonance ? 0.0 :
                                         (firstOrderResonance ? 0.0 : particularCoefficient);
        const double derivativeParticularAtZero = secondOrderResonance ? 0.0 :
            (firstOrderResonance ? particularCoefficient : particularCoefficient * forcingExponent);
        const double y0 = initialY - yParticularAtZero;
        const double dy0 = initialDerivative - derivativeParticularAtZero;
        std::vector<std::string> terms;

        if (discriminant > 1e-12 * discriminantScale) {
            const double root1 = (-firstCoefficient + std::sqrt(discriminant)) * 0.5;
            const double root2 = (-firstCoefficient - std::sqrt(discriminant)) * 0.5;
            const double c1 = (dy0 - root2 * y0) / (root1 - root2);
            const double c2 = y0 - c1;
            appendTerm(terms, c1, "exp(" + format(root1) + "*x)");
            appendTerm(terms, c2, "exp(" + format(root2) + "*x)");
        } else if (discriminant < -1e-12 * discriminantScale) {
            const double alpha = -firstCoefficient * 0.5;
            const double beta = std::sqrt(-discriminant) * 0.5;
            const double c1 = y0;
            const double c2 = (dy0 - alpha * c1) / beta;
            appendTerm(terms, 1.0, "exp(" + format(alpha) + "*x)*(" +
                       format(c1) + "*cos(" + format(beta) + "*x)+" +
                       format(c2) + "*sin(" + format(beta) + "*x))");
        } else {
            const double root = -firstCoefficient * 0.5;
            const double c1 = y0;
            const double c2 = dy0 - root * c1;
            appendTerm(terms, 1.0, "(" + format(c1) + "+" + format(c2) +
                       "*x)*exp(" + format(root) + "*x)");
        }

        if (firstOrderResonance) {
            appendTerm(terms, particularCoefficient,
                       "x*exp(" + format(forcingExponent) + "*x)");
        } else if (secondOrderResonance) {
            appendTerm(terms, particularCoefficient,
                       "x^2*exp(" + format(forcingExponent) + "*x)");
        } else {
            appendTerm(terms, particularCoefficient,
                       "exp(" + format(forcingExponent) + "*x)");
        }
        result.expression = joinTerms(terms);
        if (result.expression.empty()) result.expression = "0";
        result.success = true;
        return result;
    }

private:
    static std::string format(double value) {
        std::ostringstream stream;
        stream << std::setprecision(12) << value;
        return stream.str();
    }

    static void appendTerm(std::vector<std::string>& terms, double coefficient,
                           const std::string& body) {
        if (std::abs(coefficient) < 1e-14) return;
        const bool negative = coefficient < 0.0;
        const double magnitude = std::abs(coefficient);
        std::string term = magnitude == 1.0 ? body : format(magnitude) + "*" + body;
        if (terms.empty()) terms.push_back(negative ? "-" + term : term);
        else terms.push_back(negative ? "-" + term : "+" + term);
    }

    static std::string joinTerms(const std::vector<std::string>& terms) {
        std::string expression;
        for (const std::string& term : terms) expression += term;
        return expression;
    }
};

} // namespace Vektorix
