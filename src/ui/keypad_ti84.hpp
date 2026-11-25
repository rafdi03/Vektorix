#pragma once
#include <imgui.h>
#include <string>
#include <cstring>

namespace Vektorix {

enum class TI84Tab {
    CALC_MAIN,
    GRAPH_Y_EDITOR,
    CALCULUS_SOLVER,
    FUNCTION_TABLE,
    MATRIX_SOLVER,
    ELECTRICAL_PHYSICS,
    EMBEDDED_QALCULATE,
    IMAGE_OCR,
    COMPLEX_4D,
    GRAPH_3D
};

class TI84Keypad {
public:
    bool secondActive = false;
    bool alphaActive = false;

    // Menyisipkan teks tepat di posisi kursor aktif (atau akhir string) dan memindahkan kursor ke dalam kurung ()
    static void insertAtCursor(char* buf, size_t bufSize, int& cursorPos, const std::string& token, int cursorBackOffset = 0) {
        std::string current(buf);
        if (cursorPos < 0 || cursorPos > (int)current.size()) cursorPos = (int)current.size();

        current.insert(cursorPos, token);
        if (current.size() < bufSize) {
            std::strncpy(buf, current.c_str(), bufSize - 1);
            buf[bufSize - 1] = '\0';
            cursorPos += (int)token.size() - cursorBackOffset;
        }
    }

    static void backspaceAtCursor(char* buf, int& cursorPos) {
        std::string current(buf);
        if (current.empty() || cursorPos <= 0) return;
        if (cursorPos > (int)current.size()) cursorPos = (int)current.size();
        current.erase(cursorPos - 1, 1);
        std::strcpy(buf, current.c_str());
        cursorPos--;
    }

    // Merender Bodi Keypad Lengkap ala TI-84 Plus CE
    void render(char* inputBuf, size_t bufSize, int& cursorPos, TI84Tab& activeTab,
                bool& triggerEval, bool& triggerClear, bool& triggerDerivative, bool& triggerIntegral) {
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(5.0f, 5.0f));

        const float totalW = ImGui::GetContentRegionAvail().x;
        const float buttonSpacing = ImGui::GetStyle().ItemSpacing.x;
        const float btnW5 = (totalW - buttonSpacing * 4.0f) / 5.0f;
        float btnH = 34.0f;
        int buttonId = 0;
        bool consumeSecond = false;

        auto styledBtn = [&](const char* primary, const char* secondary, ImVec4 bgCol, ImVec4 textCol, float w, float h) -> bool {
            ImGui::PushStyleColor(ImGuiCol_Button, bgCol);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(bgCol.x + 0.12f, bgCol.y + 0.12f, bgCol.z + 0.12f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_Text, textCol);

            std::string label = (secondActive && secondary[0] != '\0') ? secondary : primary;
            ImGui::PushID(buttonId++);
            bool clicked = ImGui::Button(label.c_str(), ImVec2(w, h));
            ImGui::PopID();
            ImGui::PopStyleColor(3);
            if (clicked && secondActive && std::string(primary) != "2nd") consumeSecond = true;
            return clicked;
        };

        // Token Warna Desain Profesional Calculator Saintek
        ImVec4 colTopGraph = ImVec4(0.12f, 0.16f, 0.22f, 1.0f); // Navigasi bar atas
        ImVec4 col2nd      = secondActive ? ImVec4(0.95f, 0.65f, 0.15f, 1.0f) : ImVec4(0.20f, 0.25f, 0.32f, 1.0f); // Golden Amber saat aktif
        ImVec4 colFunc     = ImVec4(0.15f, 0.19f, 0.25f, 1.0f); // Tombol fungsi sains
        ImVec4 colNum      = ImVec4(0.22f, 0.28f, 0.36f, 1.0f); // Tombol angka kontras tinggi
        ImVec4 colOp       = ImVec4(0.16f, 0.26f, 0.40f, 1.0f); // Operator biru cobalt
        ImVec4 colEnter    = ImVec4(0.08f, 0.58f, 0.50f, 1.0f); // Emerald Teal presisi
        ImVec4 txtWhite    = ImVec4(0.96f, 0.98f, 1.0f, 1.0f);
        ImVec4 txtDark     = ImVec4(0.92f, 0.95f, 0.98f, 1.0f);
        ImVec4 txtAmber    = ImVec4(0.98f, 0.75f, 0.25f, 1.0f);

        // --- BARIS 1: TOMBOL GRAFIK TI-84 (y=, window, zoom, trace, graph) ---
        if (styledBtn("y=", "stat plot", colTopGraph, txtWhite, btnW5, 28.0f)) activeTab = TI84Tab::GRAPH_Y_EDITOR;
        ImGui::SameLine();
        if (styledBtn("calc", "integral", colTopGraph, txtWhite, btnW5, 28.0f)) {
            activeTab = TI84Tab::CALCULUS_SOLVER;
            if (secondActive) triggerIntegral = true;
        }
        ImGui::SameLine();
        if (styledBtn("main", "home", colTopGraph, txtWhite, btnW5, 28.0f)) activeTab = TI84Tab::CALC_MAIN;
        ImGui::SameLine();
        if (styledBtn("trace", "table", colTopGraph, txtWhite, btnW5, 28.0f))
            activeTab = secondActive ? TI84Tab::FUNCTION_TABLE : TI84Tab::GRAPH_Y_EDITOR;
        ImGui::SameLine();
        if (styledBtn("graph", "plot", colTopGraph, txtWhite, btnW5, 28.0f)) activeTab = TI84Tab::GRAPH_Y_EDITOR;

        ImGui::Spacing();

        // --- BARIS 2 & 3: 2nd, MODE, DEL, CLEAR + D-PAD NAVIGASI 4 ARAH ---
        if (styledBtn("2nd", "2nd [ON]", col2nd, txtWhite, btnW5, btnH)) secondActive = !secondActive;
        ImGui::SameLine();
        if (styledBtn("mode", "quit", colFunc, txtWhite, btnW5, btnH)) activeTab = TI84Tab::CALC_MAIN;
        ImGui::SameLine();
        if (styledBtn("DEL", "INS", ImVec4(0.65f, 0.22f, 0.22f, 1.0f), txtWhite, btnW5, btnH)) {
            backspaceAtCursor(inputBuf, cursorPos);
        }
        ImGui::SameLine();
        if (styledBtn("◄", "HOME", colOp, txtWhite, btnW5, btnH)) {
            if (secondActive) cursorPos = 0;
            else if (cursorPos > 0) cursorPos--;
        }
        ImGui::SameLine();
        if (styledBtn("►", "END", colOp, txtWhite, btnW5, btnH)) {
            int len = (int)std::strlen(inputBuf);
            if (secondActive) cursorPos = len;
            else if (cursorPos < len) cursorPos++;
        }

        // --- BARIS 4: X,T,θ,n | STAT | MATH | APPS | CLEAR ---
        if (styledBtn("x,t,θ", "pi", colFunc, txtWhite, btnW5, btnH)) {
            if (secondActive) insertAtCursor(inputBuf, bufSize, cursorPos, "pi", 0);
            else insertAtCursor(inputBuf, bufSize, cursorPos, "x", 0);
        }
        ImGui::SameLine();
        if (styledBtn("d/dx", "∫dx", colFunc, txtWhite, btnW5, btnH)) {
            activeTab = TI84Tab::CALCULUS_SOLVER;
            if (secondActive) triggerIntegral = true;
            else triggerDerivative = true;
        }
        ImGui::SameLine();
        if (styledBtn("g (9.8)", "c (light)", colFunc, txtWhite, btnW5, btnH)) {
            insertAtCursor(inputBuf, bufSize, cursorPos, secondActive ? "c" : "g", 0);
        }
        ImGui::SameLine();
        if (styledBtn("eps0", "mu0", colFunc, txtWhite, btnW5, btnH)) {
            insertAtCursor(inputBuf, bufSize, cursorPos, secondActive ? "mu0" : "eps0", 0);
        }
        ImGui::SameLine();
        if (styledBtn("CLEAR", "RESET", ImVec4(0.75f, 0.25f, 0.20f, 1.0f), txtWhite, btnW5, btnH)) {
            triggerClear = true;
            cursorPos = 0;
        }

        // --- BARIS 5: x^-1 | sin | cos | tan | ^ ---
        if (styledBtn("x⁻¹", "abs(", colFunc, txtWhite, btnW5, btnH)) {
            if (secondActive) insertAtCursor(inputBuf, bufSize, cursorPos, "abs()", 1);
            else insertAtCursor(inputBuf, bufSize, cursorPos, "^(-1)", 0);
        }
        ImGui::SameLine();
        if (styledBtn("sin", "sin⁻¹", colFunc, txtWhite, btnW5, btnH)) {
            insertAtCursor(inputBuf, bufSize, cursorPos, secondActive ? "asin()" : "sin()", 1);
        }
        ImGui::SameLine();
        if (styledBtn("cos", "cos⁻¹", colFunc, txtWhite, btnW5, btnH)) {
            insertAtCursor(inputBuf, bufSize, cursorPos, secondActive ? "acos()" : "cos()", 1);
        }
        ImGui::SameLine();
        if (styledBtn("tan", "tan⁻¹", colFunc, txtWhite, btnW5, btnH)) {
            insertAtCursor(inputBuf, bufSize, cursorPos, secondActive ? "atan()" : "tan()", 1);
        }
        ImGui::SameLine();
        if (styledBtn("^", "pi", colOp, txtWhite, btnW5, btnH)) {
            insertAtCursor(inputBuf, bufSize, cursorPos, secondActive ? "pi" : "^", 0);
        }

        // --- BARIS 6: x² | , | ( | ) | ÷ ---
        if (styledBtn("x²", "√(", colFunc, txtWhite, btnW5, btnH)) {
            if (secondActive) insertAtCursor(inputBuf, bufSize, cursorPos, "sqrt()", 1);
            else insertAtCursor(inputBuf, bufSize, cursorPos, "^2", 0);
        }
        ImGui::SameLine();
        if (styledBtn("√(", "x³", colFunc, txtWhite, btnW5, btnH)) {
            if (secondActive) insertAtCursor(inputBuf, bufSize, cursorPos, "^3", 0);
            else insertAtCursor(inputBuf, bufSize, cursorPos, "sqrt()", 1);
        }
        ImGui::SameLine();
        if (styledBtn("(", "{", colFunc, txtWhite, btnW5, btnH)) insertAtCursor(inputBuf, bufSize, cursorPos, "(", 0);
        ImGui::SameLine();
        if (styledBtn(")", "}", colFunc, txtWhite, btnW5, btnH)) insertAtCursor(inputBuf, bufSize, cursorPos, ")", 0);
        ImGui::SameLine();
        if (styledBtn("÷", "e", colOp, txtWhite, btnW5, btnH)) {
            insertAtCursor(inputBuf, bufSize, cursorPos, secondActive ? "e" : "/", 0);
        }

        // --- BARIS 7: log | 7 | 8 | 9 | × ---
        if (styledBtn("log", "10ˣ", colFunc, txtWhite, btnW5, btnH)) {
            if (secondActive) insertAtCursor(inputBuf, bufSize, cursorPos, "10^()", 1);
            else insertAtCursor(inputBuf, bufSize, cursorPos, "log()", 1);
        }
        ImGui::SameLine();
        if (styledBtn("7", "7", colNum, txtDark, btnW5, btnH)) insertAtCursor(inputBuf, bufSize, cursorPos, "7", 0);
        ImGui::SameLine();
        if (styledBtn("8", "8", colNum, txtDark, btnW5, btnH)) insertAtCursor(inputBuf, bufSize, cursorPos, "8", 0);
        ImGui::SameLine();
        if (styledBtn("9", "9", colNum, txtDark, btnW5, btnH)) insertAtCursor(inputBuf, bufSize, cursorPos, "9", 0);
        ImGui::SameLine();
        if (styledBtn("×", "[", colOp, txtWhite, btnW5, btnH)) insertAtCursor(inputBuf, bufSize, cursorPos, "*", 0);

        // --- BARIS 8: ln | 4 | 5 | 6 | - ---
        if (styledBtn("ln", "eˣ", colFunc, txtWhite, btnW5, btnH)) {
            if (secondActive) insertAtCursor(inputBuf, bufSize, cursorPos, "e^()", 1);
            else insertAtCursor(inputBuf, bufSize, cursorPos, "ln()", 1);
        }
        ImGui::SameLine();
        if (styledBtn("4", "4", colNum, txtDark, btnW5, btnH)) insertAtCursor(inputBuf, bufSize, cursorPos, "4", 0);
        ImGui::SameLine();
        if (styledBtn("5", "5", colNum, txtDark, btnW5, btnH)) insertAtCursor(inputBuf, bufSize, cursorPos, "5", 0);
        ImGui::SameLine();
        if (styledBtn("6", "6", colNum, txtDark, btnW5, btnH)) insertAtCursor(inputBuf, bufSize, cursorPos, "6", 0);
        ImGui::SameLine();
        if (styledBtn("-", "]", colOp, txtWhite, btnW5, btnH)) insertAtCursor(inputBuf, bufSize, cursorPos, "-", 0);

        // --- BARIS 9: sto→ | 1 | 2 | 3 | + ---
        if (styledBtn("R (gas)", "pi", colFunc, txtWhite, btnW5, btnH)) {
            insertAtCursor(inputBuf, bufSize, cursorPos, secondActive ? "pi" : "R", 0);
        }
        ImGui::SameLine();
        if (styledBtn("1", "1", colNum, txtDark, btnW5, btnH)) insertAtCursor(inputBuf, bufSize, cursorPos, "1", 0);
        ImGui::SameLine();
        if (styledBtn("2", "2", colNum, txtDark, btnW5, btnH)) insertAtCursor(inputBuf, bufSize, cursorPos, "2", 0);
        ImGui::SameLine();
        if (styledBtn("3", "3", colNum, txtDark, btnW5, btnH)) insertAtCursor(inputBuf, bufSize, cursorPos, "3", 0);
        ImGui::SameLine();
        if (styledBtn("+", "mem", colOp, txtWhite, btnW5, btnH)) insertAtCursor(inputBuf, bufSize, cursorPos, "+", 0);

        // --- BARIS 10: on/off | 0 | . | (-) | ENTER ---
        if (styledBtn("Ans", "entry", colFunc, txtWhite, btnW5, btnH)) {
            insertAtCursor(inputBuf, bufSize, cursorPos, "Ans", 0);
        }
        ImGui::SameLine();
        if (styledBtn("0", "0", colNum, txtDark, btnW5, btnH)) insertAtCursor(inputBuf, bufSize, cursorPos, "0", 0);
        ImGui::SameLine();
        if (styledBtn(".", ":", colNum, txtDark, btnW5, btnH)) insertAtCursor(inputBuf, bufSize, cursorPos, ".", 0);
        ImGui::SameLine();
        if (styledBtn("(-)", "ans", colNum, txtDark, btnW5, btnH)) insertAtCursor(inputBuf, bufSize, cursorPos, "-", 0);
        ImGui::SameLine();
        if (styledBtn("ENTER", "SOLVE", colEnter, txtWhite, btnW5, btnH)) {
            triggerEval = true;
        }

        if (consumeSecond) secondActive = false;
        ImGui::PopStyleVar(2);
    }
};

} // namespace Vektorix