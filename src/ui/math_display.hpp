#pragma once
#include <imgui.h>
#include <string>
#include <memory>
#include <vector>
#include <algorithm>
#include <cstring>
#include <limits>
#include "../core/ast.hpp"

namespace Vektorix {

struct MathSlotRect {
    int slotIndex = 0;
    ImVec2 minPos;
    ImVec2 maxPos;
    int stringPos = -1; // Index karakter '?' di input string buffer
};

class MathPrintRenderer {
    static float textWidth(const std::string& text, float fontSize) {
        ImFont* font = ImGui::GetFont();
        if (!font || text.empty()) return 0.0f;
        return font->CalcTextSizeA(fontSize, std::numeric_limits<float>::max(),
                                   0.0f, text.c_str()).x;
    }

    static bool hasFractionInMulChain(const std::shared_ptr<ASTNode>& node) {
        if (!node) return false;
        if (node->type == NodeType::BINARY_OP) {
            if (node->text == "/") return true;
            if (node->text == "*")
                return hasFractionInMulChain(node->left) || hasFractionInMulChain(node->right);
        }
        return false;
    }

    static std::shared_ptr<ASTNode> normalizeDisplayNode(const std::shared_ptr<ASTNode>& node) {
        if (!node) return nullptr;
        auto copy = std::make_shared<ASTNode>(*node);
        copy->left = normalizeDisplayNode(node->left);
        copy->right = normalizeDisplayNode(node->right);
        if (copy->type == NodeType::BINARY_OP && copy->text == "/" &&
            copy->left && copy->left->type == NodeType::BINARY_OP && copy->left->text == "*" &&
            hasFractionInMulChain(copy->left->left)) {
            return ASTNode::makeBinary("*", copy->left->left,
                                       ASTNode::makeBinary("/", copy->left->right, copy->right));
        }
        return copy;
    }

    static void drawScaledParen(ImDrawList* dl, bool isLeft, float x, float topY,
                                float height, float width, float fontSize, ImU32 col) {
        if (height <= fontSize * 1.55f) {
            dl->AddText(nullptr, fontSize, ImVec2(x, topY + (height - fontSize) * 0.5f),
                        col, isLeft ? "(" : ")");
            return;
        }
        const float y0 = topY + 2.0f;
        const float y1 = topY + height - 2.0f;
        const float h = std::max(1.0f, y1 - y0);
        const float thick = std::clamp(fontSize * 0.08f, 1.4f, 2.4f);
        if (isLeft) {
            dl->AddBezierCubic(
                ImVec2(x + width * 0.85f, y0),
                ImVec2(x + width * 0.15f, y0 + h * 0.25f),
                ImVec2(x + width * 0.15f, y0 + h * 0.75f),
                ImVec2(x + width * 0.85f, y1), col, thick);
        } else {
            dl->AddBezierCubic(
                ImVec2(x + width * 0.15f, y0),
                ImVec2(x + width * 0.85f, y0 + h * 0.25f),
                ImVec2(x + width * 0.85f, y0 + h * 0.75f),
                ImVec2(x + width * 0.15f, y1), col, thick);
        }
    }

    static ImVec2 measureNodeRaw(const std::shared_ptr<ASTNode>& node, float fontSize) {
        if (!node) return ImVec2(10, fontSize);

        if (node->type == NodeType::PLACEHOLDER) {
            float minW = std::max(22.0f, fontSize * 1.35f);
            float textW = textWidth(node->text, fontSize * 0.90f);
            return ImVec2(std::max(minW, textW + 8.0f), fontSize * 1.35f);
        }

        if (node->type == NodeType::NUMBER) {
            std::string mantissa, exponent;
            if (scientificParts(node->value, mantissa, exponent)) {
                const float mantissaWidth = textWidth(mantissa, fontSize);
                const float exponentFont = fontSize * 0.65f;
                const float exponentWidth = textWidth(exponent, exponentFont);
                return ImVec2(mantissaWidth + textWidth("×10", fontSize) + exponentWidth + 4.0f,
                              fontSize * 1.25f + exponentFont * 0.45f);
            }
            char buf[64];
            snprintf(buf, sizeof(buf), "%.10g", node->value);
            return ImVec2(textWidth(buf, fontSize), fontSize * 1.25f);
        }
        if (node->type == NodeType::VARIABLE) {
            std::string label = (node->text == "pi") ? "π" : node->text;
            return ImVec2(textWidth(label, fontSize), fontSize * 1.25f);
        }
        if (node->type == NodeType::PARENTHESES) {
            ImVec2 inner = measureNodeRaw(node->left, fontSize);
            float parenW = std::max(textWidth("(", fontSize), fontSize * 0.42f);
            return ImVec2(inner.x + parenW * 2.0f, inner.y);
        }
        if (node->type == NodeType::UNARY_FUNC) {
            ImVec2 inner = measureNodeRaw(node->left, fontSize);
            if (node->text == "sqrt") {
                return ImVec2(inner.x + fontSize * 0.95f, inner.y + 6.0f);
            }
            float parenW = std::max(textWidth("(", fontSize), fontSize * 0.42f);
            float fnWidth = textWidth(node->text, fontSize) + parenW * 2.0f;
            return ImVec2(fnWidth + inner.x, inner.y);
        }
        if (node->type == NodeType::NTH_ROOT) {
            ImVec2 degree = measureNodeRaw(node->left, fontSize * 0.60f);
            ImVec2 radicand = measureNodeRaw(node->right, fontSize);
            return ImVec2(degree.x + fontSize * 0.80f + radicand.x + 8.0f,
                          std::max(degree.y + radicand.y + 6.0f, radicand.y + 10.0f));
        }

        if (node->type == NodeType::BINARY_OP) {
            ImVec2 lSize = measureNodeRaw(node->left, fontSize);
            ImVec2 rSize = measureNodeRaw(node->right, fontSize);

            if (node->text == "-" && node->left &&
                node->left->type == NodeType::NUMBER && node->left->value == 0.0) {
                return ImVec2(textWidth("−", fontSize) + rSize.x,
                              std::max(fontSize * 1.25f, rSize.y));
            }

            if (node->text == "/") {
                float w = std::max(lSize.x, rSize.x) + 14.0f;
                float h = lSize.y + rSize.y + 8.0f;
                return ImVec2(w, h);
            }

            if (node->text == "^") {
                ImVec2 expSize = measureNodeRaw(node->right, fontSize * 0.72f);
                if (node->left->type == NodeType::UNARY_FUNC &&
                    (node->left->text == "sin" || node->left->text == "cos" ||
                     node->left->text == "tan")) {
                    const ImVec2 argumentSize = measureNodeRaw(node->left->left, fontSize);
                    const float functionWidth = textWidth(node->left->text, fontSize);
                    const float parenWidth = textWidth("(", fontSize);
                    return ImVec2(functionWidth + expSize.x + argumentSize.x +
                                      parenWidth * 2.0f + 4.0f,
                                  std::max(argumentSize.y + expSize.y * 0.45f,
                                           fontSize * 1.25f));
                }
                return ImVec2(lSize.x + expSize.x + 3.0f, lSize.y + expSize.y * 0.45f);
            }
            const std::string opText = node->text == "*" ? "×" : node->text;
            float opW = textWidth(opText, fontSize) + 6.0f;
            return ImVec2(lSize.x + opW + rSize.x, std::max(lSize.y, rSize.y));
        }
        return ImVec2(10, fontSize);
    }

    static void drawNodeRaw(ImDrawList* dl, const std::shared_ptr<ASTNode>& node, ImVec2 pos,
                            float fontSize, ImU32 color,
                            int& slotCounter, int activeSlotIndex = -1,
                            std::vector<MathSlotRect>* outSlots = nullptr) {
        if (!node) return;

        if (node->type == NodeType::PLACEHOLDER) {
            const int thisSlot = slotCounter++;
            const ImVec2 size = measureNodeRaw(node, fontSize);
            const ImVec2 maxP(pos.x + size.x, pos.y + size.y);

            if (outSlots) {
                outSlots->push_back({thisSlot, pos, maxP, -1});
            }

            bool isActive = (thisSlot == activeSlotIndex);
            
            ImU32 bgCol = isActive ? IM_COL32(35, 75, 105, 230) : IM_COL32(45, 52, 60, 200);
            ImU32 borderCol = isActive ? IM_COL32(70, 185, 255, 255) : IM_COL32(110, 125, 140, 255);
            float borderThick = isActive ? 2.0f : 1.2f;

            dl->AddRectFilled(pos, maxP, bgCol, 4.0f);
            dl->AddRect(pos, maxP, borderCol, 4.0f, 0, borderThick);

            if (!node->text.empty()) {
                dl->AddText(nullptr, fontSize * 0.90f,
                            ImVec2(pos.x + 4.0f, pos.y + (size.y - fontSize * 0.90f) * 0.5f),
                            IM_COL32(230, 240, 255, 255), node->text.c_str());
            } else {
                float boxSize = std::min(size.x, size.y) * 0.40f;
                ImVec2 center(pos.x + size.x * 0.5f, pos.y + size.y * 0.5f);
                dl->AddRect(ImVec2(center.x - boxSize * 0.5f, center.y - boxSize * 0.5f),
                            ImVec2(center.x + boxSize * 0.5f, center.y + boxSize * 0.5f),
                            isActive ? IM_COL32(100, 210, 255, 220) : IM_COL32(140, 150, 160, 160),
                            2.0f, 0, 1.2f);
            }
            return;
        }
        if (node->type == NodeType::NUMBER) {
            std::string mantissa, exponent;
            if (scientificParts(node->value, mantissa, exponent)) {
                const float exponentFont = fontSize * 0.65f;
                const float mantissaWidth = textWidth(mantissa, fontSize);
                const float baseWidth = textWidth("×10", fontSize);
                const float baseY = pos.y + exponentFont * 0.45f;
                dl->AddText(nullptr, fontSize, ImVec2(pos.x, baseY), color, mantissa.c_str());
                dl->AddText(nullptr, fontSize,
                            ImVec2(pos.x + mantissaWidth + 2.0f, baseY), color, "×10");
                dl->AddText(nullptr, exponentFont,
                            ImVec2(pos.x + mantissaWidth + baseWidth + 2.0f, pos.y),
                            color, exponent.c_str());
                return;
            }
            char buf[64];
            snprintf(buf, sizeof(buf), "%.10g", node->value);
            dl->AddText(nullptr, fontSize, pos, color, buf);
            return;
        }
        if (node->type == NodeType::VARIABLE) {
            const char* lbl = (node->text == "pi") ? "π" : node->text.c_str();
            dl->AddText(nullptr, fontSize, pos, IM_COL32(130, 225, 255, 255), lbl);
            return;
        }
        if (node->type == NodeType::PARENTHESES) {
            ImVec2 innerSize = measureNodeRaw(node->left, fontSize);
            float parenW = std::max(textWidth("(", fontSize), fontSize * 0.42f);
            const ImU32 parenCol = IM_COL32(200, 200, 220, 255);
            drawScaledParen(dl, true, pos.x, pos.y, innerSize.y, parenW, fontSize, parenCol);
            drawNodeRaw(dl, node->left, ImVec2(pos.x + parenW, pos.y),
                        fontSize, color, slotCounter, activeSlotIndex, outSlots);
            drawScaledParen(dl, false, pos.x + parenW + innerSize.x, pos.y, innerSize.y, parenW, fontSize, parenCol);
            return;
        }
        if (node->type == NodeType::UNARY_FUNC) {
            ImVec2 innerSize = measureNodeRaw(node->left, fontSize);
            if (node->text == "sqrt") {
                float hookW = fontSize * 0.75f;
                float topY = pos.y + 2.0f;
                float botY = pos.y + innerSize.y + 2.0f;
                float midY = (topY + botY) * 0.55f;

                dl->AddLine(ImVec2(pos.x, midY), ImVec2(pos.x + hookW * 0.45f, botY), color, 2.0f);
                dl->AddLine(ImVec2(pos.x + hookW * 0.45f, botY), ImVec2(pos.x + hookW, topY), color, 2.0f);
                dl->AddLine(ImVec2(pos.x + hookW, topY), ImVec2(pos.x + hookW + innerSize.x + 4.0f, topY), color, 2.0f);

                drawNodeRaw(dl, node->left, ImVec2(pos.x + hookW + 2.0f, pos.y + 4.0f),
                            fontSize, color, slotCounter, activeSlotIndex, outSlots);
                return;
            }
            const ImU32 fnCol = IM_COL32(255, 215, 130, 255);
            float fnW = textWidth(node->text, fontSize);
            float parenW = std::max(textWidth("(", fontSize), fontSize * 0.42f);
            float fnY = pos.y + (innerSize.y - fontSize) * 0.5f;
            dl->AddText(nullptr, fontSize, ImVec2(pos.x, fnY), fnCol, node->text.c_str());
            drawScaledParen(dl, true, pos.x + fnW, pos.y, innerSize.y, parenW, fontSize, fnCol);
            drawNodeRaw(dl, node->left, ImVec2(pos.x + fnW + parenW, pos.y),
                        fontSize, color, slotCounter, activeSlotIndex, outSlots);
            drawScaledParen(dl, false, pos.x + fnW + parenW + innerSize.x, pos.y, innerSize.y, parenW, fontSize, fnCol);
            return;
        }
        if (node->type == NodeType::NTH_ROOT) {
            ImVec2 degreeSize = measureNodeRaw(node->left, fontSize * 0.60f);
            ImVec2 innerSize = measureNodeRaw(node->right, fontSize);
            float hookW = fontSize * 0.75f;
            float topY = pos.y + 2.0f;
            float botY = pos.y + degreeSize.y + innerSize.y + 4.0f;
            float midY = topY + (botY - topY) * 0.55f;

            drawNodeRaw(dl, node->left,
                        ImVec2(pos.x + degreeSize.x * 0.20f, pos.y),
                        fontSize * 0.60f, IM_COL32(160, 255, 190, 255),
                        slotCounter, activeSlotIndex, outSlots);

            float rootOffsetX = pos.x + degreeSize.x * 0.65f;
            dl->AddLine(ImVec2(rootOffsetX, midY),
                        ImVec2(rootOffsetX + hookW * 0.45f, botY), color, 2.0f);
            dl->AddLine(ImVec2(rootOffsetX + hookW * 0.45f, botY),
                        ImVec2(rootOffsetX + hookW, topY), color, 2.0f);
            dl->AddLine(ImVec2(rootOffsetX + hookW, topY),
                        ImVec2(rootOffsetX + hookW + innerSize.x + 4.0f, topY), color, 2.0f);
            drawNodeRaw(dl, node->right,
                        ImVec2(rootOffsetX + hookW + 2.0f, topY + 4.0f),
                        fontSize, color, slotCounter, activeSlotIndex, outSlots);
            return;
        }
        if (node->type == NodeType::BINARY_OP) {
            ImVec2 lSize = measureNodeRaw(node->left, fontSize);
            ImVec2 rSize = measureNodeRaw(node->right, fontSize);

            if (node->text == "-" && node->left &&
                node->left->type == NodeType::NUMBER && node->left->value == 0.0) {
                const float minusWidth = textWidth("−", fontSize);
                const float maxHeight = std::max(fontSize * 1.25f, rSize.y);
                const float minusY = pos.y + (maxHeight - fontSize) * 0.5f;
                const float rightY = pos.y + (maxHeight - rSize.y) * 0.5f;
                dl->AddText(nullptr, fontSize, ImVec2(pos.x, minusY), color, "−");
                drawNodeRaw(dl, node->right, ImVec2(pos.x + minusWidth, rightY),
                            fontSize, color, slotCounter, activeSlotIndex, outSlots);
                return;
            }

            if (node->text == "/") {
                float totalW = std::max(lSize.x, rSize.x) + 14.0f;
                float lineY = pos.y + lSize.y + 3.0f;

                float numX = pos.x + (totalW - lSize.x) * 0.5f;
                drawNodeRaw(dl, node->left, ImVec2(numX, pos.y),
                            fontSize, color, slotCounter, activeSlotIndex, outSlots);

                dl->AddLine(ImVec2(pos.x + 2.0f, lineY), ImVec2(pos.x + totalW - 2.0f, lineY), color, 1.8f);

                float denX = pos.x + (totalW - rSize.x) * 0.5f;
                drawNodeRaw(dl, node->right, ImVec2(denX, lineY + 4.0f),
                            fontSize, color, slotCounter, activeSlotIndex, outSlots);
                return;
            }

            if (node->text == "^") {
                float expFont = fontSize * 0.72f;
                ImVec2 expSize = measureNodeRaw(node->right, expFont);
                if (node->left->type == NodeType::UNARY_FUNC &&
                    (node->left->text == "sin" || node->left->text == "cos" ||
                     node->left->text == "tan")) {
                    const std::string& functionName = node->left->text;
                    const float functionWidth = textWidth(functionName, fontSize);
                    const float parenWidth = textWidth("(", fontSize);
                    const ImVec2 argumentSize = measureNodeRaw(node->left->left, fontSize);
                    const float baseY = pos.y + expSize.y * 0.45f;
                    const float argumentX = pos.x + functionWidth + expSize.x + parenWidth;

                    dl->AddText(nullptr, fontSize, ImVec2(pos.x, baseY),
                                IM_COL32(255, 215, 130, 255), functionName.c_str());
                    dl->AddText(nullptr, fontSize,
                                ImVec2(pos.x + functionWidth + expSize.x, baseY),
                                IM_COL32(255, 215, 130, 255), "(");
                    drawNodeRaw(dl, node->left->left, ImVec2(argumentX, baseY),
                                fontSize, color, slotCounter, activeSlotIndex, outSlots);
                    dl->AddText(nullptr, fontSize,
                                ImVec2(argumentX + argumentSize.x, baseY),
                                IM_COL32(255, 215, 130, 255), ")");
                    drawNodeRaw(dl, node->right, ImVec2(pos.x + functionWidth, pos.y),
                                expFont, IM_COL32(160, 255, 190, 255),
                                slotCounter, activeSlotIndex, outSlots);
                    return;
                }
                float baseOffsetY = expSize.y * 0.45f;

                drawNodeRaw(dl, node->left, ImVec2(pos.x, pos.y + baseOffsetY),
                            fontSize, color, slotCounter, activeSlotIndex, outSlots);
                drawNodeRaw(dl, node->right, ImVec2(pos.x + lSize.x + 2.0f, pos.y),
                            expFont, IM_COL32(160, 255, 190, 255),
                            slotCounter, activeSlotIndex, outSlots);
                return;
            }

            float maxH = std::max(lSize.y, rSize.y);
            float lY = pos.y + (maxH - lSize.y) * 0.5f;
            float rY = pos.y + (maxH - rSize.y) * 0.5f;
            float opY = pos.y + (maxH - fontSize) * 0.5f;

            drawNodeRaw(dl, node->left, ImVec2(pos.x, lY),
                        fontSize, color, slotCounter, activeSlotIndex, outSlots);
            std::string opStr = (node->text == "*") ? "×" : node->text;
            const float opW = textWidth(opStr, fontSize) + 6.0f;
            dl->AddText(nullptr, fontSize, ImVec2(pos.x + lSize.x + 3.0f, opY),
                        IM_COL32(210, 210, 220, 255), opStr.c_str());
            drawNodeRaw(dl, node->right, ImVec2(pos.x + lSize.x + opW, rY),
                        fontSize, color, slotCounter, activeSlotIndex, outSlots);
        }
    }

public:
    static bool scientificParts(double value, std::string& mantissa, std::string& exponent) {
        char buffer[64];
        snprintf(buffer, sizeof(buffer), "%.10g", value);
        const std::string formatted(buffer);
        const std::size_t marker = formatted.find_first_of("eE");
        if (marker == std::string::npos) return false;
        mantissa = formatted.substr(0, marker);
        exponent = std::to_string(std::stoi(formatted.substr(marker + 1)));
        return true;
    }

    // Mengukur lebar & tinggi blok rumus secara rekursif agar pecahan & akar proporsional
    static ImVec2 measureNode(const std::shared_ptr<ASTNode>& node, float fontSize) {
        return measureNodeRaw(normalizeDisplayNode(node), fontSize);
    }

    // Merender AST menjadi bentuk visual Natural MathPrint (seperti Symbolab / Casio Natural Display)
    // Sekaligus mendaftarkan bounding box placeholder kotak kosong agar interaktif bisa diklik
    static void drawNode(ImDrawList* dl, const std::shared_ptr<ASTNode>& node, ImVec2 pos,
                         float fontSize, ImU32 color,
                         int& slotCounter, int activeSlotIndex = -1,
                         std::vector<MathSlotRect>* outSlots = nullptr) {
        drawNodeRaw(dl, normalizeDisplayNode(node), pos, fontSize, color, slotCounter, activeSlotIndex, outSlots);
    }

    static ImVec2 measureBoundedOperator(const std::shared_ptr<ASTNode>& expression,
                                         const std::shared_ptr<ASTNode>& lower,
                                         const std::shared_ptr<ASTNode>& upper,
                                         const std::shared_ptr<ASTNode>& variable,
                                         const std::string& symbol, bool differential,
                                         float fontSize) {
        const float boundFont = fontSize * 0.62f;
        const ImVec2 expressionSize = measureNode(expression, fontSize);
        const ImVec2 lowerSize = lower ? measureNode(lower, boundFont) : ImVec2(0.0f, 0.0f);
        const ImVec2 upperSize = upper ? measureNode(upper, boundFont) : ImVec2(0.0f, 0.0f);
        const float limitWidth = std::max(lowerSize.x, upperSize.x);
        const float signWidth = textWidth(symbol, fontSize);
        const float boundTopSpace = upper ? upperSize.y * 0.60f : 0.0f;
        const float boundBottomSpace = lower ? lowerSize.y * 0.60f : 0.0f;
        const float signHeight = fontSize * (symbol == "∫" ? 1.45f : 1.25f);
        const float integralHeight = boundTopSpace + signHeight + boundBottomSpace;
        const ImVec2 variableSize = differential && variable
            ? measureNode(variable, fontSize * 0.82f) : ImVec2(0.0f, 0.0f);
        const float differentialWidth = differential && variable
            ? fontSize * 0.58f + variableSize.x + 6.0f : 0.0f;

        return ImVec2(limitWidth + signWidth + 8.0f + expressionSize.x + differentialWidth,
                      std::max(expressionSize.y, integralHeight));
    }

    static void drawBoundedOperator(ImDrawList* dl, const std::string& symbol,
                                    const std::shared_ptr<ASTNode>& expression,
                                    const std::shared_ptr<ASTNode>& lower,
                                    const std::shared_ptr<ASTNode>& upper,
                                    const std::shared_ptr<ASTNode>& variable,
                                    bool differential, ImVec2 pos, float fontSize,
                                    ImU32 color, int& slotCounter,
                                    int activeSlotIndex = -1,
                                    std::vector<MathSlotRect>* outSlots = nullptr) {
        const float boundFont = fontSize * 0.62f;
        const ImVec2 expressionSize = measureNode(expression, fontSize);
        const ImVec2 lowerSize = lower ? measureNode(lower, boundFont) : ImVec2(0.0f, 0.0f);
        const ImVec2 upperSize = upper ? measureNode(upper, boundFont) : ImVec2(0.0f, 0.0f);
        const float limitWidth = std::max(lowerSize.x, upperSize.x);
        const float signWidth = textWidth(symbol, fontSize);
        const float boundTopSpace = upper ? upperSize.y * 0.60f : 0.0f;
        const float boundBottomSpace = lower ? lowerSize.y * 0.60f : 0.0f;
        const float signHeight = fontSize * (symbol == "∫" ? 1.45f : 1.25f);
        const float integralHeight = boundTopSpace + signHeight + boundBottomSpace;
        const float totalHeight = std::max(expressionSize.y, integralHeight);
        const float integralTop = pos.y + (totalHeight - integralHeight) * 0.5f;
        const ImVec2 expressionPos(pos.x + limitWidth + signWidth + 8.0f,
                                   pos.y + (totalHeight - expressionSize.y) * 0.5f);
        const ImVec2 differentialPos(expressionPos.x + expressionSize.x + 5.0f,
                                     pos.y + (totalHeight - fontSize) * 0.5f);

        drawNode(dl, expression, expressionPos, fontSize, color,
                 slotCounter, activeSlotIndex, outSlots);
        if (differential && variable) {
            dl->AddText(nullptr, fontSize, differentialPos, color, "d");
            drawNode(dl, variable,
                     ImVec2(differentialPos.x + fontSize * 0.58f, differentialPos.y + fontSize * 0.08f),
                     fontSize * 0.82f, color, slotCounter, activeSlotIndex, outSlots);
        }
        if (lower) {
            const ImVec2 lowerPos(pos.x + (limitWidth - lowerSize.x) * 0.5f,
                                  integralTop + boundTopSpace + signHeight - lowerSize.y * 0.55f);
            drawNode(dl, lower, lowerPos, boundFont, color,
                     slotCounter, activeSlotIndex, outSlots);
        }
        if (upper) {
            const ImVec2 upperPos(pos.x + (limitWidth - upperSize.x) * 0.5f, integralTop);
            drawNode(dl, upper, upperPos, boundFont, color,
                     slotCounter, activeSlotIndex, outSlots);
        }
        dl->AddText(nullptr, fontSize, ImVec2(pos.x + limitWidth, integralTop + boundTopSpace - fontSize * 0.12f),
                    color, symbol.c_str());
    }

    static ImVec2 measureLimit(const std::shared_ptr<ASTNode>& expression,
                               const std::shared_ptr<ASTNode>& variable,
                               const std::shared_ptr<ASTNode>& point, float fontSize) {
        const float subFont = fontSize * 0.58f;
        const ImVec2 variableSize = measureNode(variable, subFont);
        const ImVec2 pointSize = measureNode(point, subFont);
        const ImVec2 expressionSize = measureNode(expression, fontSize);
        const float labelWidth = textWidth("lim", fontSize);
        const float subscriptWidth = variableSize.x + textWidth("→", subFont) + pointSize.x + 2.0f;
        const float subscriptHeight = std::max(variableSize.y, pointSize.y);
        return ImVec2(std::max(labelWidth, subscriptWidth) + 8.0f + expressionSize.x,
                      std::max(expressionSize.y, fontSize * 0.75f + subscriptHeight));
    }

    static void drawLimit(ImDrawList* dl, const std::shared_ptr<ASTNode>& expression,
                          const std::shared_ptr<ASTNode>& variable,
                          const std::shared_ptr<ASTNode>& point, ImVec2 pos,
                          float fontSize, ImU32 color, int& slotCounter,
                          int activeSlotIndex = -1,
                          std::vector<MathSlotRect>* outSlots = nullptr) {
        const float subFont = fontSize * 0.58f;
        const ImVec2 variableSize = measureNode(variable, subFont);
        const ImVec2 pointSize = measureNode(point, subFont);
        const ImVec2 expressionSize = measureNode(expression, fontSize);
        const float labelWidth = textWidth("lim", fontSize);
        const float arrowWidth = textWidth("→", subFont);
        const float subscriptWidth = variableSize.x + arrowWidth + pointSize.x + 2.0f;
        const float leftWidth = std::max(labelWidth, subscriptWidth);
        const float totalHeight = std::max(expressionSize.y,
                                           fontSize * 0.75f + std::max(variableSize.y, pointSize.y));
        const ImVec2 expressionPos(pos.x + leftWidth + 8.0f,
                                   pos.y + (totalHeight - expressionSize.y) * 0.5f);
        const float subY = pos.y + fontSize * 0.72f;

        drawNode(dl, expression, expressionPos, fontSize, color,
                 slotCounter, activeSlotIndex, outSlots);
        drawNode(dl, variable, ImVec2(pos.x, subY), subFont, color,
                 slotCounter, activeSlotIndex, outSlots);
        const ImVec2 arrowPos(pos.x + variableSize.x + 2.0f, subY);
        dl->AddText(nullptr, subFont, arrowPos, color, "→");
        drawNode(dl, point, ImVec2(arrowPos.x + arrowWidth + 2.0f, subY),
                 subFont, color, slotCounter, activeSlotIndex, outSlots);
        dl->AddText(nullptr, fontSize, pos, color, "lim");
    }

    static ImVec2 measureDerivative(const std::shared_ptr<ASTNode>& expression,
                                   const std::shared_ptr<ASTNode>& variable,
                                   const std::shared_ptr<ASTNode>& point, float fontSize) {
        const float smallFont = fontSize * 0.62f;
        const ImVec2 variableSize = measureNode(variable, smallFont);
        const ImVec2 pointSize = measureNode(point, smallFont);
        const ImVec2 expressionSize = measureNode(expression, fontSize);
        const float prefixWidth = std::max(textWidth("d", smallFont),
                                           textWidth("d", smallFont) + variableSize.x) + 8.0f;
        const std::string variableName = variable && variable->type == NodeType::VARIABLE
            ? variable->text : "x";
        const float suffixWidth = point
            ? (4.0f + variableName.size()) * smallFont * 0.58f + pointSize.x + 8.0f : 0.0f;
        return ImVec2(prefixWidth + expressionSize.x + suffixWidth,
                      std::max(expressionSize.y, fontSize * 1.45f));
    }

    static void drawDerivative(ImDrawList* dl, const std::shared_ptr<ASTNode>& expression,
                               const std::shared_ptr<ASTNode>& variable,
                               const std::shared_ptr<ASTNode>& point, ImVec2 pos,
                               float fontSize, ImU32 color, int& slotCounter,
                               int activeSlotIndex = -1,
                               std::vector<MathSlotRect>* outSlots = nullptr) {
        const float smallFont = fontSize * 0.62f;
        const ImVec2 variableSize = measureNode(variable, smallFont);
        const ImVec2 expressionSize = measureNode(expression, fontSize);
        const float dWidth = textWidth("d", smallFont);
        const float denominatorWidth = dWidth + variableSize.x;
        const float prefixWidth = std::max(dWidth, denominatorWidth) + 8.0f;
        const float totalHeight = std::max(expressionSize.y, fontSize * 1.45f);
        const float fractionTop = pos.y + (totalHeight - fontSize * 1.45f) * 0.5f;
        const float lineY = fractionTop + fontSize * 0.72f;
        const ImVec2 expressionPos(pos.x + prefixWidth,
                                   pos.y + (totalHeight - expressionSize.y) * 0.5f);

        drawNode(dl, expression, expressionPos, fontSize, color,
                 slotCounter, activeSlotIndex, outSlots);
        dl->AddText(nullptr, smallFont, ImVec2(pos.x + (denominatorWidth - dWidth) * 0.5f, fractionTop), color, "d");
        dl->AddLine(ImVec2(pos.x, lineY), ImVec2(pos.x + denominatorWidth, lineY), color, 1.5f);
        dl->AddText(nullptr, smallFont, ImVec2(pos.x, lineY + 2.0f), color, "d");
        drawNode(dl, variable,
                 ImVec2(pos.x + dWidth, lineY + 2.0f), smallFont,
                 color, slotCounter, activeSlotIndex, outSlots);
        if (point) {
            const float suffixX = expressionPos.x + expressionSize.x + 5.0f;
            const float suffixY = pos.y + (totalHeight - smallFont) * 0.5f;
            const std::string variableName = variable->type == NodeType::VARIABLE
                ? variable->text : "x";
            const std::string prefix = "| " + variableName + " =";
            dl->AddText(nullptr, smallFont, ImVec2(suffixX, suffixY), color, prefix.c_str());
            const float prefixWidth = textWidth(prefix, smallFont);
            drawNode(dl, point, ImVec2(suffixX + prefixWidth + 3.0f, suffixY),
                     smallFont, color, slotCounter, activeSlotIndex, outSlots);
        }
    }

    static ImVec2 measureFunctionCall(const std::string& name,
                                      const std::vector<std::shared_ptr<ASTNode>>& arguments,
                                      float fontSize) {
        float width = textWidth(name + "(", fontSize);
        float height = fontSize * 1.25f;
        for (std::size_t index = 0; index < arguments.size(); ++index) {
            const ImVec2 argumentSize = measureNode(arguments[index], fontSize);
            width += argumentSize.x;
            height = std::max(height, argumentSize.y);
            if (index + 1 < arguments.size()) width += textWidth(",", fontSize) + 4.0f;
        }
        width += textWidth(")", fontSize);
        return ImVec2(width, height);
    }

    static void drawFunctionCall(ImDrawList* dl, const std::string& name,
                                 const std::vector<std::shared_ptr<ASTNode>>& arguments,
                                 ImVec2 pos, float fontSize, ImU32 color,
                                 int& slotCounter, int activeSlotIndex = -1,
                                 std::vector<MathSlotRect>* outSlots = nullptr) {
        const ImVec2 size = measureFunctionCall(name, arguments, fontSize);
        const float prefixWidth = textWidth(name + "(", fontSize);
        dl->AddText(nullptr, fontSize, pos, IM_COL32(255, 215, 130, 255), (name + "(").c_str());
        float x = pos.x + prefixWidth;
        for (std::size_t index = 0; index < arguments.size(); ++index) {
            const ImVec2 argumentSize = measureNode(arguments[index], fontSize);
            drawNode(dl, arguments[index],
                     ImVec2(x, pos.y + (size.y - argumentSize.y) * 0.5f),
                     fontSize, color, slotCounter, activeSlotIndex, outSlots);
            x += argumentSize.x;
            if (index + 1 < arguments.size()) {
                dl->AddText(nullptr, fontSize, ImVec2(x + 2.0f, pos.y), color, ",");
                x += textWidth(",", fontSize) + 4.0f;
            }
        }
        dl->AddText(nullptr, fontSize, ImVec2(x + 1.0f, pos.y), color, ")");
    }
};

} // namespace Vektorix
