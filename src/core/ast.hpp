#pragma once
#include <string>
#include <vector>
#include <memory>
#include <cmath>

namespace Vektorix {

enum class NodeType {
    NUMBER,
    VARIABLE,
    BINARY_OP,
    UNARY_FUNC,
    NTH_ROOT,
    PLACEHOLDER,
    PARENTHESES
};

struct ASTNode {
    NodeType type;
    double value = 0.0;
    std::string text; // Nama operator (+, -, *, /, ^) atau fungsi (sin, cos, sqrt)
    std::shared_ptr<ASTNode> left = nullptr;
    std::shared_ptr<ASTNode> right = nullptr;

    static std::shared_ptr<ASTNode> makeNumber(double val) {
        auto node = std::make_shared<ASTNode>();
        node->type = NodeType::NUMBER;
        node->value = val;
        return node;
    }

    static std::shared_ptr<ASTNode> makeVar(const std::string& name) {
        auto node = std::make_shared<ASTNode>();
        node->type = NodeType::VARIABLE;
        node->text = name;
        return node;
    }

    static std::shared_ptr<ASTNode> makeBinary(const std::string& op, std::shared_ptr<ASTNode> l, std::shared_ptr<ASTNode> r) {
        auto node = std::make_shared<ASTNode>();
        node->type = NodeType::BINARY_OP;
        node->text = op;
        node->left = l;
        node->right = r;
        return node;
    }

    static std::shared_ptr<ASTNode> makeParentheses(std::shared_ptr<ASTNode> inner) {
        auto node = std::make_shared<ASTNode>();
        node->type = NodeType::PARENTHESES;
        node->left = inner;
        return node;
    }

    static std::shared_ptr<ASTNode> makeFunc(const std::string& fn, std::shared_ptr<ASTNode> arg) {
        auto node = std::make_shared<ASTNode>();
        node->type = NodeType::UNARY_FUNC;
        node->text = fn;
        node->left = arg;
        return node;
    }

    static std::shared_ptr<ASTNode> makeNthRoot(std::shared_ptr<ASTNode> degree,
                                                std::shared_ptr<ASTNode> radicand) {
        auto node = std::make_shared<ASTNode>();
        node->type = NodeType::NTH_ROOT;
        node->left = degree;
        node->right = radicand;
        return node;
    }

    static std::shared_ptr<ASTNode> makePlaceholder(const std::string& hint) {
        auto node = std::make_shared<ASTNode>();
        node->type = NodeType::PLACEHOLDER;
        node->text = hint;
        return node;
    }
};

struct SolveResult {
    double finalValue = 0.0;
    std::string textValue; // Untuk hasil berupa teks (bilangan kompleks, formula simbolik, ODE)
    bool isTextResult = false;
    bool success = true;
    std::string errorMessage;
    std::vector<std::string> steps; // Catatan langkah demi langkah (cara menjawab)
};

} // namespace Vektorix