#pragma once
#include <string>
#include <unordered_map>
#include <vector>
#include <fstream>
#include <sstream>
#include <imgui.h>

namespace Vektorix {

enum class CalcAction {
    INSERT_SQRT,
    INSERT_SIN,
    INSERT_COS,
    INSERT_TAN,
    INSERT_PI,
    INSERT_POWER,
    INSERT_INTEGRAL,
    EVALUATE_EXPR,
    CLEAR_INPUT,
    TOGGLE_KEYPAD,
    COUNT
};

struct KeyChord {
    ImGuiKey key = ImGuiKey_None;
    bool ctrl = false;
    bool alt = false;
    bool shift = false;

    std::string toString() const {
        if (key == ImGuiKey_None) return "Unbound";
        std::string res;
        if (ctrl) res += "Ctrl+";
        if (alt) res += "Alt+";
        if (shift) res += "Shift+";
        res += ImGui::GetKeyName(key);
        return res;
    }
};

struct ActionInfo {
    CalcAction action;
    std::string id;
    std::string displayName;
    std::string insertText;
    KeyChord binding;
};

class KeyMapper {
public:
    std::vector<ActionInfo> actions;

    KeyMapper() {
        initDefaults();
    }

    void initDefaults() {
        actions = {
            {CalcAction::INSERT_SQRT,     "insert_sqrt",     "Insert Square Root (sqrt)", "sqrt()", {ImGuiKey_R, false, true, false}},  // Alt+R
            {CalcAction::INSERT_SIN,      "insert_sin",      "Insert Sine (sin)",         "sin()",  {ImGuiKey_S, false, true, false}},  // Alt+S
            {CalcAction::INSERT_COS,      "insert_cos",      "Insert Cosine (cos)",       "cos()",  {ImGuiKey_C, false, true, false}},  // Alt+C
            {CalcAction::INSERT_TAN,      "insert_tan",      "Insert Tangent (tan)",      "tan()",  {ImGuiKey_T, false, true, false}},  // Alt+T
            {CalcAction::INSERT_PI,       "insert_pi",       "Insert Pi Constant",        "pi",     {ImGuiKey_P, false, true, false}},  // Alt+P
            {CalcAction::INSERT_POWER,    "insert_pow",      "Insert Power (^)",          "^",      {ImGuiKey_6, false, true, false}},  // Alt+6
            {CalcAction::EVALUATE_EXPR,   "evaluate",        "Evaluate Expression",       "",       {ImGuiKey_Enter, false, false, false}},
            {CalcAction::CLEAR_INPUT,     "clear",           "Clear Input",               "",       {ImGuiKey_Delete, true, false, false}}, // Ctrl+Del
            {CalcAction::TOGGLE_KEYPAD,   "toggle_keypad",   "Toggle Keypad",             "",       {ImGuiKey_B, true, false, false}}   // Ctrl+B
        };
    }

    void applyPreset65Percent() {
        // Optimasi khusus layout 65% (mengandalkan Alt + huruf terdekat di home row)
        setBinding(CalcAction::INSERT_SQRT, {ImGuiKey_R, false, true, false});
        setBinding(CalcAction::INSERT_SIN,  {ImGuiKey_Q, false, true, false});
        setBinding(CalcAction::INSERT_COS,  {ImGuiKey_W, false, true, false});
        setBinding(CalcAction::INSERT_TAN,  {ImGuiKey_E, false, true, false});
        setBinding(CalcAction::CLEAR_INPUT, {ImGuiKey_Backspace, true, false, false});
    }

    void applyPreset100Percent() {
        // Optimasi layout 100% Full-Size (memanfaatkan Numpad & Function Keys)
        setBinding(CalcAction::INSERT_SQRT, {ImGuiKey_F2, false, false, false});
        setBinding(CalcAction::INSERT_SIN,  {ImGuiKey_F3, false, false, false});
        setBinding(CalcAction::INSERT_COS,  {ImGuiKey_F4, false, false, false});
        setBinding(CalcAction::INSERT_TAN,  {ImGuiKey_F5, false, false, false});
        setBinding(CalcAction::CLEAR_INPUT, {ImGuiKey_Delete, false, false, false});
    }

    void setBinding(CalcAction act, KeyChord chord) {
        for (auto& a : actions) {
            if (a.action == act) {
                a.binding = chord;
                break;
            }
        }
    }

    std::string getShortcutLabel(CalcAction act) const {
        for (const auto& a : actions) {
            if (a.action == act) return a.binding.toString();
        }
        return "";
    }

    // Mengecek apakah shortcut baru saja ditekan di frame ini
    const ActionInfo* pollTriggeredAction() const {
        ImGuiIO& io = ImGui::GetIO();
        for (const auto& a : actions) {
            if (a.binding.key == ImGuiKey_None) continue;
            bool modMatch = (io.KeyCtrl == a.binding.ctrl) &&
                            (io.KeyAlt == a.binding.alt) &&
                            (io.KeyShift == a.binding.shift);
            if (modMatch && ImGui::IsKeyPressed(a.binding.key, false)) {
                return &a;
            }
        }
        return nullptr;
    }

    void saveToFile(const std::string& path) const {
        std::ofstream out(path);
        if (!out.is_open()) return;
        for (const auto& a : actions) {
            out << a.id << " " << (int)a.binding.key << " "
                << a.binding.ctrl << " " << a.binding.alt << " " << a.binding.shift << "\n";
        }
    }

    void loadFromFile(const std::string& path) {
        std::ifstream in(path);
        if (!in.is_open()) return;
        std::string id;
        int keyInt;
        bool c, al, s;
        while (in >> id >> keyInt >> c >> al >> s) {
            for (auto& a : actions) {
                if (a.id == id) {
                    a.binding = {(ImGuiKey)keyInt, c, al, s};
                    break;
                }
            }
        }
    }
};

} // namespace Vektorix