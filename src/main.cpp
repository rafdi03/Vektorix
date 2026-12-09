#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <implot.h>
#include <implot3d.h>
#include <cctype>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <vector>
#include <string>
#include <filesystem>
#include <cstdint>
#include <chrono>
#include <ctime>
#include <future>
#include <complex>
#include <numbers>
#include <cstdio>
#include <sstream>
#include <iomanip>
#include <initializer_list>
#include <utility>

#include "core/parser.hpp"
#include "core/solver.hpp"
#include "core/calculus.hpp"
#include "core/function_table.hpp"
#include "core/electrical.hpp"
#include "core/calc_history.hpp"
#include "core/embedded_qalculate.hpp"
#include "core/advanced_math.hpp"
#include "core/advanced_calculus.hpp"
#include "core/calculus_input.hpp"
#include "core/complex_math.hpp"
#include "core/photon_energy.hpp"
#include "input/keymapper.hpp"
#include "ui/math_display.hpp"
#include "ui/keypad_ti84.hpp"
#include "ocr/image_loader.hpp"
#include "ocr/tesseract_engine.hpp"
#include "ocr/math_text.hpp"
#include "ocr/problem_detector.hpp"

enum class MathPreviewKind {
    None,
    Integral,
    Limit,
    Derivative,
    Summation,
    Product,
    FunctionCall
};

struct MathPreviewModel {
    MathPreviewKind kind = MathPreviewKind::None;
    std::string functionName;
    std::vector<std::shared_ptr<Vektorix::ASTNode>> arguments;
    std::shared_ptr<Vektorix::ASTNode> expression;
    std::shared_ptr<Vektorix::ASTNode> variable;
    std::shared_ptr<Vektorix::ASTNode> lower;
    std::shared_ptr<Vektorix::ASTNode> upper;
    std::shared_ptr<Vektorix::ASTNode> point;
};

static std::string trimPreviewText(std::string text) {
    const auto first = std::find_if_not(text.begin(), text.end(), [](unsigned char ch) {
        return std::isspace(ch) != 0;
    });
    const auto last = std::find_if_not(text.rbegin(), text.rend(), [](unsigned char ch) {
        return std::isspace(ch) != 0;
    }).base();
    return first < last ? std::string(first, last) : std::string();
}

static void replaceMathToken(std::string& text, const std::string& token,
                             const std::string& replacement) {
    std::size_t position = 0;
    while ((position = text.find(token, position)) != std::string::npos) {
        const bool leftBoundary = position == 0 ||
            !(std::isalnum(static_cast<unsigned char>(text[position - 1])) || text[position - 1] == '_');
        const std::size_t end = position + token.size();
        const bool rightBoundary = end == text.size() ||
            !(std::isalnum(static_cast<unsigned char>(text[end])) || text[end] == '_');
        if (leftBoundary && rightBoundary) {
            text.replace(position, token.size(), replacement);
            position += replacement.size();
        } else {
            position += token.size();
        }
    }
}

static std::string formatMathNotation(std::string text) {
    const std::pair<const char*, const char*> replacements[] = {
        {"integral", "∫"}, {"derivative", "d/dx"}, {"deriv", "d/dx"},
        {"limit", "lim"}, {"sigma", "Σ"}, {"sum", "Σ"}, {"product", "Π"},
        {"sqrt", "√"}, {"cbrt", "∛"}, {"findroot", "√"}, {"infinity", "∞"},
        {"inf", "∞"}, {"pi", "π"}
    };
    for (const auto& replacement : replacements)
        replaceMathToken(text, replacement.first, replacement.second);

    const char* superscriptDigits[] = {"⁰", "¹", "²", "³", "⁴", "⁵", "⁶", "⁷", "⁸", "⁹"};
    std::string formatted;
    formatted.reserve(text.size());
    for (std::size_t index = 0; index < text.size(); ++index) {
        const char ch = text[index];
        if (ch == '^') {
            std::size_t end = index + 1;
            bool negativeExponent = false;
            if (end < text.size() && (text[end] == '+' || text[end] == '-')) {
                negativeExponent = text[end] == '-';
                ++end;
            }
            const std::size_t digitsStart = end;
            while (end < text.size() && std::isdigit(static_cast<unsigned char>(text[end]))) ++end;
            if (end > digitsStart) {
                if (negativeExponent) formatted += "⁻";
                for (std::size_t digit = digitsStart; digit < end; ++digit)
                    formatted += superscriptDigits[text[digit] - '0'];
                index = end - 1;
                continue;
            }
        }
        if (ch == '*') {
            formatted += "×";
        } else if (ch == '<' && index + 1 < text.size() && text[index + 1] == '=') {
            formatted += "≤";
            ++index;
        } else if (ch == '>' && index + 1 < text.size() && text[index + 1] == '=') {
            formatted += "≥";
            ++index;
        } else if (ch == '!' && index + 1 < text.size() && text[index + 1] == '=') {
            formatted += "≠";
            ++index;
        } else if (ch == '-' && (index == 0 || text[index - 1] == '(' || text[index - 1] == ' ')) {
            formatted += "−";
        } else {
            formatted += ch;
        }
    }
    return formatted;
}

static bool parsePreviewCall(const char* buffer, std::string& name,
                            std::vector<std::string>& arguments, bool& complete) {
    const std::string input(buffer ? buffer : "");
    std::size_t cursor = 0;
    while (cursor < input.size() && std::isspace(static_cast<unsigned char>(input[cursor]))) ++cursor;
    const std::size_t nameStart = cursor;
    while (cursor < input.size() &&
           (std::isalpha(static_cast<unsigned char>(input[cursor])) || input[cursor] == '_')) ++cursor;
    if (cursor == nameStart) return false;

    name = input.substr(nameStart, cursor - nameStart);
    std::transform(name.begin(), name.end(), name.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    while (cursor < input.size() && std::isspace(static_cast<unsigned char>(input[cursor]))) ++cursor;
    if (cursor >= input.size() || input[cursor] != '(') return false;

    arguments.clear();
    complete = false;
    std::size_t argumentStart = cursor + 1;
    int depth = 1;
    for (cursor = argumentStart; cursor < input.size(); ++cursor) {
        if (input[cursor] == '(') {
            ++depth;
        } else if (input[cursor] == ')') {
            if (--depth == 0) {
                arguments.push_back(trimPreviewText(input.substr(argumentStart, cursor - argumentStart)));
                for (std::size_t tail = cursor + 1; tail < input.size(); ++tail)
                    if (!std::isspace(static_cast<unsigned char>(input[tail]))) return false;
                complete = true;
                return true;
            }
        } else if (input[cursor] == ',' && depth == 1) {
            arguments.push_back(trimPreviewText(input.substr(argumentStart, cursor - argumentStart)));
            argumentStart = cursor + 1;
        }
    }

    arguments.push_back(trimPreviewText(input.substr(argumentStart)));
    return true;
}

static MathPreviewModel buildMathPreview(const char* buffer) {
    MathPreviewModel model;
    std::string name;
    std::vector<std::string> arguments;
    bool complete = false;
    if (!parsePreviewCall(buffer, name, arguments, complete)) return model;

    const bool isIntegral = name == "integral" || name == "int";
    const bool isLimit = name == "limit" || name == "lim";
    const bool isDerivative = name == "derivative" || name == "deriv" || name == "diff";
    const bool isSummation = name == "sum" || name == "sigma";
    const bool isProduct = name == "product";
    const bool isGenericCalculus = name == "findroot" || name == "root_find" ||
                                   name == "solve" || name == "ode" || name == "ode2";
    if (!isIntegral && !isLimit && !isDerivative && !isSummation && !isProduct &&
        !isGenericCalculus) return model;

    auto parseArgument = [&](std::size_t index) -> std::shared_ptr<Vektorix::ASTNode> {
        if (index >= arguments.size() || arguments[index].empty())
            return Vektorix::ASTNode::makePlaceholder("");
        std::string argument = arguments[index];
        std::string normalized = argument;
        std::transform(normalized.begin(), normalized.end(), normalized.begin(), [](unsigned char ch) {
            return static_cast<char>(std::tolower(ch));
        });
        if (normalized == "inf" || normalized == "infinity")
            return Vektorix::ASTNode::makeVar("∞");
        try {
            return Vektorix::Parser::parse(argument);
        } catch (const std::exception&) {
            return complete ? nullptr : Vektorix::ASTNode::makePlaceholder("");
        }
    };

    if (isIntegral) {
        if (arguments.size() > 4) return model;
        model.kind = MathPreviewKind::Integral;
        model.expression = parseArgument(0);
        model.variable = Vektorix::ASTNode::makeVar("x");
        if (arguments.size() == 1 && complete) {
            model.lower = Vektorix::ASTNode::makeNumber(0.0);
            model.upper = Vektorix::ASTNode::makeNumber(1.0);
        } else if (arguments.size() == 2) {
            model.variable = parseArgument(1);
        } else if (arguments.size() == 3) {
            model.lower = parseArgument(1);
            model.upper = parseArgument(2);
        } else if (arguments.size() == 4) {
            model.variable = parseArgument(1);
            model.lower = parseArgument(2);
            model.upper = parseArgument(3);
        }
    } else if (isLimit || isDerivative) {
        if (arguments.size() > 3) return model;
        model.kind = isLimit ? MathPreviewKind::Limit : MathPreviewKind::Derivative;
        model.expression = parseArgument(0);
        if (isDerivative && model.expression)
            model.expression = Vektorix::ASTNode::makeParentheses(model.expression);
        model.variable = Vektorix::ASTNode::makeVar("x");
        if (arguments.size() == 2) {
            model.point = parseArgument(1);
        } else if (arguments.size() >= 3) {
            model.variable = parseArgument(1);
            model.point = parseArgument(2);
        } else {
            model.point = Vektorix::ASTNode::makePlaceholder("");
        }
    } else if (isSummation || isProduct) {
        if (arguments.size() > 4) return model;
        model.kind = isSummation ? MathPreviewKind::Summation : MathPreviewKind::Product;
        model.expression = parseArgument(0);
        std::shared_ptr<Vektorix::ASTNode> lower;
        std::shared_ptr<Vektorix::ASTNode> variable = Vektorix::ASTNode::makeVar("k");
        if (arguments.size() >= 4) {
            variable = parseArgument(1);
            lower = parseArgument(2);
            model.upper = parseArgument(3);
        } else {
            lower = parseArgument(1);
            model.upper = parseArgument(2);
        }
        model.lower = Vektorix::ASTNode::makeBinary("=", variable, lower);
    } else {
        model.kind = MathPreviewKind::FunctionCall;
        model.functionName = name;
        for (std::size_t index = 0; index < arguments.size(); ++index) {
            auto node = parseArgument(index);
            if (!node) return MathPreviewModel{};
            model.arguments.push_back(std::move(node));
        }
    }

    const bool needsVariable = model.kind == MathPreviewKind::Integral ||
                               model.kind == MathPreviewKind::Limit ||
                               model.kind == MathPreviewKind::Derivative;
    if (model.kind != MathPreviewKind::FunctionCall &&
        (!model.expression || (needsVariable && !model.variable) ||
         ((model.kind == MathPreviewKind::Limit || model.kind == MathPreviewKind::Derivative) && !model.point) ||
         ((model.kind == MathPreviewKind::Summation || model.kind == MathPreviewKind::Product) &&
          (!model.lower || !model.upper)))) return MathPreviewModel{};
    return model;
}

// ============================================================
// Domain Coloring 4D — evaluasi kompleks berbasis AST
// ============================================================

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

static void complexToRgba(std::complex<double> w, int scheme,
                          unsigned char* out) {
    const double re = w.real(), im = w.imag();
    if (!std::isfinite(re) || !std::isfinite(im)) {
        out[0] = out[1] = out[2] = 0; out[3] = 255; return;
    }
    const double mag = std::abs(w);
    const double arg = std::atan2(im, re);
    const double pi  = std::numbers::pi_v<double>;
    double hue = (arg + pi) / (2.0 * pi);
    double sat = 1.0;
    double val;
    if (scheme == 0) {
        val = (mag < 1e-15) ? 0.0
              : 0.55 + 0.45 * std::tanh(std::log2(mag) * 0.35);
    } else {
        val = 1.0 - std::exp(-mag);
        sat = 0.55 + 0.45 * std::min(1.0, mag);
    }
    const double h6 = hue * 6.0;
    const int    i  = (int)h6;
    const double f  = h6 - i;
    const double p  = val * (1 - sat);
    const double q  = val * (1 - sat * f);
    const double t  = val * (1 - sat * (1 - f));
    double r = 0, g = 0, b = 0;
    switch (((i % 6) + 6) % 6) {
        case 0: r = val; g = t;   b = p;   break;
        case 1: r = q;   g = val; b = p;   break;
        case 2: r = p;   g = val; b = t;   break;
        case 3: r = p;   g = q;   b = val; break;
        case 4: r = t;   g = p;   b = val; break;
        case 5: r = val; g = p;   b = q;   break;
    }
    out[0] = (unsigned char)std::clamp(r * 255.0, 0.0, 255.0);
    out[1] = (unsigned char)std::clamp(g * 255.0, 0.0, 255.0);
    out[2] = (unsigned char)std::clamp(b * 255.0, 0.0, 255.0);
    out[3] = 255;
}

struct DomainPixels {
    int N = 0;
    int scheme = 0;
    std::string error;
    std::vector<unsigned char> rgba;
};

static DomainPixels computeDomainPixels(
        Vektorix::ComplexExpressionEngine::ParsedComplexExpr parsed,
        double cx, double cy, double sx, double sy, int N, int scheme) {
    DomainPixels out;
    out.N = N;
    out.scheme = scheme;
    out.rgba.resize((std::size_t)N * N * 4);
    std::string firstError;
    const double inv = 1.0 / static_cast<double>(N - 1);
    for (int py = 0; py < N; ++py) {
        // py = 0 di atas → bagian imajiner positif (orientasi matematika)
        const double imag = cy + (0.5 - (double)py * inv) * sy;
        for (int px = 0; px < N; ++px) {
            const double real = cx + ((double)px * inv - 0.5) * sx;
            auto r = Vektorix::ComplexExpressionEngine::evaluateAt(
                parsed, {real, imag});
            if (!r.success && firstError.empty()) firstError = r.errorMessage;
            complexToRgba(r.success ? r.value
                                    : std::complex<double>{
                                          std::numeric_limits<double>::quiet_NaN(),
                                          std::numeric_limits<double>::quiet_NaN()},
                          scheme, &out.rgba[((std::size_t)py * N + px) * 4]);
        }
    }
    out.error = firstError;
    return out;
}

static void uploadDomainTexture(GLuint& tex, int N,
                                const std::vector<unsigned char>& px) {
    if (tex == 0) glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, N, N, 0, GL_RGBA,
                 GL_UNSIGNED_BYTE, px.data());
}

#ifdef _WIN32
#include <windows.h>
#endif

static std::filesystem::path getExecutableDir() {
#ifdef _WIN32
    char buf[MAX_PATH];
    DWORD len = GetModuleFileNameA(nullptr, buf, MAX_PATH);
    if (len > 0 && len < MAX_PATH) {
        return std::filesystem::path(buf).parent_path();
    }
#endif
    return std::filesystem::current_path();
}

int main() {
    if (!glfwInit()) return 1;

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(1360, 820, "Vektorix - Scientific Calculator", nullptr, nullptr);
    if (!window) {
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);
    glfwSetWindowSizeLimits(window, 900, 600, GLFW_DONT_CARE, GLFW_DONT_CARE);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImPlot::CreateContext();
    ImPlot3D::CreateContext();

    ImGuiIO& initIO = ImGui::GetIO();
    float contentScaleX = 1.0f;
    float contentScaleY = 1.0f;
    glfwGetWindowContentScale(window, &contentScaleX, &contentScaleY);
    float dpiScale = std::max(contentScaleX, contentScaleY);
    if (!std::isfinite(dpiScale) || dpiScale < 0.5f) dpiScale = 1.0f;
    const std::vector<float> zoomFontSizes = {
        12.0f, 14.0f, 16.0f, 18.0f, 20.0f, 22.0f, 24.0f, 26.0f, 28.0f, 30.0f, 32.0f, 34.0f, 36.0f, 40.0f, 44.0f, 48.0f, 54.0f, 60.0f
    };
    ImFontGlyphRangesBuilder glyphRangesBuilder;
    glyphRangesBuilder.AddRanges(initIO.Fonts->GetGlyphRangesDefault());
    glyphRangesBuilder.AddChar(0x00D7); glyphRangesBuilder.AddChar(0x00F7);
    glyphRangesBuilder.AddChar(0x03C0); glyphRangesBuilder.AddChar(0x2190);
    glyphRangesBuilder.AddChar(0x2192); glyphRangesBuilder.AddChar(0x221A);
    glyphRangesBuilder.AddChar(0x221B); glyphRangesBuilder.AddChar(0x2248);
    glyphRangesBuilder.AddChar(0x2260); glyphRangesBuilder.AddChar(0x2264);
    glyphRangesBuilder.AddChar(0x2265);
    glyphRangesBuilder.AddChar(0x2212); glyphRangesBuilder.AddChar(0x222B);
    glyphRangesBuilder.AddChar(0x03A3); glyphRangesBuilder.AddChar(0x03BB);
    glyphRangesBuilder.AddChar(0x221E);
    for (ImWchar codepoint = 0x2070; codepoint <= 0x2079; ++codepoint)
        glyphRangesBuilder.AddChar(codepoint);
    glyphRangesBuilder.AddChar(0x207A); glyphRangesBuilder.AddChar(0x207B);
    ImVector<ImWchar> uiGlyphRanges;
    glyphRangesBuilder.BuildRanges(&uiGlyphRanges);
    std::vector<ImFont*> zoomFonts;
    const char* uiFontPath = "C:/Windows/Fonts/segoeui.ttf";
    
    auto rebuildZoomFonts = [&](float scale) {
        initIO.Fonts->Clear();
        zoomFonts.clear();
        for (float fontSize : zoomFontSizes) {
            ImFont* font = nullptr;
            if (std::filesystem::exists(uiFontPath)) {
                ImFontConfig config;
                config.OversampleH = 3;
                config.OversampleV = 2;
                config.PixelSnapH = false;
                font = initIO.Fonts->AddFontFromFileTTF(
                    uiFontPath, fontSize * scale, &config, uiGlyphRanges.Data);
            }
            if (!font) {
                ImFontConfig config;
                config.SizePixels = fontSize * scale;
                config.OversampleH = 3;
                config.OversampleV = 2;
                config.PixelSnapH = false;
                font = initIO.Fonts->AddFontDefault(&config);
            }
            zoomFonts.push_back(font);
        }
    };
    rebuildZoomFonts(dpiScale);
    constexpr int defaultZoomIndex = 3;
    constexpr int maxZoomIndex = 13;
    int zoomIndex = defaultZoomIndex;
    int appliedZoomIndex = defaultZoomIndex;
    initIO.FontDefault = zoomFonts[defaultZoomIndex];
    initIO.FontGlobalScale = 1.0f / dpiScale;

    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 5.0f; style.ChildRounding = 4.0f;
    style.FrameRounding = 2.0f; style.PopupRounding = 5.0f;
    style.ScrollbarRounding = 6.0f;
    style.ItemSpacing = ImVec2(6.0f, 6.0f);
    style.FramePadding = ImVec2(6.0f, 6.0f);

    style.Colors[ImGuiCol_WindowBg]         = ImVec4(0.105f, 0.105f, 0.105f, 1.0f);
    style.Colors[ImGuiCol_ChildBg]          = ImVec4(0.135f, 0.135f, 0.135f, 1.0f);
    style.Colors[ImGuiCol_FrameBg]          = ImVec4(0.205f, 0.205f, 0.205f, 1.0f);
    style.Colors[ImGuiCol_FrameBgHovered]   = ImVec4(0.270f, 0.270f, 0.270f, 1.0f);
    style.Colors[ImGuiCol_FrameBgActive]    = ImVec4(0.315f, 0.315f, 0.315f, 1.0f);
    style.Colors[ImGuiCol_Button]           = ImVec4(0.235f, 0.235f, 0.235f, 1.0f);
    style.Colors[ImGuiCol_ButtonHovered]    = ImVec4(0.325f, 0.325f, 0.325f, 1.0f);
    style.Colors[ImGuiCol_ButtonActive]     = ImVec4(0.390f, 0.390f, 0.390f, 1.0f);
    style.Colors[ImGuiCol_Header]           = ImVec4(0.255f, 0.255f, 0.255f, 1.0f);
    style.Colors[ImGuiCol_HeaderHovered]    = ImVec4(0.335f, 0.335f, 0.335f, 1.0f);
    style.Colors[ImGuiCol_HeaderActive]     = ImVec4(0.390f, 0.390f, 0.390f, 1.0f);
    style.Colors[ImGuiCol_Tab]              = ImVec4(0.165f, 0.165f, 0.165f, 1.0f);
    style.Colors[ImGuiCol_TabHovered]       = ImVec4(0.305f, 0.305f, 0.305f, 1.0f);
    style.Colors[ImGuiCol_TabActive]        = ImVec4(0.265f, 0.265f, 0.265f, 1.0f);
    style.Colors[ImGuiCol_Border]           = ImVec4(0.300f, 0.300f, 0.300f, 0.5f);
    style.Colors[ImGuiCol_Separator]        = ImVec4(0.300f, 0.300f, 0.300f, 0.9f);
    style.Colors[ImGuiCol_Text]             = ImVec4(0.930f, 0.930f, 0.930f, 1.0f);
    style.Colors[ImGuiCol_TextDisabled]     = ImVec4(0.620f, 0.620f, 0.620f, 1.0f);
    const ImGuiStyle baseStyle = style;

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    Vektorix::Solver solver;
    solver.constants["M"] = 0.0;
    Vektorix::KeyMapper keyMapper;
    Vektorix::TI84Tab activeTab = Vektorix::TI84Tab::CALC_MAIN;
    const auto assetsDir = getExecutableDir() / "assets" / "config";
    if (!std::filesystem::exists(assetsDir / "keybindings.json")) {
        std::filesystem::create_directories(assetsDir);
        keyMapper.initDefaults();
        keyMapper.saveToFile((assetsDir / "keybindings.json").string());
    }
    keyMapper.loadFromFile((assetsDir / "keybindings.json").string());

    static std::vector<Vektorix::CalcHistory::Entry> calcMainHistory;
    const std::string historyPath = (assetsDir / "history.txt").string();
    calcMainHistory = Vektorix::CalcHistory::loadFromFile(historyPath);

    char inputBuf[1024] = "";
    int cursorPos = (int)std::strlen(inputBuf);

    char yFuncs[3][256] = { "sin(2 * x) * exp(-0.12 * x^2)", "0.2 * x^2 - 2", "cos(x)" };
    bool yEnabled[3] = {true, true, false};
    double traceX = 1.0;
    char tableFuncBuf[256] = "x^2";
    double tableStart = -5.0; double tableStep = 0.5; int tableRowCount = 21;

    char calcFuncBuf[256] = "x^3 - 3*x + 2";
    double derivPointX = 2.0; double intLowerA = 0.0; double intUpperB = 3.0;
    Vektorix::SolveResult calcResult;
    bool calcResultCalculated = false;
    std::string tableError;
    std::vector<Vektorix::FunctionTableRow> tableRows;

    Vektorix::SolveResult lastResult;
    std::filesystem::path selectedImagePath;
    Vektorix::RgbaImage selectedImage;
    GLuint selectedImageTexture = 0;
    std::string imageLoadError, ocrText, ocrError;
    bool ocrTextTruncated = false;
    char ocrCorrectionBuf[8192] = {};
    char problemExpressionBuf[512] = {};
    char seriesVariableBuf[32] = "k";
    std::vector<Vektorix::NumberedProblem> detectedProblems;
    int selectedProblemIndex = -1;
    int ocrOperation = 0;
    double ocrPoint = 0.0; double photonWavelengthNm = 532.0;
    double ocrLower = 0.0; double ocrUpper = 1.0;
    int ocrSeriesStart = 1; int ocrSeriesEnd = 20;
    bool reciprocalSeriesResult = false;
    double rootLower = 1.0; double rootUpper = 2.0;
    double odeFirstCoefficient = 4.0; double odeSecondCoefficient = 5.0;
    double odeForcingCoefficient = 1.0; double odeForcingExponent = -2.0;
    double odeInitialY = 1.0; double odeInitialDerivative = 0.0;
    Vektorix::SolveResult ocrSolveResult;
    std::string ocrSymbolicOutput, complexOutput;
    
    Eigen::Matrix3d matrixInputA;
    Eigen::Matrix3d matrixInputB;
    Eigen::Vector3d matrixVectorB = Eigen::Vector3d::Zero();
    Eigen::Matrix3d matrixOutput = Eigen::Matrix3d::Zero();
    Eigen::Vector3d vectorOutput = Eigen::Vector3d::Zero();
    std::string matrixOutputLabel, matrixError, vectorOutputLabel;
    bool matrixOutputIsScalar = false;
    bool vectorOutputIsActive = false;
    matrixInputA << 1, 2, -1, 0, 3,  4, 2, -2, 5;
    matrixInputB << 3, -1,  2, 1,  0, -2, 4,  1,  3;

    std::future<Vektorix::OcrResult> ocrTask;
    bool ocrRunning = false;
    std::shared_ptr<Vektorix::ASTNode> liveAST = nullptr;
    bool degreeMode = false; bool showKeypad = true;
    bool hyperbolicMode = false; bool showKeySettings = false;
    double calcMemory = 0.0; bool calcMemorySet = false;
    std::string memoryError;
    float resultPaneHeight = -1.0f;
    float expressionPaneHeight = 180.0f;
    float mathPreviewHeight = 84.0f;
    bool showSigmaWindow = false; bool showUnitManager = false;
    char sigmaExpressionBuf[256] = "k^2"; char sigmaVariableBuf[32] = "k";
    int sigmaStart = 1; int sigmaEnd = 10;
    double sigmaValue = 0.0; bool sigmaCalculated = false;
    std::string sigmaError;
    
    enum class CalculusTemplateOperation { Limit, Derivative, Integral };
    CalculusTemplateOperation calculusTemplateOperation = CalculusTemplateOperation::Integral;
    char limitExpressionBuf[256] = "", limitPointBuf[64] = "";
    char derivativeExpressionBuf[256] = "", derivativePointBuf[64] = "";
    char integralExpressionBuf[256] = "", integralLowerBuf[64] = "", integralUpperBuf[64] = "";
    char rootDegreeTemplateBuf[64] = "3", rootRadicandTemplateBuf[256] = "";
    std::string lastResultExpression;
    int rebindingIndex = -1;
    
    struct InputCursorState {
        int position = 0;
        int* externalPosition = nullptr;
        bool applyPosition = false;
        bool refocus = false;
    } inputCursor;
    inputCursor.position = cursorPos;
    inputCursor.externalPosition = &cursorPos;

    struct DomainColoringState {
        char expression[256]   = "sin(z)";
        double centerX         = 0.0;
        double centerY         = 0.0;
        double spanX           = 8.0;
        double spanY           = 6.0;
        int    resolutionIdx   = 1;     // 0=128, 1=256, 2=512
        int    colorScheme     = 0;     // 0=phase, 1=magnitude
        GLuint texture         = 0;
        int    lastN           = 0;
        bool   needsUpdate     = true;
        bool   computing       = false;
        bool   dragging        = false;
        Vektorix::ComplexExpressionEngine::ParsedComplexExpr parsed;
        bool   parsedValid     = false;
        std::future<DomainPixels> future;
        std::string error;
    };
    DomainColoringState dc4d;

    struct Surface3DState {
        char expression[256] = "4 * cos(sqrt(x^2 + y^2) + a)";
        char parameterName[16] = "a";
        double paramValue = 0.0;
        double paramMin = -10.0;
        double paramMax = 10.0;
        float range = 10.0f;
        int resolution = 48;
        bool animate = false;
        float animSpeed = 1.0f;
        bool needsUpdate = true;
        bool needsFit = true;
        float zMin = -1.0f;
        float zMax = 1.0f;
        std::vector<float> xData;
        std::vector<float> yData;
        std::vector<float> zData;
        std::string error;
    };
    Surface3DState surf3d;

    // Bangun ulang mesh z = f(x, y) memakai AST yang sudah ada.
    // Parameter keempat (default "a") ikut masuk sebagai variabel.
    auto rebuildSurface3D = [&]() {
        surf3d.error.clear();
        surf3d.xData.clear();
        surf3d.yData.clear();
        surf3d.zData.clear();
        try {
            const auto ast = Vektorix::Parser::parse(std::string(surf3d.expression));
            const int N = std::clamp(surf3d.resolution, 4, 120);
            const double range = std::clamp((double)surf3d.range, 0.1, 100.0);
            const std::string paramName(surf3d.parameterName);

            std::unordered_map<std::string, double> variables;
            variables["x"] = 0.0;
            variables["y"] = 0.0;
            if (!paramName.empty()) variables[paramName] = surf3d.paramValue;

            const int total = N * N;
            surf3d.xData.reserve(total);
            surf3d.yData.reserve(total);
            surf3d.zData.reserve(total);
            std::vector<double> raw;
            raw.reserve(total);

            int successCount = 0;
            std::string firstError;
            for (int iy = 0; iy < N; ++iy) {
                const double y = -range + 2.0 * range * iy / (N - 1);
                for (int ix = 0; ix < N; ++ix) {
                    const double x = -range + 2.0 * range * ix / (N - 1);
                    variables["x"] = x;
                    variables["y"] = y;
                    if (!paramName.empty()) variables[paramName] = surf3d.paramValue;

                    const auto result = solver.evaluate(ast, degreeMode, variables);
                    if (result.success) {
                        raw.push_back(result.finalValue);
                        ++successCount;
                    } else {
                        if (firstError.empty()) firstError = result.errorMessage;
                        raw.push_back(std::nan(""));
                    }
                    surf3d.xData.push_back((float)x);
                    surf3d.yData.push_back((float)y);
                }
            }

            if (successCount == 0) {
                surf3d.error = firstError.empty()
                    ? "No points could be evaluated."
                    : firstError;
                surf3d.xData.clear();
                surf3d.yData.clear();
                return;
            }

            // Batas z robust: buang 2% ekstrem agar asimtot tidak
            // menghancurkan skala seluruh permukaan.
            std::vector<double> finite;
            finite.reserve(successCount);
            for (double value : raw)
                if (std::isfinite(value)) finite.push_back(value);
            std::sort(finite.begin(), finite.end());
            auto percentile = [&](double p) {
                const double pos = p * (double)(finite.size() - 1);
                return finite[(std::size_t)std::llround(pos)];
            };
            double lo = percentile(0.02);
            double hi = percentile(0.98);
            if (!(hi > lo)) {
                const double middle = (lo + hi) * 0.5;
                lo = middle - 1.0;
                hi = middle + 1.0;
            }
            const double pad = (hi - lo) * 0.05;
            lo -= pad;
            hi += pad;

            for (double value : raw) {
                double z = value;
                if (std::isnan(z)) z = 0.0;
                else if (z < lo) z = lo;
                else if (z > hi) z = hi;
                surf3d.zData.push_back((float)z);
            }
            surf3d.zMin = (float)lo;
            surf3d.zMax = (float)hi;
        } catch (const std::exception& error) {
            surf3d.error = error.what();
            surf3d.xData.clear();
            surf3d.yData.clear();
            surf3d.zData.clear();
        }
    };

    auto runCalculation = [&]() {
        if (inputBuf[0] == '\0') {
            liveAST = nullptr; lastResult = Vektorix::SolveResult{}; lastResultExpression.clear();
            return;
        }
        lastResultExpression = inputBuf;
        
        // 1) Coba evaluasi kalkulus (integral, limit, turunan, sum, findroot, ode)
        if (Vektorix::CalculusInputEngine::tryEvaluate(inputBuf, solver, degreeMode, lastResult)) {
            liveAST = nullptr;
            if (lastResult.success) solver.constants["Ans"] = lastResult.finalValue;
            return;
        }
        
        // 2) Heuristik: jika mengandung unit imajiner 'i' standalone, coba sebagai ekspresi kompleks
        {
            std::string raw(inputBuf);
            bool mightBeComplex = false;
            for (std::size_t ci = 0; ci < raw.size(); ++ci) {
                if ((raw[ci] == 'i' || raw[ci] == 'I') &&
                    (ci == 0 || !std::isalpha(static_cast<unsigned char>(raw[ci-1]))) &&
                    (ci + 1 >= raw.size() || !std::isalpha(static_cast<unsigned char>(raw[ci+1])))) {
                    mightBeComplex = true; break;
                }
            }
            if (mightBeComplex) {
                auto complexResult = Vektorix::ComplexExpressionEngine::evaluate(raw);
                if (complexResult.success) {
                    liveAST = nullptr;
                    const double re = complexResult.value.real();
                    const double im = complexResult.value.imag();
                    
                    lastResult.success = true;
                    lastResult.finalValue = re;
                    lastResult.isTextResult = true;
                    solver.constants["Ans"] = re;

                    // Format bilangan kompleks a + bi yang elegan
                    std::ostringstream oss;
                    oss << std::setprecision(10);
                    if (std::abs(re) > 1e-12 || std::abs(im) < 1e-12) {
                        oss << re;
                        if (im > 1e-12) oss << " + " << im << "i";
                        else if (im < -1e-12) oss << " - " << (-im) << "i";
                    } else {
                        if (std::abs(im - 1.0) < 1e-12) oss << "i";
                        else if (std::abs(im + 1.0) < 1e-12) oss << "-i";
                        else oss << im << "i";
                    }
                    lastResult.textValue = oss.str();

                    // Systematic step-by-step breakdown
                    lastResult.steps.clear();
                    lastResult.steps.push_back("Complex expression: " + std::string(inputBuf));
                    lastResult.steps.push_back("Cartesian form z = a + bi:");
                    lastResult.steps.push_back("  - Real part (Re) = " + std::to_string(re));
                    lastResult.steps.push_back("  - Imaginary part (Im) = " + std::to_string(im));
                    
                    const double modulus = std::abs(complexResult.value);
                    const double phase = std::arg(complexResult.value);
                    const double phaseDeg = phase * 180.0 / 3.14159265358979323846;
                    std::ostringstream polarOss;
                    polarOss << std::setprecision(8) << "|z| (Modulus) = " << modulus 
                             << ", arg(z) (Phase) = " << phase << " rad (" << phaseDeg << "°)";
                    lastResult.steps.push_back("Polar form: " + polarOss.str());
                    return;
                }
            }
        }
        
        // 3) Parser + Solver standar
        try {
            liveAST = Vektorix::Parser::parse(inputBuf);
            lastResult = solver.evaluate(liveAST, degreeMode);
            if (lastResult.success) solver.constants["Ans"] = lastResult.finalValue;
        } catch (const std::exception& e) {
            lastResult.success = false; lastResult.errorMessage = e.what(); lastResult.steps.clear();
        }
    };
    
    auto evaluateTemplateValue = [&](const char* expression, const char* fieldName) {
        if (expression[0] == '\0') throw std::runtime_error(std::string("Please enter ") + fieldName + ".");
        const auto ast = Vektorix::Parser::parse(expression);
        const auto result = solver.evaluate(ast, degreeMode);
        if (!result.success) throw std::runtime_error(result.errorMessage);
        if (!std::isfinite(result.finalValue)) throw std::runtime_error(std::string(fieldName) + " must be a finite real value.");
        return result.finalValue;
    };
    
    auto runCalculusTemplate = [&]() {
        try {
            if (calculusTemplateOperation == CalculusTemplateOperation::Limit) {
                if (limitExpressionBuf[0] == '\0') throw std::runtime_error("Enter function f(x) for limit.");
                const double point = evaluateTemplateValue(limitPointBuf, "limit point");
                lastResultExpression = "lim (x -> " + std::string(limitPointBuf) + ") " + limitExpressionBuf;
                lastResult = Vektorix::LimitEngine::evaluate(limitExpressionBuf, point, solver);
            } else if (calculusTemplateOperation == CalculusTemplateOperation::Derivative) {
                if (derivativeExpressionBuf[0] == '\0') throw std::runtime_error("Enter function f(x) for derivative.");
                const double point = evaluateTemplateValue(derivativePointBuf, "derivative point");
                lastResultExpression = "d/dx (" + std::string(derivativeExpressionBuf) + ") at x = " + derivativePointBuf;
                lastResult = Vektorix::CalculusEngine::derivativeAt(derivativeExpressionBuf, point, solver, degreeMode);
            } else {
                if (integralExpressionBuf[0] == '\0') throw std::runtime_error("Enter function f(x) for integral.");
                const double lower = evaluateTemplateValue(integralLowerBuf, "lower bound");
                const double upper = evaluateTemplateValue(integralUpperBuf, "upper bound");
                lastResultExpression = "integral from " + std::string(integralLowerBuf) + " to " + integralUpperBuf + " (" + integralExpressionBuf + ") dx";
                lastResult = Vektorix::CalculusEngine::definiteIntegral(integralExpressionBuf, lower, upper, solver, degreeMode);
            }
            if (lastResult.success) solver.constants["Ans"] = lastResult.finalValue;
        } catch (const std::exception& error) {
            lastResultExpression = "Calculus"; lastResult.success = false;
            lastResult.errorMessage = error.what(); lastResult.steps.clear();
        }
    };

    auto prepareDetectedProblem = [&](int index) {
        if (index < 0 || index >= static_cast<int>(detectedProblems.size())) return;
        const auto& problem = detectedProblems[index];
        const std::string kind = Vektorix::ProblemDetector::classify(problem.text);
        std::string expression = Vektorix::MathTextNormalizer::normalize(problem.text);
        if (kind == "factorial_sum") { expression = "1/fact(n)"; ocrOperation = 10; seriesVariableBuf[0] = 'n'; seriesVariableBuf[1] = '\0'; ocrSeriesStart = 0; ocrSeriesEnd = 20; reciprocalSeriesResult = true; }
        else if (kind == "limit") ocrOperation = 1;
        else if (kind == "improper_integral") ocrOperation = 4;
        else if (kind == "series") ocrOperation = 5;
        else if (kind == "finite_series") { ocrOperation = 10; seriesVariableBuf[0] = 'n'; seriesVariableBuf[1] = '\0'; ocrSeriesStart = 1; ocrSeriesEnd = 1000; reciprocalSeriesResult = false; }
        else if (kind == "differential_equation") ocrOperation = 6;
        else if (kind == "derivative") ocrOperation = 7;
        else if (kind == "integral") ocrOperation = 2;
        else if (kind == "integral_indefinite") ocrOperation = 3;
        else if (kind == "complex") ocrOperation = 8;
        else if (kind == "photon_energy") ocrOperation = 9;
        else if (kind == "root" || kind == "equation") ocrOperation = 11;
        else ocrOperation = 0;
        std::strncpy(problemExpressionBuf, expression.c_str(), sizeof(problemExpressionBuf) - 1);
        ocrSolveResult = Vektorix::SolveResult{}; ocrSolveResult.success = false;
        ocrSymbolicOutput.clear(); complexOutput.clear();
    };
    
    runCalculation();

    // --- Command Palette state ---
    static bool showCommandPalette = false;
    static char commandSearch[128] = "";
    static int commandSelectedIndex = 0;
    static int pendingElecCalc = -1;

    struct CommandItem { std::string name; std::string category; Vektorix::TI84Tab tab; int calcIndex; };
    static std::vector<CommandItem> allCommands;
    if (allCommands.empty()) {
        allCommands.push_back({"Calculator", "Tab", Vektorix::TI84Tab::CALC_MAIN, -1});
        allCommands.push_back({"Graph & Plotting", "Tab", Vektorix::TI84Tab::GRAPH_Y_EDITOR, -1});
        allCommands.push_back({"Complex 4D Domain Coloring", "Tab", Vektorix::TI84Tab::COMPLEX_4D, -1});
        allCommands.push_back({"3D Surface Plot", "Tab", Vektorix::TI84Tab::GRAPH_3D, -1});
        allCommands.push_back({"Electrical Engineering", "Tab", Vektorix::TI84Tab::ELECTRICAL_PHYSICS, -1});
        allCommands.push_back({"Matrix 3x3", "Tab", Vektorix::TI84Tab::MATRIX_SOLVER, -1});
        allCommands.push_back({"Embedded & Binary", "Tab", Vektorix::TI84Tab::EMBEDDED_QALCULATE, -1});
        allCommands.push_back({"Function Table", "Tab", Vektorix::TI84Tab::FUNCTION_TABLE, -1});
        allCommands.push_back({"Image OCR", "Tab", Vektorix::TI84Tab::IMAGE_OCR, -1});
        const auto& cpSpecs = Vektorix::ElectricalCalc::calculatorSpecs();
        for (int i = 0; i < (int)cpSpecs.size(); ++i) {
            allCommands.push_back({ cpSpecs[i].name, "Electrical: " + std::string(cpSpecs[i].group),
                                   Vektorix::TI84Tab::ELECTRICAL_PHYSICS, i });
        }
    }

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        ImGuiIO& io = ImGui::GetIO();
        
        float currentScaleX = 1.0f; float currentScaleY = 1.0f;
        glfwGetWindowContentScale(window, &currentScaleX, &currentScaleY);
        float currentDpiScale = std::max(currentScaleX, currentScaleY);
        if (!std::isfinite(currentDpiScale) || currentDpiScale < 0.5f) currentDpiScale = 1.0f;
        
        if (std::abs(currentDpiScale - dpiScale) > 0.05f) {
            ImGui_ImplOpenGL3_DestroyFontsTexture();
            dpiScale = currentDpiScale;
            rebuildZoomFonts(dpiScale);
            initIO.FontDefault = zoomFonts[appliedZoomIndex];
            initIO.FontGlobalScale = 1.0f / dpiScale;
        }
        
        if ((io.KeyCtrl || io.KeySuper) && io.MouseWheel != 0.0f) {
            zoomIndex = std::clamp(zoomIndex + (io.MouseWheel > 0.0f ? 1 : -1), 0, maxZoomIndex);
        }
        if (zoomIndex != appliedZoomIndex) {
            initIO.FontDefault = zoomFonts[zoomIndex];
            style = baseStyle; style.ScaleAllSizes(zoomFontSizes[zoomIndex] / 18.0f);
            appliedZoomIndex = zoomIndex;
        }

        ImGui_ImplOpenGL3_NewFrame(); ImGui_ImplGlfw_NewFrame(); ImGui::NewFrame();

        // Command Palette trigger (Ctrl+K / Ctrl+P)
        ImGuiIO& _io = ImGui::GetIO();
        if (_io.KeyCtrl && (ImGui::IsKeyPressed(ImGuiKey_K) || ImGui::IsKeyPressed(ImGuiKey_P))) {
            showCommandPalette = true;
            commandSearch[0] = '\0';
            commandSelectedIndex = 0;
        }

        // Jika drag kanvas 4D terputus (Alt+Tab, lepas mouse di jendela lain),
        // pulihkan state agar tab tidak terus merender resolusi rendah.
        if (dc4d.dragging && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            dc4d.dragging = false;
            dc4d.needsUpdate = true;
        }

        const float uiScale = zoomFontSizes[appliedZoomIndex] / 18.0f;
        const MathPreviewModel mathPreview = buildMathPreview(inputBuf);

        try {
            liveAST = nullptr;
            if (std::strlen(inputBuf) > 0 && mathPreview.kind == MathPreviewKind::None)
                liveAST = Vektorix::Parser::parse(inputBuf);
        } catch (...) {
            liveAST = nullptr;
        }

        if (rebindingIndex == -1) {
            if (const auto* triggered = keyMapper.pollTriggeredAction()) {
                if (!triggered->insertText.empty()) {
                    int back = (triggered->insertText.back() == ')') ? 1 : 0;
                    Vektorix::TI84Keypad::insertAtCursor(inputBuf, sizeof(inputBuf), cursorPos, triggered->insertText, back);
                    inputCursor.position = cursorPos; inputCursor.applyPosition = true; inputCursor.refocus = true;
                } else if (triggered->action == Vektorix::CalcAction::EVALUATE_EXPR) {
                    runCalculation();
                } else if (triggered->action == Vektorix::CalcAction::CLEAR_INPUT) {
                    inputBuf[0] = '\0'; cursorPos = 0; inputCursor.position = 0; inputCursor.applyPosition = true; inputCursor.refocus = true;
                    liveAST = nullptr; lastResult = Vektorix::SolveResult{}; lastResultExpression.clear();
                } else if (triggered->action == Vektorix::CalcAction::TOGGLE_KEYPAD) {
                    showKeypad = !showKeypad;
                }
            }
        }

        ImGuiViewport* vp = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(vp->WorkPos); ImGui::SetNextWindowSize(vp->WorkSize);
        ImGui::Begin("VektorixWorkspace", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove);

        auto modeButton = [&](const char* label, Vektorix::TI84Tab mode) {
            bool isCurrent = (activeTab == mode);
            if (isCurrent) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.45f, 0.65f, 1.0f));
            if (ImGui::Button(label)) activeTab = mode;
            if (isCurrent) ImGui::PopStyleColor();
        };

        // Top Navigation Bar: clean, uncluttered, laptop-friendly
        modeButton("Calculator", Vektorix::TI84Tab::CALC_MAIN); ImGui::SameLine();
        modeButton("Graph", Vektorix::TI84Tab::GRAPH_Y_EDITOR); ImGui::SameLine();
        modeButton("Electrical", Vektorix::TI84Tab::ELECTRICAL_PHYSICS); ImGui::SameLine();
        modeButton("Embedded", Vektorix::TI84Tab::EMBEDDED_QALCULATE); ImGui::SameLine();
        if (ImGui::Button("More")) ImGui::OpenPopup("ExtraToolsPopup");
        if (ImGui::BeginPopup("ExtraToolsPopup")) {
            if (ImGui::MenuItem("Matrix 3x3")) activeTab = Vektorix::TI84Tab::MATRIX_SOLVER;
            if (ImGui::MenuItem("Function Table")) activeTab = Vektorix::TI84Tab::FUNCTION_TABLE;
            if (ImGui::MenuItem("3D Surface Plot")) activeTab = Vektorix::TI84Tab::GRAPH_3D;
            if (ImGui::MenuItem("Complex 4D Domain Coloring")) activeTab = Vektorix::TI84Tab::COMPLEX_4D;
            if (ImGui::MenuItem("Image OCR")) activeTab = Vektorix::TI84Tab::IMAGE_OCR;
            ImGui::Separator();
            if (ImGui::MenuItem("Unit Reference")) showUnitManager = true;
            if (ImGui::MenuItem("Keyboard Shortcuts")) showKeySettings = true;
            if (ImGui::MenuItem("Command Palette (Ctrl+K)")) { showCommandPalette = true; commandSearch[0] = '\0'; commandSelectedIndex = 0; }
            ImGui::EndPopup();
        }
        
        char zoomLabel[16]; std::snprintf(zoomLabel, sizeof(zoomLabel), "%d%%", static_cast<int>(std::lround(zoomFontSizes[zoomIndex] * 100.0f / 18.0f)));
        const float rightControlsW = 240.0f * uiScale;
        const float rightStartX = std::max(ImGui::GetItemRectMax().x + 12.0f * uiScale, ImGui::GetWindowWidth() - rightControlsW);
        ImGui::SameLine(rightStartX);
        if (ImGui::Button(degreeMode ? "DEG" : "RAD")) degreeMode = !degreeMode;
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Angle unit (Degrees / Radians)");
        ImGui::SameLine();
        if (ImGui::Button("Keypad")) showKeypad = !showKeypad;
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Show/Hide Keypad (Ctrl+B)");
        ImGui::SameLine();
        if (ImGui::Button("-##ZoomOut")) zoomIndex = std::max(zoomIndex - 1, 0);
        ImGui::SameLine();
        if (ImGui::Button(zoomLabel)) zoomIndex = defaultZoomIndex;
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Reset zoom to 100%% (Ctrl+Scroll)");
        ImGui::SameLine();
        if (ImGui::Button("+##ZoomIn")) zoomIndex = std::min(zoomIndex + 1, maxZoomIndex);
        ImGui::Separator();

        if (activeTab == Vektorix::TI84Tab::CALC_MAIN) {
            ImGui::BeginChild("CalculatorPage", ImVec2(0, 0), false);
            const float pageHeight = ImGui::GetContentRegionAvail().y;
            const float splitterHeight = 6.0f * uiScale;
            const float minKeypadHeight = showKeypad ? 200.0f * uiScale : 0.0f;
            const float preferredKeypadHeight = showKeypad ? 300.0f * uiScale : 0.0f;
            
            if (resultPaneHeight < 0.0f) {
                resultPaneHeight = std::max(100.0f * uiScale, pageHeight - expressionPaneHeight * uiScale - preferredKeypadHeight - splitterHeight * (showKeypad ? 2.0f : 1.0f));
            }
            const float maxResultHeight = std::max(100.0f * uiScale, pageHeight - expressionPaneHeight * uiScale - minKeypadHeight - splitterHeight * (showKeypad ? 2.0f : 1.0f));
            resultPaneHeight = std::clamp(resultPaneHeight, 100.0f * uiScale, maxResultHeight);
            float expressionHeight = std::clamp(expressionPaneHeight * uiScale, 96.0f * uiScale, 360.0f * uiScale);
            const float keypadPanelHeight = showKeypad ? std::max(0.0f, pageHeight - resultPaneHeight - expressionHeight - splitterHeight * 2.0f) : 0.0f;

            auto horizontalSplitter = [&](const char* id, float& value, float minimum, float maximum) {
                ImGui::InvisibleButton(id, ImVec2(-1.0f, splitterHeight));
                const bool hovered = ImGui::IsItemHovered(); const bool active = ImGui::IsItemActive();
                if (hovered || active) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
                if (hovered) ImGui::SetTooltip("Drag to resize panel");
                if (active) value = std::clamp(value + ImGui::GetIO().MouseDelta.y, minimum, maximum);
                const ImVec2 min = ImGui::GetItemRectMin(); const ImVec2 max = ImGui::GetItemRectMax();
                const ImU32 color = active ? IM_COL32(190, 190, 190, 255) : (hovered ? IM_COL32(145, 145, 145, 255) : IM_COL32(95, 95, 95, 220));
                const ImVec2 center((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f);
                ImDrawList* drawList = ImGui::GetWindowDrawList();
                drawList->AddLine(ImVec2(min.x + 8.0f * uiScale, center.y),
                                  ImVec2(max.x - 8.0f * uiScale, center.y), color, 1.5f * uiScale);
                drawList->AddRectFilled(ImVec2(center.x - 18.0f * uiScale, center.y - 1.5f * uiScale),
                                        ImVec2(center.x + 18.0f * uiScale, center.y + 1.5f * uiScale),
                                        hovered || active ? IM_COL32(120, 190, 235, 255)
                                                          : IM_COL32(120, 130, 140, 230),
                                        2.0f * uiScale);
            };

            ImGui::BeginChild("CalculationDisplay", ImVec2(0, resultPaneHeight), true);
            if (!lastResultExpression.empty()) {
                ImGui::TextDisabled("EXPRESSION");
                const std::string formattedExpression = formatMathNotation(lastResultExpression);
                ImGui::TextWrapped("%s", formattedExpression.c_str());
                ImGui::Separator();
                if (lastResult.success) {
                    ImGui::TextDisabled("RESULT");
                    const float desiredResultFont = zoomFontSizes[appliedZoomIndex] * 1.6f;
                    const auto resultFont = std::lower_bound(zoomFontSizes.begin(), zoomFontSizes.end(), desiredResultFont);
                    const int resultFontIndex = static_cast<int>(std::min(resultFont - zoomFontSizes.begin(), static_cast<std::ptrdiff_t>(zoomFonts.size() - 1)));
                    std::string resultCopyStr;
                    ImGui::PushFont(zoomFonts[resultFontIndex]);
                    if (lastResult.isTextResult && !lastResult.textValue.empty()) {
                        const std::string formattedResult = formatMathNotation(lastResult.textValue);
                        resultCopyStr = lastResult.textValue;
                        ImGui::TextColored(ImVec4(0.85f, 0.95f, 1.0f, 1.0f), "%s", formattedResult.c_str());
                    } else {
                        std::ostringstream resOss; resOss << std::setprecision(12) << lastResult.finalValue;
                        resultCopyStr = resOss.str();
                        ImGui::TextColored(ImVec4(0.92f, 0.92f, 0.92f, 1.0f), "%.12g", lastResult.finalValue);
                    }
                    ImGui::PopFont();
                    ImGui::SameLine();
                    static double mainCopyUntil = -1.0;
                    if (ImGui::SmallButton("Copy")) {
                        ImGui::SetClipboardText(resultCopyStr.c_str());
                        mainCopyUntil = ImGui::GetTime() + 1.5;
                    }
                    if (ImGui::GetTime() < mainCopyUntil) {
                        ImGui::SameLine();
                        ImGui::TextColored(ImVec4(0.35f, 0.90f, 0.55f, 1.0f), "Copied!");
                    }
                    if (!lastResult.steps.empty() && ImGui::CollapsingHeader("Steps")) {
                        for (size_t i = 0; i < lastResult.steps.size(); ++i) {
                            const std::string formattedStep = formatMathNotation(lastResult.steps[i]);
                            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.82f, 0.87f, 0.92f, 1.0f));
                            ImGui::TextWrapped("%zu. %s", i + 1, formattedStep.c_str());
                            ImGui::PopStyleColor();
                        }
                    }
                } else if (!lastResult.errorMessage.empty()) {
                    ImGui::TextColored(ImVec4(0.95f, 0.48f, 0.45f, 1.0f), "%s", lastResult.errorMessage.c_str());
                }
            } else {
                ImGui::TextDisabled("Type a math expression below and press Enter (e.g., 2+3*4, integral(x^2, 0, 1), (3-2i)*(1+i)).");
            }
            if (!calcMainHistory.empty() && ImGui::CollapsingHeader("History")) {
                static char histSearch[64] = "";
                ImGui::SetNextItemWidth(220.0f * uiScale);
                ImGui::InputTextWithHint("##histSearch", "Search history...", histSearch, sizeof(histSearch));
                ImGui::SameLine();
                if (ImGui::SmallButton("Clear History")) {
                    calcMainHistory.clear();
                    Vektorix::CalcHistory::saveToFile(historyPath, calcMainHistory);
                }
                std::string searchLower = histSearch;
                std::transform(searchLower.begin(), searchLower.end(), searchLower.begin(), ::tolower);
                int histIdx = 0;
                for (auto it = calcMainHistory.rbegin(); it != calcMainHistory.rend(); ++it, ++histIdx) {
                    if (!searchLower.empty()) {
                        std::string exprLower = it->expression;
                        std::transform(exprLower.begin(), exprLower.end(), exprLower.begin(), ::tolower);
                        if (exprLower.find(searchLower) == std::string::npos) continue;
                    }
                    ImGui::PushID(histIdx);
                    ImGui::Text("%s", it->expression.c_str());
                    ImGui::SameLine();
                    ImGui::TextColored(ImVec4(0.2f, 0.9f, 0.5f, 1.0f), "= %s", it->result.c_str());
                    ImGui::SameLine();
                    if (ImGui::SmallButton("Load")) {
                        std::strncpy(inputBuf, it->expression.c_str(), sizeof(inputBuf) - 1);
                        inputBuf[sizeof(inputBuf) - 1] = '\0';
                        cursorPos = (int)std::strlen(inputBuf);
                        inputCursor.position = cursorPos;
                        inputCursor.applyPosition = true;
                        inputCursor.refocus = true;
                    }
                    ImGui::PopID();
                }
            }
            ImGui::EndChild();
            horizontalSplitter("##ResultSplitter", resultPaneHeight, 100.0f * uiScale, maxResultHeight);

            auto cursorCallback = [](ImGuiInputTextCallbackData* data) -> int {
                auto* state = static_cast<InputCursorState*>(data->UserData);
                if (state->applyPosition) {
                    state->position = std::clamp(state->position, 0, data->BufTextLen);
                    data->CursorPos = state->position; data->SelectionStart = state->position; data->SelectionEnd = state->position;
                    state->applyPosition = false;
                } else state->position = data->CursorPos;
                *state->externalPosition = state->position;
                return 0;
            };
            
            ImGui::BeginChild("ExpressionPanel", ImVec2(0, expressionHeight), true);
            ImGui::TextDisabled("Expression  |  Enter: Calculate  |  Tab: Next ? Slot  |  Ctrl+K: Commands");
            
            static bool initialInputFocus = true;
            if (initialInputFocus && !showCommandPalette) {
                inputCursor.refocus = true;
                initialInputFocus = false;
            }
            if (inputCursor.refocus) { ImGui::SetKeyboardFocusHere(); inputCursor.refocus = false; }
            
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(12.0f * uiScale, 8.0f * uiScale));
            const float previewAvailableHeight = std::max(
                1.0f, ImGui::GetContentRegionAvail().y - 36.0f * uiScale -
                splitterHeight - ImGui::GetStyle().ItemSpacing.y * 2.0f);
            const float minPreviewHeight = std::min(40.0f * uiScale, previewAvailableHeight);
            float previewHeight = std::clamp(mathPreviewHeight * uiScale,
                                             minPreviewHeight, previewAvailableHeight);
            ImGui::BeginChild("MathPreview", ImVec2(-1.0f, previewHeight), true);
            
            // Render visual math display dengan slot interaktif ala Symbolab
            std::vector<Vektorix::MathSlotRect> mathSlots;
            int slotCounter = 0;
            int activeSlotIdx = -1;
            
            // Search apakah kursor sedang menunjuk salah satu slot '?'
            std::string curText(inputBuf);
            std::vector<int> qmarkIndices;
            for (size_t ci = 0; ci < curText.size(); ++ci) {
                if (curText[ci] == '?') qmarkIndices.push_back(static_cast<int>(ci));
            }
            for (size_t si = 0; si < qmarkIndices.size(); ++si) {
                if (cursorPos == qmarkIndices[si] || cursorPos == qmarkIndices[si] + 1) {
                    activeSlotIdx = static_cast<int>(si);
                    break;
                }
            }

            if (mathPreview.kind != MathPreviewKind::None) {
                const float previewFont = std::clamp(zoomFontSizes[appliedZoomIndex] * 1.35f, 18.0f, 50.0f);
                ImVec2 previewSize;
                if (mathPreview.kind == MathPreviewKind::Integral) {
                    previewSize = Vektorix::MathPrintRenderer::measureBoundedOperator(
                        mathPreview.expression, mathPreview.lower, mathPreview.upper,
                        mathPreview.variable, "∫", true, previewFont);
                } else if (mathPreview.kind == MathPreviewKind::Summation ||
                           mathPreview.kind == MathPreviewKind::Product) {
                    previewSize = Vektorix::MathPrintRenderer::measureBoundedOperator(
                        mathPreview.expression, mathPreview.lower, mathPreview.upper,
                        nullptr, mathPreview.kind == MathPreviewKind::Summation ? "Σ" : "Π",
                        false, previewFont);
                } else if (mathPreview.kind == MathPreviewKind::Limit) {
                    previewSize = Vektorix::MathPrintRenderer::measureLimit(
                        mathPreview.expression, mathPreview.variable, mathPreview.point, previewFont);
                } else if (mathPreview.kind == MathPreviewKind::Derivative) {
                    previewSize = Vektorix::MathPrintRenderer::measureDerivative(
                        mathPreview.expression, mathPreview.variable, mathPreview.point, previewFont);
                } else {
                    previewSize = Vektorix::MathPrintRenderer::measureFunctionCall(
                        mathPreview.functionName, mathPreview.arguments, previewFont);
                }
                const ImVec2 previewPos = ImGui::GetCursorScreenPos();
                const ImVec2 drawOrigin(previewPos.x + 18.0f * uiScale,
                                        previewPos.y + std::max(4.0f, (previewHeight - previewSize.y) * 0.5f));
                if (mathPreview.kind == MathPreviewKind::Integral) {
                    Vektorix::MathPrintRenderer::drawBoundedOperator(
                        ImGui::GetWindowDrawList(), "∫", mathPreview.expression,
                        mathPreview.lower, mathPreview.upper, mathPreview.variable, true,
                        drawOrigin, previewFont, IM_COL32(240, 245, 255, 255),
                        slotCounter, activeSlotIdx, &mathSlots);
                } else if (mathPreview.kind == MathPreviewKind::Summation ||
                           mathPreview.kind == MathPreviewKind::Product) {
                    Vektorix::MathPrintRenderer::drawBoundedOperator(
                        ImGui::GetWindowDrawList(),
                        mathPreview.kind == MathPreviewKind::Summation ? "Σ" : "Π",
                        mathPreview.expression, mathPreview.lower, mathPreview.upper,
                        nullptr, false, drawOrigin, previewFont, IM_COL32(240, 245, 255, 255),
                        slotCounter, activeSlotIdx, &mathSlots);
                } else if (mathPreview.kind == MathPreviewKind::Limit) {
                    Vektorix::MathPrintRenderer::drawLimit(
                        ImGui::GetWindowDrawList(), mathPreview.expression,
                        mathPreview.variable, mathPreview.point, drawOrigin, previewFont,
                        IM_COL32(240, 245, 255, 255), slotCounter, activeSlotIdx, &mathSlots);
                } else if (mathPreview.kind == MathPreviewKind::Derivative) {
                    Vektorix::MathPrintRenderer::drawDerivative(
                        ImGui::GetWindowDrawList(), mathPreview.expression,
                        mathPreview.variable, mathPreview.point, drawOrigin, previewFont,
                        IM_COL32(240, 245, 255, 255), slotCounter, activeSlotIdx, &mathSlots);
                } else {
                    Vektorix::MathPrintRenderer::drawFunctionCall(
                        ImGui::GetWindowDrawList(), mathPreview.functionName,
                        mathPreview.arguments, drawOrigin, previewFont,
                        IM_COL32(240, 245, 255, 255), slotCounter, activeSlotIdx, &mathSlots);
                }
            } else if (liveAST) {
                float previewFont = std::clamp(zoomFontSizes[appliedZoomIndex] * 1.35f, 18.0f, 50.0f);
                const float previewAvailW = ImGui::GetContentRegionAvail().x;
                ImVec2 previewSize = Vektorix::MathPrintRenderer::measureNode(liveAST, previewFont);
                if (previewSize.y > previewHeight - 8.0f || previewSize.x > previewAvailW - 28.0f) {
                    const float scaleY = (previewHeight - 8.0f) / std::max(1.0f, previewSize.y);
                    const float scaleX = (previewAvailW - 28.0f) / std::max(1.0f, previewSize.x);
                    const float fitScale = std::min(scaleX, scaleY);
                    previewFont = std::clamp(previewFont * fitScale, 11.0f, previewFont);
                    previewSize = Vektorix::MathPrintRenderer::measureNode(liveAST, previewFont);
                }
                const ImVec2 previewPos = ImGui::GetCursorScreenPos();
                const ImVec2 drawOrigin(previewPos.x + 18.0f * uiScale,
                                       previewPos.y + std::max(4.0f, (previewHeight - previewSize.y) * 0.5f));
                
                Vektorix::MathPrintRenderer::drawNode(ImGui::GetWindowDrawList(), liveAST,
                    drawOrigin, previewFont, IM_COL32(240, 245, 255, 255),
                    slotCounter, activeSlotIdx, &mathSlots);
            } else if (inputBuf[0] != '\0') {
                const std::string preview = formatMathNotation(inputBuf);
                ImGui::TextColored(ImVec4(0.75f, 0.85f, 1.0f, 1.0f), "%s", preview.c_str());
            } else {
                ImGui::TextDisabled("Interactive formula preview: type on keyboard or click keypad symbols");
            }
            if (ImGui::IsMouseClicked(0) && ImGui::IsWindowHovered()) {
                const ImVec2 mouseP = ImGui::GetMousePos();
                for (std::size_t si = 0; si < mathSlots.size(); ++si) {
                    if (mouseP.x >= mathSlots[si].minPos.x && mouseP.x <= mathSlots[si].maxPos.x &&
                        mouseP.y >= mathSlots[si].minPos.y && mouseP.y <= mathSlots[si].maxPos.y) {
                        if (si < qmarkIndices.size()) {
                            cursorPos = qmarkIndices[si];
                            inputCursor.position = cursorPos;
                            inputCursor.applyPosition = true;
                            inputCursor.refocus = true;
                        }
                        break;
                    }
                }
            }
            ImGui::EndChild();
            horizontalSplitter("##MathPreviewSplitter", previewHeight,
                               minPreviewHeight, previewAvailableHeight);
            mathPreviewHeight = previewHeight / uiScale;
            ImGui::Spacing();
            const float inputHeight = std::max(36.0f * uiScale, ImGui::GetContentRegionAvail().y - ImGui::GetStyle().ItemSpacing.y);
            ImGui::BeginGroup();
            float goButtonWidth = 96.0f * uiScale;
            ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x - goButtonWidth - ImGui::GetStyle().ItemSpacing.x);

            auto recordHistory = [&]() {
                if (!lastResult.success) return;
                std::ostringstream oss;
                oss << std::setprecision(12) << lastResult.finalValue;
                std::string rtext = (lastResult.isTextResult && !lastResult.textValue.empty())
                    ? lastResult.textValue : oss.str();
                Vektorix::CalcHistory::Entry he;
                he.expression = std::string(inputBuf);
                he.result = rtext;
                {
                    std::time_t t = std::time(nullptr);
                    char buf[32];
                    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", std::localtime(&t));
                    he.timestamp = buf;
                }
                calcMainHistory.push_back(he);
                if (calcMainHistory.size() > 50) calcMainHistory.erase(calcMainHistory.begin());
                Vektorix::CalcHistory::saveToFile(historyPath, calcMainHistory);
            };
            
            if (ImGui::InputTextMultiline("##rawInput", inputBuf, sizeof(inputBuf), ImVec2(-1.0f, inputHeight),
                                          ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CallbackAlways, cursorCallback, &inputCursor)) {
                runCalculation();
                recordHistory();
                inputCursor.refocus = true;
            }
            if (ImGui::IsItemActive() && !qmarkIndices.empty() && ImGui::IsKeyPressed(ImGuiKey_Tab)) {
                const bool shift = ImGui::GetIO().KeyShift;
                int target = qmarkIndices.front();
                if (!shift) {
                    for (int idx : qmarkIndices) {
                        if (idx > cursorPos) { target = idx; break; }
                    }
                } else {
                    target = qmarkIndices.back();
                    for (auto rit = qmarkIndices.rbegin(); rit != qmarkIndices.rend(); ++rit) {
                        if (*rit < cursorPos) { target = *rit; break; }
                    }
                }
                cursorPos = target;
                inputCursor.position = cursorPos;
                inputCursor.applyPosition = true;
            }
            ImGui::PopItemWidth();
            ImGui::SameLine();
            
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.52f, 0.40f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.24f, 0.62f, 0.48f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.14f, 0.44f, 0.34f, 1.0f));
            ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.0f);
            if (ImGui::Button("Calculate", ImVec2(goButtonWidth, inputHeight))) {
                runCalculation();
                recordHistory();
                inputCursor.refocus = true;
            }
            ImGui::PopStyleVar(); ImGui::PopStyleColor(3);
            ImGui::EndGroup();
            ImGui::PopStyleVar();
            ImGui::EndChild();

            bool triggerEval = false; bool triggerClear = false; bool keypadChangedInput = false; bool openCalculusComposer = false;
            if (showKeypad) {
                const float maxExpressionHeight = std::max(96.0f * uiScale, pageHeight - resultPaneHeight - minKeypadHeight - splitterHeight * 2.0f);
                horizontalSplitter("##InputKeypadSplitter", expressionHeight, 96.0f * uiScale, std::min(360.0f * uiScale, maxExpressionHeight));
                expressionPaneHeight = expressionHeight / uiScale;
                ImGui::BeginChild("KeypadPanel", ImVec2(0, keypadPanelHeight), true);
            }
            const float keypadWidth = ImGui::GetContentRegionAvail().x;
            auto insertKeyToken = [&](const char* token, int cursorBackOffset = 0) {
                std::string current(inputBuf);
                if (cursorPos < 0 || cursorPos > static_cast<int>(current.size()))
                    cursorPos = static_cast<int>(current.size());

                std::string insertion(token ? token : "");
                if (!insertion.empty() && insertion.find('?') == std::string::npos &&
                    cursorPos < static_cast<int>(current.size()) &&
                    current[cursorPos] == '?') {
                    current.replace(cursorPos, 1, insertion);
                    const size_t nextSlot = current.find('?', cursorPos + insertion.size());
                    cursorPos = nextSlot == std::string::npos
                        ? static_cast<int>(cursorPos + insertion.size())
                        : static_cast<int>(nextSlot);
                } else {
                    const int insertStart = cursorPos;
                    current.insert(cursorPos, insertion);
                    if (current.size() < sizeof(inputBuf)) {
                        std::strncpy(inputBuf, current.c_str(), sizeof(inputBuf) - 1);
                        inputBuf[sizeof(inputBuf) - 1] = '\0';
                        const size_t firstSlot = insertion.find('?');
                        if (firstSlot != std::string::npos)
                            cursorPos = insertStart + static_cast<int>(firstSlot);
                        else
                            cursorPos += static_cast<int>(insertion.size()) - cursorBackOffset;
                    }
                }
                if (current.size() < sizeof(inputBuf)) {
                    std::strncpy(inputBuf, current.c_str(), sizeof(inputBuf) - 1);
                    inputBuf[sizeof(inputBuf) - 1] = '\0';
                }
                keypadChangedInput = true;
            };
            
            if (showKeypad) {
                struct KeyOption { const char* label; const char* token; int cursorBack; };
                ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(2.0f * uiScale, 2.0f * uiScale));
                ImGui::PushStyleColor(ImGuiCol_Tab, ImVec4(0.20f, 0.20f, 0.22f, 1.0f));
                ImGui::PushStyleColor(ImGuiCol_TabHovered, ImVec4(0.30f, 0.30f, 0.35f, 1.0f));
                ImGui::PushStyleColor(ImGuiCol_TabActive, ImVec4(0.25f, 0.35f, 0.45f, 1.0f));

                auto DrawKey = [&](const char* label, const char* token, int cursorBack,
                                   bool hasOptions, std::initializer_list<KeyOption> options,
                                   int action = 0, CalculusTemplateOperation calcOp = CalculusTemplateOperation::Integral, int colorType = 0) {
                    ImGui::PushID(label);
                    if (colorType == 1) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.45f, 0.25f, 0.25f, 1.0f));
                    else if (colorType == 2) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.25f, 0.35f, 0.45f, 1.0f));
                    else if (colorType == 3) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.45f, 0.35f, 1.0f));
                    
                    ImVec2 cellSize = ImGui::GetContentRegionAvail();
                    cellSize.y = std::min(cellSize.y, 38.0f * uiScale);
                    const bool needsResult = (action == 8 || action == 11);
                    if (needsResult && !lastResult.success) ImGui::BeginDisabled();
                    float arrowWidth = hasOptions ? 16.0f * uiScale : 0.0f;
                    
                    if (ImGui::Button(label, ImVec2(cellSize.x, cellSize.y))) {
                        if (action == 1) { cursorPos = std::max(0, cursorPos - 1); inputCursor.position = cursorPos; inputCursor.applyPosition = true; inputCursor.refocus = true; }
                        else if (action == 2) { cursorPos = std::min(static_cast<int>(std::strlen(inputBuf)), cursorPos + 1); inputCursor.position = cursorPos; inputCursor.applyPosition = true; inputCursor.refocus = true; }
                        else if (action == 3) { Vektorix::TI84Keypad::backspaceAtCursor(inputBuf, cursorPos); keypadChangedInput = true; }
                        else if (action == 4) { inputBuf[0] = '\0'; cursorPos = 0; triggerClear = true; }
                        else if (action == 5) { triggerEval = true; }
                        else if (action == 6) { hyperbolicMode = !hyperbolicMode; }
                        else if (action == 7) { calculusTemplateOperation = calcOp; openCalculusComposer = true; }
                        else if (action == 8) { if (lastResult.success) { calcMemory = lastResult.finalValue; calcMemorySet = true; solver.constants["M"] = calcMemory; memoryError.clear(); } }
                        else if (action == 9) { calcMemory = 0.0; calcMemorySet = false; solver.constants["M"] = 0.0; memoryError.clear(); }
                        else if (action == 10) { char value[64]; std::snprintf(value, sizeof(value), "%.12g", calcMemorySet ? calcMemory : 0.0); insertKeyToken(value); }
                        else if (action == 11) { if (lastResult.success) { calcMemory += lastResult.finalValue; calcMemorySet = true; solver.constants["M"] = calcMemory; memoryError.clear(); } }
                        else if (token && token[0] != '\0') { insertKeyToken(token, cursorBack); }
                    }
                    
                    if (hasOptions) {
                        ImDrawList* draw_list = ImGui::GetWindowDrawList();
                        ImVec2 p = ImGui::GetItemRectMin(); ImVec2 size = ImGui::GetItemRectSize();
                        float triSize = 4.0f * uiScale; float pad = 4.0f * uiScale;
                        ImGui::SetCursorScreenPos(ImVec2(p.x + size.x - arrowWidth, p.y + size.y - arrowWidth));
                        if (ImGui::InvisibleButton("##dropdown", ImVec2(arrowWidth, arrowWidth))) ImGui::OpenPopup("KeyOptions");
                        draw_list->AddTriangleFilled(ImVec2(p.x + size.x - triSize - pad, p.y + size.y - triSize - pad), ImVec2(p.x + size.x - pad, p.y + size.y - triSize - pad), ImVec2(p.x + size.x - triSize - pad, p.y + size.y - pad), IM_COL32(200, 200, 200, 255));
                        if (ImGui::BeginPopup("KeyOptions")) {
                            for (const KeyOption& option : options) { if (ImGui::MenuItem(option.label)) insertKeyToken(option.token, option.cursorBack); }
                            ImGui::EndPopup();
                        }
                        ImGui::SetCursorScreenPos(p);
                    }
                    if (needsResult && !lastResult.success) ImGui::EndDisabled();
                    if (colorType != 0) ImGui::PopStyleColor();
                    ImGui::PopID();
                };

                if (ImGui::BeginTabBar("KeypadTabs", ImGuiTabBarFlags_None)) {
                    if (ImGui::BeginTabItem("Basic")) {
                        if (ImGui::BeginTable("GridBasic", 8, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX)) {
                            ImGui::TableNextRow();
                            ImGui::TableSetColumnIndex(0); DrawKey("7", "7", 0, false, {}); ImGui::TableSetColumnIndex(1); DrawKey("8", "8", 0, false, {});
                            ImGui::TableSetColumnIndex(2); DrawKey("9", "9", 0, false, {}); ImGui::TableSetColumnIndex(3); DrawKey("÷", "/", 0, false, {}, 0, CalculusTemplateOperation::Integral, 2);
                            ImGui::TableSetColumnIndex(4); DrawKey("DEL", nullptr, 0, false, {}, 3, CalculusTemplateOperation::Integral, 1); ImGui::TableSetColumnIndex(5); DrawKey("C", nullptr, 0, false, {}, 4, CalculusTemplateOperation::Integral, 1);
                            ImGui::TableSetColumnIndex(6); DrawKey("(", "(", 0, false, {}); ImGui::TableSetColumnIndex(7); DrawKey(")", ")", 0, false, {});
                            ImGui::TableNextRow();
                            ImGui::TableSetColumnIndex(0); DrawKey("4", "4", 0, false, {}); ImGui::TableSetColumnIndex(1); DrawKey("5", "5", 0, false, {});
                            ImGui::TableSetColumnIndex(2); DrawKey("6", "6", 0, false, {}); ImGui::TableSetColumnIndex(3); DrawKey("×", "*", 0, false, {}, 0, CalculusTemplateOperation::Integral, 2);
                            ImGui::TableSetColumnIndex(4); DrawKey("x", "x", 0, false, {}); ImGui::TableSetColumnIndex(5); DrawKey("y", "y", 0, false, {});
                            ImGui::TableSetColumnIndex(6); DrawKey(",", ",", 0, false, {}); ImGui::TableSetColumnIndex(7); DrawKey("=", nullptr, 0, false, {}, 5, CalculusTemplateOperation::Integral, 3);
                            ImGui::TableNextRow();
                            ImGui::TableSetColumnIndex(0); DrawKey("1", "1", 0, false, {}); ImGui::TableSetColumnIndex(1); DrawKey("2", "2", 0, false, {});
                            ImGui::TableSetColumnIndex(2); DrawKey("3", "3", 0, false, {}); ImGui::TableSetColumnIndex(3); DrawKey("-", "-", 0, false, {}, 0, CalculusTemplateOperation::Integral, 2);
                            ImGui::TableSetColumnIndex(4); DrawKey("x^2", "^2", 0, false, {}); ImGui::TableSetColumnIndex(5); DrawKey("x^□", "(?)^?", 1, false, {});
                            ImGui::TableSetColumnIndex(6); DrawKey("√□", "sqrt(?)", 1, false, {}); ImGui::TableSetColumnIndex(7); DrawKey("□/□", "?/?", 2, false, {});
                            ImGui::TableNextRow();
                            ImGui::TableSetColumnIndex(0); DrawKey("0", "0", 0, false, {}); ImGui::TableSetColumnIndex(1); DrawKey(".", ".", 0, false, {});
                            ImGui::TableSetColumnIndex(2); DrawKey("+", "+", 0, false, {}, 0, CalculusTemplateOperation::Integral, 2); ImGui::TableSetColumnIndex(3); DrawKey("ANS", "Ans", 0, false, {});
                            ImGui::TableSetColumnIndex(4); DrawKey("π", "pi", 0, false, {}); ImGui::TableSetColumnIndex(5); DrawKey("e", "e", 0, false, {});
                            ImGui::TableSetColumnIndex(6); DrawKey("←", nullptr, 0, false, {}, 1); ImGui::TableSetColumnIndex(7); DrawKey("→", nullptr, 0, false, {}, 2);
                            ImGui::EndTable();
                        }
                        ImGui::EndTabItem();
                    }
                    if (ImGui::BeginTabItem("Trig")) {
                        if (ImGui::BeginTable("GridTrig", 6, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX)) {
                            ImGui::TableNextRow();
                            ImGui::TableSetColumnIndex(0); DrawKey("sin", "sin(?)", 0, false, {}); ImGui::TableSetColumnIndex(1); DrawKey("cos", "cos(?)", 0, false, {});
                            ImGui::TableSetColumnIndex(2); DrawKey("tan", "tan(?)", 0, false, {}); ImGui::TableSetColumnIndex(3); DrawKey("asin", "asin(?)", 0, false, {});
                            ImGui::TableSetColumnIndex(4); DrawKey("acos", "acos(?)", 0, false, {}); ImGui::TableSetColumnIndex(5); DrawKey("atan", "atan(?)", 0, false, {});
                            ImGui::TableNextRow();
                            ImGui::TableSetColumnIndex(0); DrawKey("sinh", "sinh(?)", 0, false, {}); ImGui::TableSetColumnIndex(1); DrawKey("cosh", "cosh(?)", 0, false, {});
                            ImGui::TableSetColumnIndex(2); DrawKey("tanh", "tanh(?)", 0, false, {}); ImGui::TableSetColumnIndex(3); DrawKey("asinh", "asinh(?)", 0, false, {});
                            ImGui::TableSetColumnIndex(4); DrawKey("acosh", "acosh(?)", 0, false, {}); ImGui::TableSetColumnIndex(5); DrawKey("atanh", "atanh(?)", 0, false, {});
                            ImGui::EndTable();
                        }
                        ImGui::EndTabItem();
                    }
                    if (ImGui::BeginTabItem("Calculus")) {
                        if (ImGui::BeginTable("GridCalc", 6, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX)) {
                            ImGui::TableNextRow();
                            ImGui::TableSetColumnIndex(0); DrawKey("∫", "integral(?, ?, ?)", 0, true, {{"Definite ∫_a^b", "integral(?, ?, ?)", 0}, {"Indefinite ∫", "integral(?, x)", 0}});
                            ImGui::TableSetColumnIndex(1); DrawKey("d/dx", "derivative(?, 1)", 0, true, {{"1st Derivative dy/dx", "derivative(?, 1)", 0}, {"2nd Derivative d^2y/dx^2", "derivative(derivative(?, x), 1)", 0}});
                            ImGui::TableSetColumnIndex(2); DrawKey("lim", "limit(?, 0)", 0, true, {{"x -> 0", "limit(?, 0)", 0}, {"x -> inf", "limit(?, inf)", 0}});
                            ImGui::TableSetColumnIndex(3); DrawKey("Σ", "sum(?, k, 1, 10)", 0, false, {});
                            ImGui::TableSetColumnIndex(4); DrawKey("Π", "product(?, k, 1, 5)", 0, false, {});
                            ImGui::TableSetColumnIndex(5); DrawKey("∞", "inf", 0, false, {});
                            ImGui::TableNextRow();
                            ImGui::TableSetColumnIndex(0); DrawKey("∫∫", "integral(integral(?, x), x)", 0, false, {});
                            ImGui::TableSetColumnIndex(1); DrawKey("∫∫∫", "integral(integral(integral(?, x), x), x)", 0, false, {});
                            ImGui::TableSetColumnIndex(2); DrawKey("d^2/dx^2", "derivative(derivative(?, x), 1)", 0, false, {});
                            ImGui::TableSetColumnIndex(3); DrawKey("|x|", "abs(?)", 0, false, {});
                            ImGui::TableSetColumnIndex(4); DrawKey("log", "log(?)", 0, false, {});
                            ImGui::TableSetColumnIndex(5); DrawKey("ln", "ln(?)", 0, false, {});
                            ImGui::EndTable();
                        }
                        ImGui::EndTabItem();
                    }
                    if (ImGui::BeginTabItem("Physics")) {
                        if (ImGui::BeginTable("GridFisika", 4, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX)) {
                            ImGui::TableNextRow();
                            ImGui::TableSetColumnIndex(0); DrawKey("h", "h", 0, false, {}); ImGui::TableSetColumnIndex(1); DrawKey("c", "c", 0, false, {});
                            ImGui::TableSetColumnIndex(2); DrawKey("qe", "qe", 0, false, {}); ImGui::TableSetColumnIndex(3); DrawKey("λ", "lambda", 0, false, {});
                            ImGui::TableNextRow();
                            ImGui::TableSetColumnIndex(0); DrawKey("hbar", "hbar", 0, false, {}); ImGui::TableSetColumnIndex(1); DrawKey("kb", "kb", 0, false, {});
                            ImGui::TableSetColumnIndex(2); DrawKey("NA", "6.02214076e23", 0, false, {}); ImGui::TableSetColumnIndex(3); DrawKey("R", "R", 0, false, {});
                            ImGui::EndTable();
                        }
                        ImGui::EndTabItem();
                    }
                    ImGui::EndTabBar();
                }
                ImGui::PopStyleColor(3); ImGui::PopStyleVar();

                // Modal Kalkulus
                if (openCalculusComposer) ImGui::OpenPopup("Calculus##CalculusComposer");
                ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
                ImGui::SetNextWindowSize(ImVec2(std::min(680.0f * uiScale, keypadWidth * 0.85f), 0.0f), ImGuiCond_Appearing);
                if (ImGui::BeginPopupModal("Calculus##CalculusComposer", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                    ImGui::TextDisabled("Numeric result; enter function and bounds.");
                    const float composerWidth = ImGui::GetContentRegionAvail().x;
                    const float modeWidth = (composerWidth - ImGui::GetStyle().ItemSpacing.x * 2.0f) / 3.0f;
                    if (ImGui::Button("Limit", ImVec2(modeWidth, 34.0f * uiScale))) calculusTemplateOperation = CalculusTemplateOperation::Limit;
                    ImGui::SameLine(); if (ImGui::Button("Derivative", ImVec2(modeWidth, 34.0f * uiScale))) calculusTemplateOperation = CalculusTemplateOperation::Derivative;
                    ImGui::SameLine(); if (ImGui::Button("Integral", ImVec2(modeWidth, 34.0f * uiScale))) calculusTemplateOperation = CalculusTemplateOperation::Integral;
                    ImGui::Spacing();
                    
                    if (calculusTemplateOperation == CalculusTemplateOperation::Limit) {
                        ImGui::TextUnformatted("lim"); ImGui::SameLine(); ImGui::TextDisabled("x →"); ImGui::SameLine();
                        ImGui::SetNextItemWidth(110.0f * uiScale); ImGui::InputTextWithHint("##limitPoint", "point a", limitPointBuf, sizeof(limitPointBuf));
                        ImGui::SameLine(); ImGui::SetNextItemWidth(std::max(220.0f * uiScale, composerWidth * 0.52f));
                        ImGui::InputTextWithHint("##limitExpression", "function f(x)", limitExpressionBuf, sizeof(limitExpressionBuf));
                    } else if (calculusTemplateOperation == CalculusTemplateOperation::Derivative) {
                        ImGui::TextUnformatted("d/dx"); ImGui::SameLine(); ImGui::SetNextItemWidth(std::max(220.0f * uiScale, composerWidth * 0.50f));
                        ImGui::InputTextWithHint("##derivativeExpression", "function f(x)", derivativeExpressionBuf, sizeof(derivativeExpressionBuf));
                        ImGui::SameLine(); ImGui::TextDisabled("x ="); ImGui::SameLine(); ImGui::SetNextItemWidth(110.0f * uiScale);
                        ImGui::InputTextWithHint("##derivativePoint", "point a", derivativePointBuf, sizeof(derivativePointBuf));
                    } else {
                        ImGui::TextUnformatted("∫"); ImGui::SameLine(); ImGui::BeginGroup();
                        ImGui::SetNextItemWidth(120.0f * uiScale); ImGui::InputTextWithHint("##integralUpper", "upper bound", integralUpperBuf, sizeof(integralUpperBuf));
                        ImGui::SetNextItemWidth(120.0f * uiScale); ImGui::InputTextWithHint("##integralLower", "lower bound", integralLowerBuf, sizeof(integralLowerBuf));
                        ImGui::EndGroup(); ImGui::SameLine(); ImGui::SetNextItemWidth(std::max(220.0f * uiScale, composerWidth * 0.52f));
                        ImGui::InputTextWithHint("##integralExpression", "function f(x)", integralExpressionBuf, sizeof(integralExpressionBuf));
                        ImGui::SameLine(); ImGui::TextUnformatted("dx");
                    }
                    ImGui::Spacing();
                    if (ImGui::Button("Calculate", ImVec2(130.0f * uiScale, 34.0f * uiScale))) {
                        runCalculusTemplate(); if (lastResult.success) ImGui::CloseCurrentPopup();
                    }
                    ImGui::SameLine(); if (ImGui::Button("Cancel", ImVec2(110.0f * uiScale, 34.0f * uiScale))) ImGui::CloseCurrentPopup();
                    if (!lastResult.success && lastResultExpression == "Calculus") ImGui::TextColored(ImVec4(0.95f, 0.48f, 0.45f, 1.0f), "%s", lastResult.errorMessage.c_str());
                    ImGui::EndPopup();
                }
                ImGui::EndChild();
            }

            if (keypadChangedInput) { inputCursor.position = cursorPos; inputCursor.applyPosition = true; inputCursor.refocus = true; }
            if (triggerEval) runCalculation();
            if (triggerClear) {
                liveAST = nullptr; lastResult = Vektorix::SolveResult{}; lastResultExpression.clear();
                cursorPos = 0; inputCursor.position = 0; inputCursor.applyPosition = true; inputCursor.refocus = true;
            }
            ImGui::EndChild();
        }

        // --- MATRIX SOLVER UPGRADE ---
        if (activeTab == Vektorix::TI84Tab::MATRIX_SOLVER) {
            ImGui::BeginChild("MatrixPanel", ImVec2(0, 0), true);
            ImGui::TextColored(ImVec4(0.20f, 0.85f, 0.75f, 1.0f), "3x3 Matrix Calculator");
            
            auto matrixEditor = [](const char* title, Eigen::Matrix3d& matrix) {
                ImGui::PushID(title); ImGui::Text("%s", title);
                for (int row = 0; row < 3; ++row) {
                    for (int column = 0; column < 3; ++column) {
                        ImGui::PushID(row * 3 + column); ImGui::SetNextItemWidth(86.0f);
                        ImGui::InputDouble("##matrixCell", &matrix(row, column), 0.0, 0.0, "%.6g");
                        ImGui::PopID(); if (column < 2) ImGui::SameLine();
                    }
                }
                ImGui::PopID();
            };
            
            auto vectorEditor = [](const char* title, Eigen::Vector3d& vec) {
                ImGui::PushID(title); ImGui::Text("%s", title);
                for (int row = 0; row < 3; ++row) {
                    ImGui::PushID(row); ImGui::SetNextItemWidth(86.0f);
                    ImGui::InputDouble("##vectorCell", &vec(row), 0.0, 0.0, "%.6g");
                    ImGui::PopID();
                }
                ImGui::PopID();
            };
            
            ImGui::Columns(2, nullptr, false);
            matrixEditor("Matrix A", matrixInputA); ImGui::NextColumn();
            matrixEditor("Matrix B", matrixInputB);
            ImGui::Columns(1);
            ImGui::Separator();

            ImGui::Columns(3, nullptr, false);
            
            // Column 1: Unary Operations
            ImGui::TextDisabled("Unary Operations (A)");
            if (ImGui::Button("det(A)")) {
                matrixOutputLabel = "det(A)"; matrixOutputIsScalar = true; vectorOutputIsActive = false;
                matrixError.clear(); matrixOutput.setZero(); matrixOutput(0, 0) = Vektorix::MatrixEngine::computeDeterminant3x3(matrixInputA);
            }
            if (ImGui::Button("Trace(A)")) {
                matrixOutputLabel = "Trace(A)"; matrixOutputIsScalar = true; vectorOutputIsActive = false;
                matrixError.clear(); matrixOutput.setZero(); matrixOutput(0, 0) = Vektorix::MatrixEngine::computeTrace3x3(matrixInputA);
            }
            if (ImGui::Button("Transpose(A)")) {
                matrixOutputLabel = "A^T"; matrixOutputIsScalar = false; vectorOutputIsActive = false;
                matrixError.clear(); matrixOutput = Vektorix::MatrixEngine::transpose3x3(matrixInputA);
            }
            if (ImGui::Button("A^-1")) {
                matrixOutputLabel = "A^-1"; matrixOutputIsScalar = false; vectorOutputIsActive = false;
                matrixError.clear(); if (!Vektorix::MatrixEngine::invertMatrix3x3(matrixInputA, matrixOutput, matrixError)) matrixOutputLabel.clear();
            }
            
            ImGui::NextColumn();
            // Column 2: Binary Operations
            ImGui::TextDisabled("Binary Operations (A & B)");
            if (ImGui::Button("A × B")) {
                matrixOutputLabel = "A × B"; matrixOutputIsScalar = false; vectorOutputIsActive = false;
                matrixError.clear(); matrixOutput = Vektorix::MatrixEngine::multiply3x3(matrixInputA, matrixInputB);
            }
            if (ImGui::Button("A + B")) {
                matrixOutputLabel = "A + B"; matrixOutputIsScalar = false; vectorOutputIsActive = false;
                matrixError.clear(); matrixOutput = Vektorix::MatrixEngine::add3x3(matrixInputA, matrixInputB);
            }
            if (ImGui::Button("A^-1 B")) {
                matrixOutputLabel = "A^-1 B"; matrixOutputIsScalar = false; vectorOutputIsActive = false;
                matrixError.clear(); Eigen::Matrix3d inv;
                if (Vektorix::MatrixEngine::invertMatrix3x3(matrixInputA, inv, matrixError)) matrixOutput = Vektorix::MatrixEngine::multiply3x3(inv, matrixInputB);
                else matrixOutputLabel.clear();
            }
            
            ImGui::NextColumn();
            // Column 3: Ax = B System
            ImGui::TextDisabled("Linear System Ax = B");
            vectorEditor("Vector B", matrixVectorB);
            if (ImGui::Button("Solve Ax=B")) {
                vectorOutputLabel = "x"; vectorOutputIsActive = true; matrixOutputLabel.clear();
                matrixError.clear(); if (!Vektorix::MatrixEngine::solveLinearSystem3x3(matrixInputA, matrixVectorB, vectorOutput, matrixError)) vectorOutputLabel.clear();
            }
            ImGui::Columns(1);
            
            if (!matrixError.empty()) ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "%s", matrixError.c_str());
            
            if (!matrixOutputLabel.empty()) {
                ImGui::Separator();
                if (matrixOutputIsScalar) ImGui::Text("%s = %.12g", matrixOutputLabel.c_str(), matrixOutput(0, 0));
                else { ImGui::Text("%s =", matrixOutputLabel.c_str()); ImGui::TextUnformatted(Vektorix::MatrixEngine::formatMatrix3x3(matrixOutput).c_str()); }
            }
            if (vectorOutputIsActive && !vectorOutputLabel.empty()) {
                ImGui::Separator(); ImGui::Text("Solution x ="); ImGui::TextUnformatted(Vektorix::MatrixEngine::formatVector3(vectorOutput).c_str());
            }
            ImGui::EndChild();
        }

        // --- TAB LAINNYA (Grafik, Tabel, Kalkulus, Fisika, dll) ---
        if (activeTab != Vektorix::TI84Tab::CALC_MAIN && activeTab != Vektorix::TI84Tab::MATRIX_SOLVER) {
            ImGui::BeginChild("RightAnalysisPanel", ImVec2(0, 0), true, ImGuiWindowFlags_HorizontalScrollbar);
            
            if (activeTab == Vektorix::TI84Tab::GRAPH_Y_EDITOR) {
                // ... (Logika Grafik tetap sama)
                std::shared_ptr<Vektorix::ASTNode> graphFunctions[3];
                for (int f = 0; f < 3; ++f) if (yEnabled[f]) { try { graphFunctions[f] = Vektorix::Parser::parse(yFuncs[f]); } catch (...) {} }
                for (int f = 0; f < 3; ++f) {
                    ImGui::Checkbox(("Y" + std::to_string(f + 1) + "(x) = ").c_str(), &yEnabled[f]); ImGui::SameLine(); ImGui::SetNextItemWidth(320);
                    ImGui::InputText(("##yfunc" + std::to_string(f)).c_str(), yFuncs[f], 256);
                }
                ImGui::SetNextItemWidth(300); double minX = -10.0, maxX = 10.0;
                ImGui::SliderScalar("TRACE cursor (x)", ImGuiDataType_Double, &traceX, &minX, &maxX, "x = %.3f");
                static std::vector<double> gx(600), gy[3]; for (int f = 0; f < 3; ++f) gy[f].resize(600);
                for (int i = 0; i < 600; ++i) {
                    double x = -10.0 + (20.0 * i / 599.0); gx[i] = x;
                    for (int f = 0; f < 3; ++f) if (yEnabled[f]) { try { gy[f][i] = Vektorix::CalculusEngine::evalAt(graphFunctions[f], x, solver, degreeMode); } catch (...) { gy[f][i] = NAN; } }
                }
                if (ImPlot::BeginPlot("Graph Canvas", ImVec2(-1, -1))) {
                    ImPlot::SetupAxes("x", "f(x)");
                    for (int f = 0; f < 3; ++f) if (yEnabled[f]) {
                        std::string lbl = "Y" + std::to_string(f + 1); ImPlot::PlotLine(lbl.c_str(), gx.data(), gy[f].data(), 600);
                    }
                    ImPlot::EndPlot();
                }
            }
            
            if (activeTab == Vektorix::TI84Tab::FUNCTION_TABLE) {
                ImGui::TextDisabled("Function value table");
                ImGui::SetNextItemWidth(320.0f);
                ImGui::InputText("##tableFunction", tableFuncBuf, sizeof(tableFuncBuf));
                ImGui::SetNextItemWidth(120.0f);
                ImGui::InputDouble("Start x", &tableStart, 0.0, 0.0, "%.8g");
                ImGui::SameLine();
                ImGui::SetNextItemWidth(120.0f);
                ImGui::InputDouble("Step", &tableStep, 0.0, 0.0, "%.8g");
                ImGui::SameLine();
                ImGui::SetNextItemWidth(100.0f);
                ImGui::InputInt("Row count", &tableRowCount);
                tableRowCount = std::clamp(tableRowCount, 1, 1000);

                if (ImGui::Button("Build table")) {
                    try {
                        auto function = Vektorix::Parser::parse(tableFuncBuf);
                        tableRows = Vektorix::FunctionTable::generate(
                            function, tableStart, tableStep, tableRowCount, solver, degreeMode);
                        tableError.clear();
                    } catch (const std::exception& error) {
                        tableRows.clear();
                        tableError = error.what();
                    }
                }
                if (!tableError.empty()) {
                    ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f),
                                       "%s", tableError.c_str());
                }
                if (!tableRows.empty() &&
                    ImGui::BeginTable("FunctionValues", 2,
                            ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
                            ImGuiTableFlags_ScrollY)) {
                    ImGui::TableSetupColumn("x");
                    ImGui::TableSetupColumn("f(x)");
                    ImGui::TableHeadersRow();
                    for (const auto& row : tableRows) {
                        ImGui::TableNextRow();
                        ImGui::TableSetColumnIndex(0);
                        ImGui::Text("%.12g", row.x);
                        ImGui::TableSetColumnIndex(1);
                        if (row.success) ImGui::Text("%.12g", row.value);
                        else ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.45f, 1.0f),
                                                "%s", row.errorMessage.c_str());
                    }
                    ImGui::EndTable();
                }
            }

            if (activeTab == Vektorix::TI84Tab::CALCULUS_SOLVER) {
                ImGui::TextDisabled("Direct calculus");
                ImGui::SetNextItemWidth(380.0f);
                ImGui::InputText("##calcfunc", calcFuncBuf, sizeof(calcFuncBuf));
                ImGui::SetNextItemWidth(160.0f);
                ImGui::InputDouble("Derivative point", &derivPointX, 0.0, 0.0, "%.8g");
                ImGui::SameLine();
                if (ImGui::Button("Compute derivative")) {
                    calcResult = Vektorix::CalculusEngine::derivativeAt(
                        calcFuncBuf, derivPointX, solver, degreeMode);
                    calcResultCalculated = true;
                }
                ImGui::SetNextItemWidth(160.0f);
                ImGui::InputDouble("Lower bound", &intLowerA, 0.0, 0.0, "%.8g");
                ImGui::SameLine();
                ImGui::SetNextItemWidth(160.0f);
                ImGui::InputDouble("Upper bound", &intUpperB, 0.0, 0.0, "%.8g");
                ImGui::SameLine();
                if (ImGui::Button("Compute integral")) {
                    calcResult = Vektorix::CalculusEngine::definiteIntegral(
                        calcFuncBuf, intLowerA, intUpperB, solver, degreeMode);
                    calcResultCalculated = true;
                }
                if (calcResultCalculated && !calcResult.errorMessage.empty()) {
                    ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f),
                                       "%s", calcResult.errorMessage.c_str());
                } else if (calcResultCalculated && calcResult.success) {
                    ImGui::Text("Result: %.12g", calcResult.finalValue);
                }
            }

            if (activeTab == Vektorix::TI84Tab::ELECTRICAL_PHYSICS) {
                using namespace Vektorix::ElectricalCalc;
                const auto& specs = calculatorSpecs();

                static std::vector<double> calcValues;
                static bool calcValuesReady = false;
                static int selectedCalc = 0;
                static int circuitTypeInt = 0;
                static double powerFactor = 1.0;
                static int resultIndex = -1;
                static CalcResult lastResult;
                static double copyFeedbackUntil = -1.0;
                static std::vector<Vektorix::CalcHistory::Entry> calcHistory;
                static std::vector<int> favoriteCalcs;
                auto isFavorite = [&](int idx) -> bool {
                    for (int f : favoriteCalcs) if (f == idx) return true;
                    return false;
                };
                auto toggleFavorite = [&](int idx) {
                    for (size_t i = 0; i < favoriteCalcs.size(); ++i) {
                        if (favoriteCalcs[i] == idx) { favoriteCalcs.erase(favoriteCalcs.begin() + i); return; }
                    }
                    favoriteCalcs.push_back(idx);
                };

                if (!calcValuesReady) {
                    constexpr int stride = kMaxCalculatorInputs;
                    calcValues.assign(specs.size() * stride, 0.0);
                    for (std::size_t i = 0; i < specs.size(); ++i)
                        for (int k = 0; k < stride; ++k)
                            calcValues[i * stride + k] = specs[i].defaults[k];
                    calcValuesReady = true;
                }
                if (selectedCalc < 0 || selectedCalc >= (int)specs.size())
                    selectedCalc = 0;
                if (pendingElecCalc >= 0) {
                    selectedCalc = pendingElecCalc;
                    pendingElecCalc = -1;
                    resultIndex = -1;
                }

                ImGui::TextColored(ImVec4(0.20f, 0.85f, 0.75f, 1.0f),
                                   "Electrical Engineering Calculator");
                ImGui::TextDisabled(
                    "64-bit double precision. Search on the left, enter values, then click Calculate.");
                ImGui::Spacing();

                ImGui::Columns(2, "ElectricalSplit", true);
                ImGui::SetColumnWidth(0, 230.0f * uiScale);

                static char elecSearch[64] = "";
                ImGui::SetNextItemWidth(-1);
                ImGui::InputTextWithHint("##ElecSearch", "Search calculator...", elecSearch, sizeof(elecSearch));
                ImGui::Separator();
                ImGui::BeginChild("CalcList", ImVec2(0, -1), false);
                std::string searchLower = elecSearch;
                std::transform(searchLower.begin(), searchLower.end(), searchLower.begin(), ::tolower);
                if (!favoriteCalcs.empty()) {
                    ImGui::TextDisabled("Favorites");
                    for (int idx : favoriteCalcs) {
                        if (idx < 0 || idx >= (int)specs.size()) continue;
                        if (ImGui::Selectable(specs[idx].name, selectedCalc == idx)) {
                            selectedCalc = idx; resultIndex = -1;
                        }
                    }
                    ImGui::Separator();
                }
                ImGui::TextDisabled("All Calculators");
                const char* currentGroup = nullptr;
                for (int ii = 0; ii < (int)specs.size(); ++ii) {
                    std::string nameLower = specs[ii].name;
                    std::transform(nameLower.begin(), nameLower.end(), nameLower.begin(), ::tolower);
                    if (!searchLower.empty() && nameLower.find(searchLower) == std::string::npos)
                        continue;
                    if (!currentGroup || std::strcmp(currentGroup, specs[ii].group) != 0) {
                        currentGroup = specs[ii].group;
                        ImGui::TextDisabled("%s", currentGroup);
                    }
                    if (ImGui::Selectable(specs[ii].name, selectedCalc == ii)) {
                        selectedCalc = ii; resultIndex = -1;
                    }
                }
                ImGui::EndChild();

                ImGui::NextColumn();

                const CalculatorSpec& spec = specs[selectedCalc];
                double* values = calcValues.data() + selectedCalc * kMaxCalculatorInputs;

                ImGui::PushFont(zoomFonts[std::min((int)zoomFonts.size()-1, appliedZoomIndex + 1)]);
                ImGui::TextColored(ImVec4(0.72f, 0.85f, 1.0f, 1.0f), "%s", spec.name);
                ImGui::PopFont();
                ImGui::TextDisabled("Group: %s", spec.group);
                ImGui::SameLine();
                const char* starLabel = isFavorite(selectedCalc) ? "*" : "o";
                if (ImGui::Button(starLabel, ImVec2(24.0f * uiScale, 0))) toggleFavorite(selectedCalc);
                if (ImGui::IsItemHovered()) ImGui::SetTooltip(isFavorite(selectedCalc) ? "Remove from Favorites" : "Add to Favorites");
                ImGui::Separator();

                for (int i = 0; i < spec.inputCount; ++i) {
                    if (i > 0 && !(spec.inputCount >= 4 && i % 2 == 0))
                        ImGui::SameLine();
                    ImGui::SetNextItemWidth(170.0f * uiScale);
                    if (spec.integerInputs[i]) {
                        int intValue = static_cast<int>(std::lround(values[i]));
                        if (ImGui::InputInt(spec.inputLabels[i], &intValue)) {
                            values[i] = static_cast<double>(intValue);
                            resultIndex = -1;
                        }
                    } else {
                        ImGui::InputDouble(spec.inputLabels[i], &values[i], 0.0, 0.0, "%.10g");
                    }
                }

                if (spec.usesCircuit) {
                    ImGui::SetNextItemWidth(210.0f * uiScale);
                    ImGui::Combo("Circuit Type", &circuitTypeInt, "DC\0AC 1-Phase\0AC 3-Phase\0");
                    if (circuitTypeInt > 0) {
                        ImGui::SameLine();
                        ImGui::SetNextItemWidth(150.0f * uiScale);
                        ImGui::InputDouble("Power Factor (PF)", &powerFactor, 0.0, 0.0, "%.3f");
                        powerFactor = std::clamp(powerFactor, 0.01, 1.0);
                    }
                }

                ImGui::Spacing();
                if (ImGui::Button("Calculate", ImVec2(120.0f * uiScale, 30.0f * uiScale))) {
                    const auto circuitType = static_cast<CircuitType>(circuitTypeInt);
                    lastResult = spec.compute(values, circuitType, powerFactor);
                    resultIndex = selectedCalc;
                    if (lastResult.success) {
                        Vektorix::CalcHistory::Entry he;
                        he.expression = spec.name;
                        he.result = Vektorix::ElectricalCalc::fmtNumber(lastResult.value) + " " + lastResult.unit;
                        {
                            std::time_t t = std::time(nullptr);
                            char buf[32];
                            std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", std::localtime(&t));
                            he.timestamp = buf;
                        }
                        calcHistory.push_back(he);
                        if (calcHistory.size() > 50) calcHistory.erase(calcHistory.begin());
                        Vektorix::CalcHistory::saveToFile(historyPath, calcHistory);
                    }
                }

                if (resultIndex == selectedCalc) {
                    ImGui::Separator();
                    if (lastResult.success) {
                        ImGui::TextDisabled("Result");
                        ImGui::TextColored(ImVec4(0.20f, 0.90f, 0.50f, 1.0f),
                                           "%.10g %s", lastResult.value, lastResult.unit.c_str());
                        ImGui::SameLine();
                        if (ImGui::Button("Copy Result")) ImGui::OpenPopup("CopyMenuElec");
                        if (ImGui::BeginPopup("CopyMenuElec")) {
                            const std::string plainText = Vektorix::ElectricalCalc::fmtNumber(lastResult.value) + " " + lastResult.unit;
                            if (ImGui::MenuItem("Copy Plain Text")) { ImGui::SetClipboardText(plainText.c_str()); copyFeedbackUntil = ImGui::GetTime() + 1.5; }
                            if (ImGui::MenuItem("Copy C/C++ Format")) {
                                std::string code = "const double result = " + std::to_string(lastResult.value) + "; // " + lastResult.unit;
                                ImGui::SetClipboardText(code.c_str()); copyFeedbackUntil = ImGui::GetTime() + 1.5;
                            }
                            if (ImGui::MenuItem("Copy Python Format")) {
                                std::string code = "result = " + std::to_string(lastResult.value) + "  # " + lastResult.unit;
                                ImGui::SetClipboardText(code.c_str()); copyFeedbackUntil = ImGui::GetTime() + 1.5;
                            }
                            ImGui::EndPopup();
                        }
                        if (ImGui::GetTime() < copyFeedbackUntil) {
                            ImGui::SameLine();
                            ImGui::TextColored(ImVec4(0.40f, 0.90f, 0.60f, 1.0f), "Copied!");
                        }
                        ImGui::TextDisabled("Formula: %s", lastResult.formula.c_str());
                        if (!lastResult.note.empty()) ImGui::TextDisabled("Note: %s", lastResult.note.c_str());
                        if (lastResult.showEngineering) {
                            ImGui::TextDisabled("Engineering: %s", Vektorix::ElectricalEngine::toEngineeringString(lastResult.value, lastResult.unit).c_str());
                        }
                    } else if (!lastResult.errorMsg.empty()) {
                        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "Error: %s", lastResult.errorMsg.c_str());
                    }
                }

                if (!calcHistory.empty() && ImGui::CollapsingHeader("Calculation History")) {
                    static char histSearch[64] = "";
                    ImGui::InputTextWithHint("##histSearch", "Search...", histSearch, sizeof(histSearch));
                    std::string searchLower = histSearch;
                    std::transform(searchLower.begin(), searchLower.end(), searchLower.begin(), ::tolower);
                    for (auto it = calcHistory.rbegin(); it != calcHistory.rend(); ++it) {
                        if (!searchLower.empty()) {
                            std::string exprLower = it->expression;
                            std::transform(exprLower.begin(), exprLower.end(), exprLower.begin(), ::tolower);
                            if (exprLower.find(searchLower) == std::string::npos) continue;
                        }
                        ImGui::Text("%s", it->expression.c_str());
                        ImGui::SameLine();
                        ImGui::TextColored(ImVec4(0.2f, 0.9f, 0.5f, 1.0f), "= %s", it->result.c_str());
                        ImGui::SameLine();
                        if (ImGui::SmallButton(("Load##" + it->expression).c_str())) {
                            std::strncpy(inputBuf, it->expression.c_str(), sizeof(inputBuf) - 1);
                            inputBuf[sizeof(inputBuf) - 1] = '\0';
                            cursorPos = (int)std::strlen(inputBuf);
                        }
                    }
                }

                ImGui::Columns(1);


                ImGui::Spacing();
                if (ImGui::CollapsingHeader("RLC Circuit (advanced)")) {
                    static double rlcR = 10.0, rlcL = 0.01, rlcC = 0.0001;
                    static Vektorix::ElectricalEngine::ResonanceResult resonance;
                    ImGui::SetNextItemWidth(140.0f);
                    ImGui::InputDouble("R (Ohm)", &rlcR, 0.0, 0.0, "%.6g");
                    ImGui::SameLine();
                    ImGui::SetNextItemWidth(140.0f);
                    ImGui::InputDouble("L (Henry)", &rlcL, 0.0, 0.0, "%.8g");
                    ImGui::SameLine();
                    ImGui::SetNextItemWidth(140.0f);
                    ImGui::InputDouble("C (Farad)", &rlcC, 0.0, 0.0, "%.10g");
                    if (ImGui::Button("Calculate Resonance")) {
                        resonance = Vektorix::ElectricalEngine::rlcResonance(
                            rlcR, rlcL, rlcC);
                    }
                    ImGui::Text("f0 = %.12g Hz", resonance.f0);
                    ImGui::Text("omega0 = %.12g rad/s", resonance.omega0);
                    ImGui::Text("Q = %.12g", resonance.Q);
                    ImGui::Text("Bandwidth = %.12g Hz", resonance.bandwidth);
                }
            }

            if (activeTab == Vektorix::TI84Tab::EMBEDDED_QALCULATE) {
                static char embeddedInputBuf[256] = "255";
                static int embeddedWordSize = 3;
                static std::string embeddedError;
                static std::string embeddedHex;
                static std::string embeddedBinary;
                static std::string embeddedOctal;
                static uint64_t embeddedDecimal = 0;
                ImGui::TextDisabled("Convert between Binary, Octal, Decimal, and Hexadecimal");
                ImGui::InputText("Value (0x, 0b, 0o, or decimal)",
                                 embeddedInputBuf, sizeof(embeddedInputBuf));
                ImGui::Combo("Word size", &embeddedWordSize,
                             "8-bit\0" "16-bit\0" "32-bit\0" "64-bit\0");
                if (ImGui::Button("Convert")) {
                    try {
                        std::string text(embeddedInputBuf);
                        text.erase(std::remove_if(text.begin(), text.end(), [](unsigned char c) {
                            return std::isspace(c) != 0;
                        }), text.end());
                        if (text.empty()) throw std::invalid_argument("Please enter a value first.");
                        uint64_t value = 0;
                        if (text.rfind("0x", 0) == 0 || text.rfind("0X", 0) == 0)
                            value = std::stoull(text.substr(2), nullptr, 16);
                        else if (text.rfind("0b", 0) == 0 || text.rfind("0B", 0) == 0)
                            value = std::stoull(text.substr(2), nullptr, 2);
                        else if (text.rfind("0o", 0) == 0 || text.rfind("0O", 0) == 0)
                            value = std::stoull(text.substr(2), nullptr, 8);
                        else
                            value = std::stoull(text, nullptr, 10);
                        using WordSize = Vektorix::EmbeddedBitwiseEngine::WordSize;
                        const WordSize wordSize =
                            static_cast<WordSize>(embeddedWordSize);
                        embeddedHex = Vektorix::EmbeddedBitwiseEngine::toHexString(value, wordSize);
                        embeddedBinary = Vektorix::EmbeddedBitwiseEngine::toBinaryString(value, wordSize);
                        embeddedOctal = Vektorix::EmbeddedBitwiseEngine::toOctalString(value, wordSize);
                        embeddedDecimal = value & Vektorix::EmbeddedBitwiseEngine::maskForSize(wordSize);
                        embeddedError.clear();
                    } catch (const std::exception& error) {
                        embeddedError = error.what();
                    }
                }
                if (!embeddedError.empty()) {
                    ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f),
                                       "%s", embeddedError.c_str());
                } else if (!embeddedHex.empty()) {
                    ImGui::TextUnformatted(embeddedHex.c_str());
                    ImGui::TextUnformatted(embeddedBinary.c_str());
                    ImGui::TextUnformatted(embeddedOctal.c_str());
                    ImGui::Text("Decimal: %llu",
                                static_cast<unsigned long long>(embeddedDecimal));
                }

                ImGui::Separator();
                ImGui::TextDisabled("Bit-Field Visualizer (click bit to toggle):");
                static uint32_t vizValue = 0;
                int vizBits = (embeddedWordSize == 0) ? 8 :
                              (embeddedWordSize == 1) ? 16 : 32;
                ImGui::SetNextItemWidth(220.0f * uiScale);
                ImGui::InputScalar("Value (decimal)", ImGuiDataType_U32, &vizValue,
                                   nullptr, nullptr, "%u");
                if (ImGui::BeginTable("BitFieldTable", 8,
                                      ImGuiTableFlags_SizingStretchSame)) {
                    for (int i = vizBits - 1; i >= 0; --i) {
                        if ((vizBits - 1 - i) % 8 == 0) ImGui::TableNextRow();
                        ImGui::TableSetColumnIndex((vizBits - 1 - i) % 8);
                        bool bitSet = (vizValue >> i) & 1U;
                        if (bitSet)
                            ImGui::PushStyleColor(ImGuiCol_Button,
                                                  ImVec4(0.2f, 0.6f, 0.3f, 1.0f));
                        else
                            ImGui::PushStyleColor(ImGuiCol_Button,
                                                  ImVec4(0.2f, 0.2f, 0.2f, 1.0f));
                        char label[8];
                        std::snprintf(label, sizeof(label), "%d", i);
                        if (ImGui::Button(label, ImVec2(-1.0f, 26.0f * uiScale)))
                            vizValue ^= (1U << i);
                        ImGui::PopStyleColor();
                        ImGui::TextColored(
                            bitSet ? ImVec4(0.2f, 0.9f, 0.3f, 1.0f)
                                   : ImVec4(0.5f, 0.5f, 0.5f, 1.0f),
                            "%d", bitSet ? 1 : 0);
                    }
                    ImGui::EndTable();
                }

                ImGui::Separator();
                ImGui::TextDisabled("IEEE-754 Float32 to Hex:");
                static float ieeeVal = 0.0f;
                static Vektorix::ElectricalCalc::CalcResult ieeeRes{};
                static bool ieeeDone = false;
                ImGui::SetNextItemWidth(160.0f * uiScale);
                ImGui::InputFloat("Float value", &ieeeVal, 0.0f, 0.0f, "%.6f");
                ImGui::SameLine();
                if (ImGui::Button("Convert IEEE")) {
                    ieeeRes = Vektorix::EmbeddedCalc::ieee754FloatToHex(ieeeVal);
                    ieeeDone = true;
                }
                if (ieeeDone && ieeeRes.success) {
                    ImGui::TextColored(ImVec4(0.20f, 0.90f, 0.50f, 1.0f),
                                       "%.0f %s", ieeeRes.value, ieeeRes.unit.c_str());
                    ImGui::TextWrapped("%s", ieeeRes.note.c_str());
                }

                ImGui::Separator();
                ImGui::TextDisabled("UART Baud Rate Register (BRR):");
                static double uartClk = 72.0;
                static double uartBaud = 115200.0;
                static Vektorix::ElectricalCalc::CalcResult uartRes{};
                static bool uartDone = false;
                ImGui::SetNextItemWidth(120.0f * uiScale);
                ImGui::InputDouble("F_clk (MHz)", &uartClk, 0.0, 0.0, "%.3f");
                ImGui::SameLine();
                ImGui::SetNextItemWidth(140.0f * uiScale);
                ImGui::InputDouble("Target Baud", &uartBaud, 0.0, 0.0, "%.0f");
                ImGui::SameLine();
                if (ImGui::Button("Calculate BRR")) {
                    uartRes = Vektorix::EmbeddedCalc::uartBaudRate(uartClk, uartBaud);
                    uartDone = true;
                }
                if (uartDone) {
                    if (uartRes.success) {
                        ImGui::TextColored(ImVec4(0.20f, 0.90f, 0.50f, 1.0f),
                                           "%.0f %s", uartRes.value, uartRes.unit.c_str());
                        ImGui::TextWrapped("%s", uartRes.note.c_str());
                    } else {
                        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f),
                                           "Error: %s", uartRes.errorMsg.c_str());
                    }
                }

                ImGui::Separator();
                ImGui::TextDisabled("Two's Complement (signed to raw):");
                static int tcSigned = -1;
                static int tcWord = 2; // 0=8,1=16,2=32,3=64
                static Vektorix::ElectricalCalc::CalcResult tcRes{};
                static bool tcDone = false;
                ImGui::SetNextItemWidth(160.0f * uiScale);
                ImGui::InputInt("Signed value", &tcSigned);
                ImGui::SameLine();
                ImGui::SetNextItemWidth(120.0f * uiScale);
                ImGui::Combo("Word", &tcWord, "8-bit\016-bit\032-bit\064-bit\0");
                ImGui::SameLine();
                if (ImGui::Button("Convert TC")) {
                    int bits = (tcWord == 0) ? 8 : (tcWord == 1) ? 16 : (tcWord == 2) ? 32 : 64;
                    tcRes = Vektorix::EmbeddedCalc::twosComplement(tcSigned, bits);
                    tcDone = true;
                }
                if (tcDone && tcRes.success) {
                    ImGui::TextColored(ImVec4(0.20f, 0.90f, 0.50f, 1.0f),
                                       "%.0f %s", tcRes.value, tcRes.unit.c_str());
                    ImGui::TextWrapped("%s", tcRes.note.c_str());
                }
            }

            if (activeTab == Vektorix::TI84Tab::IMAGE_OCR) {
                ImGui::TextDisabled("Input problem from image / OCR");
                if (ImGui::Button("Choose image...")) {
                    selectedImagePath = Vektorix::chooseImageFile();
                }
                if (!selectedImagePath.empty())
                    ImGui::TextWrapped("%s", selectedImagePath.filename().string().c_str());
                ImGui::SetNextItemWidth(420.0f);
                ImGui::InputTextMultiline("Correction result",
                                          ocrCorrectionBuf, sizeof(ocrCorrectionBuf),
                                          ImVec2(-1.0f, 120.0f));
                if (ImGui::Button("Run local OCR") &&
                    !selectedImagePath.empty() && !ocrRunning) {
                    ocrError.clear();
                    ocrRunning = true;
                    ocrTask = std::async(std::launch::async,
                        Vektorix::TesseractEngine::recognize, selectedImagePath, std::string("eng"));
                }
                if (ocrRunning && ocrTask.valid() &&
                    ocrTask.wait_for(std::chrono::seconds(0)) ==
                        std::future_status::ready) {
                    const auto result = ocrTask.get();
                    ocrRunning = false;
                    if (result.success) {
                        std::strncpy(ocrCorrectionBuf, result.text.c_str(),
                                     sizeof(ocrCorrectionBuf) - 1);
                        ocrCorrectionBuf[sizeof(ocrCorrectionBuf) - 1] = '\0';
                    } else {
                        ocrError = result.errorMessage;
                    }
                }
                if (!ocrError.empty())
                    ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f),
                                       "%s", ocrError.c_str());
            }

            if (activeTab == Vektorix::TI84Tab::COMPLEX_4D) {
                ImGui::TextColored(ImVec4(0.72f, 0.85f, 1.0f, 1.0f),
                    "Domain Coloring 4D — w = f(z) in complex plane");
                ImGui::TextDisabled(
                    "Hue = arg(f(z)); Brightness = |f(z)|. "
                    "Zeros and poles appear as color vortices.");

                const char* presets[] = {"z", "z^2", "1/z", "sin(z)", "exp(z)",
                                         "z^3-1", "(z^2-1)/(z^2+1)"};
                for (const char* preset : presets) {
                    if (ImGui::SmallButton(preset)) {
                        std::strncpy(dc4d.expression, preset,
                                     sizeof(dc4d.expression) - 1);
                        dc4d.expression[sizeof(dc4d.expression) - 1] = '\0';
                        dc4d.needsUpdate = true;
                    }
                    ImGui::SameLine();
                }
                ImGui::NewLine();

                ImGui::SetNextItemWidth(360.0f * uiScale);
                if (ImGui::InputText("##dc4d_expr", dc4d.expression,
                                     sizeof(dc4d.expression),
                                     ImGuiInputTextFlags_EnterReturnsTrue)) {
                    dc4d.needsUpdate = true;
                }
                ImGui::SameLine();
                if (ImGui::Button("Render", ImVec2(90.0f * uiScale, 0)))
                    dc4d.needsUpdate = true;
                ImGui::SameLine();
                if (ImGui::Button("Reset view")) {
                    dc4d.centerX = 0; dc4d.centerY = 0;
                    dc4d.spanX = 8;   dc4d.spanY = 6;
                    dc4d.needsUpdate = true;
                }

                ImGui::TextUnformatted("cx");
                ImGui::SameLine();
                ImGui::SetNextItemWidth(90.0f * uiScale);
                if (ImGui::InputDouble("##dc4d_cx", &dc4d.centerX, 0, 0, "%.4f"))
                    dc4d.needsUpdate = true;
                ImGui::SameLine();
                ImGui::TextUnformatted("cy");
                ImGui::SameLine();
                ImGui::SetNextItemWidth(90.0f * uiScale);
                if (ImGui::InputDouble("##dc4d_cy", &dc4d.centerY, 0, 0, "%.4f"))
                    dc4d.needsUpdate = true;
                ImGui::SameLine();
                ImGui::TextUnformatted("spanX");
                ImGui::SameLine();
                ImGui::SetNextItemWidth(90.0f * uiScale);
                if (ImGui::InputDouble("##dc4d_sx", &dc4d.spanX, 0, 0, "%.4f"))
                    dc4d.needsUpdate = true;
                ImGui::SameLine();
                ImGui::TextUnformatted("spanY");
                ImGui::SameLine();
                ImGui::SetNextItemWidth(90.0f * uiScale);
                if (ImGui::InputDouble("##dc4d_sy", &dc4d.spanY, 0, 0, "%.4f"))
                    dc4d.needsUpdate = true;

                ImGui::SetNextItemWidth(150.0f * uiScale);
                if (ImGui::Combo("Resolution", &dc4d.resolutionIdx,
                                 "128 x 128\0" "256 x 256\0" "512 x 512\0"))
                    dc4d.needsUpdate = true;
                ImGui::SameLine();
                ImGui::SetNextItemWidth(150.0f * uiScale);
                if (ImGui::Combo("Color Scheme", &dc4d.colorScheme,
                                 "Phase portrait\0" "Magnitude\0"))
                    dc4d.needsUpdate = true;

                const int fullN = (dc4d.resolutionIdx == 0) ? 128
                                : (dc4d.resolutionIdx == 1) ? 256 : 512;
                const int N = dc4d.dragging ? 128 : fullN;

                if (dc4d.needsUpdate && !dc4d.computing) {
                    dc4d.needsUpdate = false;
                    dc4d.error.clear();
                    try {
                        dc4d.parsed =
                            Vektorix::ComplexExpressionEngine::parseWithVariable(
                                dc4d.expression, "z");
                        dc4d.parsedValid = true;
                        const double cx = dc4d.centerX, cy = dc4d.centerY;
                        const double sx = std::max(0.01, dc4d.spanX);
                        const double sy = std::max(0.01, dc4d.spanY);
                        const int scheme = dc4d.colorScheme;
                        dc4d.computing = true;
                        dc4d.future = std::async(std::launch::async,
                            computeDomainPixels, dc4d.parsed,
                            cx, cy, sx, sy, N, scheme);
                    } catch (const std::exception& error) {
                        dc4d.parsedValid = false;
                        dc4d.error = error.what();
                        dc4d.computing = false;
                    }
                }

                if (dc4d.computing && dc4d.future.valid() &&
                    dc4d.future.wait_for(std::chrono::seconds(0)) ==
                        std::future_status::ready) {
                    DomainPixels px = dc4d.future.get();
                    uploadDomainTexture(dc4d.texture, px.N, px.rgba);
                    dc4d.lastN = px.N;
                    if (!px.error.empty()) dc4d.error = px.error;
                    dc4d.computing = false;
                }

                if (dc4d.computing) {
                    ImGui::TextColored(ImVec4(0.85f, 0.85f, 0.55f, 1.0f),
                                       "Computing %dx%d...", N, N);
                } else if (!dc4d.error.empty()) {
                    ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f),
                                       "%s", dc4d.error.c_str());
                }

                if (dc4d.texture != 0) {
                    const float avail = ImGui::GetContentRegionAvail().x;
                    const float side  = std::max(64.0f,
                        std::min(avail, 640.0f * uiScale));
                    // Pertahankan rasio aspek: 1 unit x dan 1 unit y sama panjang.
                    const double ratio = dc4d.spanY / std::max(1e-12, dc4d.spanX);
                    const float imgH = std::clamp(side * (float)ratio,
                                                  32.0f, 4096.0f);

                    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,
                                        ImVec2(0.0f, 0.0f));
                    ImGui::BeginChild("##dc4d_canvas", ImVec2(side, imgH),
                                      ImGuiChildFlags_None,
                                      ImGuiWindowFlags_NoScrollbar |
                                      ImGuiWindowFlags_NoScrollWithMouse);
                    const ImVec2 p0 = ImGui::GetCursorScreenPos();
                    ImGui::InvisibleButton("##dc4d_surface",
                                           ImVec2(side, imgH));
                    const bool hovered = ImGui::IsItemHovered();
                    const bool active  = ImGui::IsItemActive();
                    const ImVec2 mouse = ImGui::GetIO().MousePos;
                    const float u = std::clamp((mouse.x - p0.x) / side,
                                               0.0f, 1.0f);
                    const float v = std::clamp((mouse.y - p0.y) / imgH,
                                               0.0f, 1.0f);
                    const double hoverX = dc4d.centerX + (u - 0.5) * dc4d.spanX;
                    const double hoverY = dc4d.centerY + (0.5 - v) * dc4d.spanY;

                    // Geser (pan) dengan drag kiri; tetap jalan walau kursor keluar kanvas.
                    if ((hovered || active) &&
                        ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
                        const ImVec2 d = ImGui::GetIO().MouseDelta;
                        dc4d.centerX -= d.x / side * dc4d.spanX;
                        dc4d.centerY += d.y / imgH * dc4d.spanY;
                        dc4d.dragging = true;
                        dc4d.needsUpdate = true;
                    }
                    if (dc4d.dragging && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                        dc4d.dragging = false;
                        dc4d.needsUpdate = true;   // render ulang resolusi penuh
                    }

                    // Zoom di sekitar kursor (bukan di pusat gambar).
                    if (hovered && ImGui::GetIO().MouseWheel != 0.0f) {
                        const double factor = std::pow(0.9,
                            (double)ImGui::GetIO().MouseWheel);
                        const double newSpanX = dc4d.spanX * factor;
                        const double newSpanY = dc4d.spanY * factor;
                        if (newSpanX > 1e-6 && newSpanX < 1e6 &&
                            newSpanY > 1e-6 && newSpanY < 1e6) {
                            dc4d.spanX = newSpanX;
                            dc4d.spanY = newSpanY;
                            dc4d.centerX = hoverX - (u - 0.5) * dc4d.spanX;
                            dc4d.centerY = hoverY - (0.5 - v) * dc4d.spanY;
                            dc4d.needsUpdate = true;
                        }
                    }

                    ImGui::GetWindowDrawList()->AddImage(
                        (ImTextureID)(intptr_t)dc4d.texture, p0,
                        ImVec2(p0.x + side, p0.y + imgH));

                    if (hovered || active) {
                        ImGui::SetMouseCursor(active
                            ? ImGuiMouseCursor_ResizeAll
                            : ImGuiMouseCursor_Hand);
                    }

                    if (hovered && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                        if (dc4d.parsedValid) {
                            auto r = Vektorix::ComplexExpressionEngine::evaluateAt(
                                dc4d.parsed, {hoverX, hoverY});
                            if (r.success) {
                                ImGui::SetTooltip(
                                    "z = %.4g %+.4gi\nf(z) = %.4g %+.4gi",
                                    hoverX, hoverY,
                                    r.value.real(), r.value.imag());
                            } else {
                                ImGui::SetTooltip(
                                    "z = %.4g %+.4gi\nf(z) = (%s)",
                                    hoverX, hoverY,
                                    r.errorMessage.c_str());
                            }
                        } else {
                            ImGui::SetTooltip("z = %.4g %+.4gi",
                                              hoverX, hoverY);
                        }
                    }

                    ImGui::EndChild();
                    ImGui::PopStyleVar();

                    ImGui::TextDisabled(
                        "x ∈ [%.3f, %.3f]   y ∈ [%.3f, %.3f]"
                        "   (drag = pan, scroll = zoom)",
                        dc4d.centerX - dc4d.spanX * 0.5,
                        dc4d.centerX + dc4d.spanX * 0.5,
                        dc4d.centerY - dc4d.spanY * 0.5,
                        dc4d.centerY + dc4d.spanY * 0.5);
                }
            }

            if (activeTab == Vektorix::TI84Tab::GRAPH_3D) {
                ImGui::TextColored(ImVec4(0.72f, 0.85f, 1.0f, 1.0f),
                    "Surface Plot 3D + 4D Parameter");
                ImGui::TextDisabled(
                    "z = f(x, y) with animated parameter. "
                    "Left-drag = rotate, Scroll = zoom, Right-drag = pan.");

                ImGui::SetNextItemWidth(420.0f * uiScale);
                if (ImGui::InputText("##surf3d_expr", surf3d.expression,
                                     sizeof(surf3d.expression),
                                     ImGuiInputTextFlags_EnterReturnsTrue))
                    surf3d.needsUpdate = true;
                ImGui::SameLine();
                if (ImGui::Button("Plot")) surf3d.needsUpdate = true;

                ImGui::SameLine();
                if (ImGui::SmallButton("Saddle")) {
                    std::strncpy(surf3d.expression, "x^2 - y^2",
                                 sizeof(surf3d.expression) - 1);
                    surf3d.expression[sizeof(surf3d.expression) - 1] = '\0';
                    surf3d.needsUpdate = true;
                }
                ImGui::SameLine();
                if (ImGui::SmallButton("Wave")) {
                    std::strncpy(surf3d.expression,
                                 "4 * cos(sqrt(x^2 + y^2) + a)",
                                 sizeof(surf3d.expression) - 1);
                    surf3d.expression[sizeof(surf3d.expression) - 1] = '\0';
                    surf3d.needsUpdate = true;
                }
                ImGui::SameLine();
                if (ImGui::SmallButton("Paraboloid")) {
                    std::strncpy(surf3d.expression,
                                 "0.5 * (x^2 + y^2)",
                                 sizeof(surf3d.expression) - 1);
                    surf3d.expression[sizeof(surf3d.expression) - 1] = '\0';
                    surf3d.needsUpdate = true;
                }
                ImGui::SameLine();
                if (ImGui::SmallButton("Ripple")) {
                    std::strncpy(surf3d.expression,
                                 "sin(sqrt(x^2 + y^2) * a) / (1 + 0.2 * sqrt(x^2 + y^2))",
                                 sizeof(surf3d.expression) - 1);
                    surf3d.expression[sizeof(surf3d.expression) - 1] = '\0';
                    surf3d.needsUpdate = true;
                }

                ImGui::SetNextItemWidth(120.0f * uiScale);
                if (ImGui::InputText("Parameter", surf3d.parameterName,
                                     sizeof(surf3d.parameterName)))
                    surf3d.needsUpdate = true;
                ImGui::SameLine();
                ImGui::SetNextItemWidth(90.0f * uiScale);
                if (ImGui::InputDouble("Min", &surf3d.paramMin, 0.0, 0.0, "%.2f"))
                    surf3d.needsUpdate = true;
                ImGui::SameLine();
                ImGui::SetNextItemWidth(90.0f * uiScale);
                if (ImGui::InputDouble("Max", &surf3d.paramMax, 0.0, 0.0, "%.2f"))
                    surf3d.needsUpdate = true;
                ImGui::SameLine();
                ImGui::Checkbox("Animate", &surf3d.animate);
                if (surf3d.animate) {
                    ImGui::SameLine();
                    ImGui::SetNextItemWidth(120.0f * uiScale);
                    ImGui::SliderFloat("Speed", &surf3d.animSpeed,
                                       0.05f, 5.0f, "%.2fx");
                }

                ImGui::SetNextItemWidth(420.0f * uiScale);
                const std::string paramLabel =
                    "Parameter " + std::string(surf3d.parameterName);
                if (ImGui::SliderScalar(("##" + paramLabel).c_str(),
                                        ImGuiDataType_Double,
                                        &surf3d.paramValue,
                                        &surf3d.paramMin, &surf3d.paramMax,
                                        "%.4f"))
                    surf3d.needsUpdate = true;
                ImGui::SameLine();
                ImGui::Text("%s = %.4f", surf3d.parameterName,
                            surf3d.paramValue);

                ImGui::SetNextItemWidth(180.0f * uiScale);
                if (ImGui::SliderInt("Resolution", &surf3d.resolution, 10, 100))
                    surf3d.needsUpdate = true;
                ImGui::SameLine();
                ImGui::SetNextItemWidth(180.0f * uiScale);
                if (ImGui::SliderFloat("x/y Range", &surf3d.range,
                                       1.0f, 25.0f, "%.1f"))
                    surf3d.needsUpdate = true;
                ImGui::SameLine();
                if (ImGui::Button("Reset View")) surf3d.needsFit = true;

                if (surf3d.animate) {
                    const double span = surf3d.paramMax - surf3d.paramMin;
                    surf3d.paramValue +=
                        (double)(ImGui::GetIO().DeltaTime * surf3d.animSpeed);
                    if (span > 1e-9 && surf3d.paramValue > surf3d.paramMax) {
                        surf3d.paramValue = surf3d.paramMin +
                            std::fmod(surf3d.paramValue - surf3d.paramMin, span);
                    }
                    surf3d.needsUpdate = true;
                }

                if (surf3d.needsUpdate) {
                    rebuildSurface3D();
                    surf3d.needsUpdate = false;
                    surf3d.needsFit = true;
                }

                if (!surf3d.error.empty()) {
                    ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f),
                                       "%s", surf3d.error.c_str());
                }

                if (!surf3d.xData.empty() &&
                    surf3d.xData.size() == surf3d.yData.size() &&
                    surf3d.xData.size() == surf3d.zData.size()) {
                    const int N = surf3d.resolution;
                    ImPlot3DSpec spec;
                    spec.FillAlpha = 0.85f;
                    spec.Flags = ImPlot3DSurfaceFlags_NoMarkers;
                    if (ImPlot3D::BeginPlot("##Surface3DPlot",
                                            ImVec2(-1.0f, -1.0f),
                                            ImPlot3DFlags_NoTitle)) {
                        ImPlot3D::SetupAxes("x", "y", "z");
                        ImPlot3D::SetupAxesLimits(
                            -surf3d.range, surf3d.range,
                            -surf3d.range, surf3d.range,
                            surf3d.zMin, surf3d.zMax,
                            surf3d.needsFit ? ImPlot3DCond_Always
                                            : ImPlot3DCond_Once);
                        surf3d.needsFit = false;
                        ImPlot3D::PlotSurface(
                            "z = f(x, y)",
                            surf3d.xData.data(),
                            surf3d.yData.data(),
                            surf3d.zData.data(),
                            N, N,
                            (double)surf3d.zMin, (double)surf3d.zMax,
                            spec);
                        ImPlot3D::EndPlot();
                    }
                } else if (surf3d.error.empty()) {
                    ImGui::TextDisabled(
                        "No surface yet. Enter expression then press Enter.");
                }
            }

            ImGui::EndChild();
        }

        ImGui::End();

        if (showUnitManager) {
            ImGui::SetNextWindowSize(ImVec2(520.0f * uiScale, 380.0f * uiScale),
                                     ImGuiCond_Appearing);
            if (ImGui::Begin("Unit Reference", &showUnitManager,
                             ImGuiWindowFlags_NoCollapse)) {
                static char unitSearch[128] = "";
                ImGui::SetNextItemWidth(-1.0f);
                ImGui::InputTextWithHint("##UnitSearch", "Search units...",
                                         unitSearch, sizeof(unitSearch));
                if (ImGui::BeginTable("UnitTable", 3,
                        ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
                        ImGuiTableFlags_ScrollY,
                        ImVec2(0.0f, 0.0f))) {
                    ImGui::TableSetupColumn("Symbol");
                    ImGui::TableSetupColumn("Name");
                    ImGui::TableSetupColumn("Category");
                    ImGui::TableHeadersRow();
                    for (const auto& unit : Vektorix::UnitConversionEngine::getUnits()) {
                        std::string search(unitSearch);
                        std::string haystack =
                            unit.symbol + " " + unit.name + " " + unit.category;
                        std::transform(haystack.begin(), haystack.end(),
                                       haystack.begin(), [](unsigned char c) {
                                           return static_cast<char>(std::tolower(c));
                                       });
                        std::transform(search.begin(), search.end(), search.begin(),
                                       [](unsigned char c) {
                                           return static_cast<char>(std::tolower(c));
                                       });
                        if (!search.empty() && haystack.find(search) == std::string::npos)
                            continue;
                        ImGui::TableNextRow();
                        ImGui::TableSetColumnIndex(0);
                        ImGui::TextUnformatted(unit.symbol.c_str());
                        ImGui::TableSetColumnIndex(1);
                        ImGui::TextUnformatted(unit.name.c_str());
                        ImGui::TableSetColumnIndex(2);
                        ImGui::TextUnformatted(unit.category.c_str());
                    }
                    ImGui::EndTable();
                }
            }
            ImGui::End();
        }
        if (showKeySettings) {
            ImGui::SetNextWindowSize(ImVec2(560.0f * uiScale, 420.0f * uiScale),
                                     ImGuiCond_Appearing);
            if (ImGui::Begin("Keyboard Shortcuts", &showKeySettings,
                             ImGuiWindowFlags_NoCollapse)) {
                ImGui::TextDisabled("Preset");
                if (ImGui::Button("65%")) keyMapper.applyPreset65Percent();
                ImGui::SameLine();
                if (ImGui::Button("100%")) keyMapper.applyPreset100Percent();
                ImGui::SameLine();
                if (ImGui::Button("Default")) keyMapper.initDefaults();
                ImGui::Separator();
                for (int i = 0; i < static_cast<int>(keyMapper.actions.size()); ++i) {
                    auto& action = keyMapper.actions[i];
                    ImGui::PushID(i);
                    ImGui::TextUnformatted(action.displayName.c_str());
                    ImGui::SameLine();
                    ImGui::TextDisabled("%s", action.binding.toString().c_str());
                    ImGui::PopID();
                }
                if (ImGui::Button("Save")) {
                    keyMapper.saveToFile((getExecutableDir() / "assets" / "config" / "keybindings.json").string());
                }
            }
            ImGui::End();
        }
        
        // --- Command Palette (Ctrl+K) ---
        if (showCommandPalette) {
            ImGui::SetNextWindowSize(ImVec2(500.0f * uiScale, 400.0f * uiScale), ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
            if (ImGui::Begin("Command Palette", &showCommandPalette, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize)) {
                if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
                ImGui::SetNextItemWidth(-1);
                if (ImGui::InputTextWithHint("##cmdSearch", "Type command or formula (e.g. ADC, Buck, Matrix)...", commandSearch, sizeof(commandSearch))) {
                    commandSelectedIndex = 0;
                }
                ImGui::Separator();
                std::string searchLower = commandSearch;
                std::transform(searchLower.begin(), searchLower.end(), searchLower.begin(), ::tolower);
                int displayCount = 0;
                for (int i = 0; i < (int)allCommands.size(); ++i) {
                    std::string nameLower = allCommands[i].name;
                    std::string catLower = allCommands[i].category;
                    std::transform(nameLower.begin(), nameLower.end(), nameLower.begin(), ::tolower);
                    std::transform(catLower.begin(), catLower.end(), catLower.begin(), ::tolower);
                    bool match = searchLower.empty() || nameLower.find(searchLower) != std::string::npos ||
                                 catLower.find(searchLower) != std::string::npos;
                    if (!match) continue;
                    bool isSelected = (displayCount == commandSelectedIndex);
                    std::string displayText = allCommands[i].name + "  (" + allCommands[i].category + ")";
                    if (ImGui::Selectable(displayText.c_str(), isSelected)) {
                        activeTab = allCommands[i].tab;
                        if (allCommands[i].calcIndex >= 0) pendingElecCalc = allCommands[i].calcIndex;
                        showCommandPalette = false;
                    }
                    if (isSelected) ImGui::SetItemDefaultFocus();
                    ++displayCount;
                }
                if (displayCount == 0) ImGui::TextDisabled("No matching results.");
                if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) commandSelectedIndex = std::min(commandSelectedIndex + 1, std::max(displayCount - 1, 0));
                if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) commandSelectedIndex = std::max(commandSelectedIndex - 1, 0);
                if (ImGui::IsKeyPressed(ImGuiKey_Enter) && displayCount > 0) {
                    int cur = 0;
                    for (auto& cmd : allCommands) {
                        std::string nl = cmd.name;
                        std::transform(nl.begin(), nl.end(), nl.begin(), ::tolower);
                        bool m = searchLower.empty() || nl.find(searchLower) != std::string::npos;
                        if (!m) continue;
                        if (cur == commandSelectedIndex) {
                            activeTab = cmd.tab;
                            if (cmd.calcIndex >= 0) pendingElecCalc = cmd.calcIndex;
                            showCommandPalette = false;
                            break;
                        }
                        ++cur;
                    }
                }
                if (ImGui::IsKeyPressed(ImGuiKey_Escape)) showCommandPalette = false;
            }
            ImGui::End();
        }

        ImGui::Render();
        int display_w, display_h; glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h); glClearColor(0.075f, 0.085f, 0.105f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT); ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);
    }
    
    if (dc4d.computing && dc4d.future.valid()) dc4d.future.wait();
    if (dc4d.texture != 0) { glDeleteTextures(1, &dc4d.texture); dc4d.texture = 0; }
    if (selectedImageTexture != 0) glDeleteTextures(1, &selectedImageTexture);
    ImGui_ImplOpenGL3_Shutdown(); ImGui_ImplGlfw_Shutdown();
    ImPlot3D::DestroyContext(); ImPlot::DestroyContext(); ImGui::DestroyContext();
    glfwDestroyWindow(window); glfwTerminate();
    return 0;
}
