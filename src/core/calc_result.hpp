#pragma once
#include <cmath>
#include <string>
#include <sstream>
#include <iomanip>

namespace Vektorix {

// Shared result type for all calculator modules (electrical, RF, embedded).
struct CalcResult {
    double value = 0.0;
    std::string unit;
    std::string formula;
    std::string note;
    bool showEngineering = true;
    bool success = false;
    std::string errorMsg;
};

// Format angka ringkas (maks. 10 digit signifikan) untuk teks formula/catatan.
inline std::string fmtNumber(double value, int precision = 10) {
    std::ostringstream oss;
    oss << std::setprecision(precision) << std::defaultfloat << value;
    return oss.str();
}

} // namespace Vektorix