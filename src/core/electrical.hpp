#pragma once
#include <complex>
#include <cmath>
#include <string>
#include <sstream>
#include <iomanip>
#include <vector>
#include <numbers>

#include "calc_result.hpp"
#include "rf_math.hpp"

namespace Vektorix {

struct ComplexPhasor {
    std::complex<double> z;

    ComplexPhasor() : z(0.0, 0.0) {}
    ComplexPhasor(double r, double i) : z(r, i) {}
    ComplexPhasor(const std::complex<double>& c) : z(c) {}

    static ComplexPhasor fromPolar(double magnitude, double phaseDeg) {
        double rad = phaseDeg * (3.14159265358979323846 / 180.0);
        return ComplexPhasor(magnitude * std::cos(rad), magnitude * std::sin(rad));
    }

    double real() const { return z.real(); }
    double imag() const { return z.imag(); }
    double magnitude() const { return std::abs(z); }
    double phaseRad() const { return std::arg(z); }
    double phaseDeg() const { return std::arg(z) * (180.0 / 3.14159265358979323846); }

    ComplexPhasor operator+(const ComplexPhasor& o) const { return ComplexPhasor(z + o.z); }
    ComplexPhasor operator-(const ComplexPhasor& o) const { return ComplexPhasor(z - o.z); }
    ComplexPhasor operator*(const ComplexPhasor& o) const { return ComplexPhasor(z * o.z); }
    ComplexPhasor operator/(const ComplexPhasor& o) const { return ComplexPhasor(z / o.z); }

    // Z1 || Z2 = (Z1 * Z2) / (Z1 + Z2)
    static ComplexPhasor parallel(const ComplexPhasor& z1, const ComplexPhasor& z2) {
        std::complex<double> denom = z1.z + z2.z;
        if (std::abs(denom) < 1e-15) return ComplexPhasor(0.0, 0.0);
        return ComplexPhasor((z1.z * z2.z) / denom);
    }

    std::string toRectString(int precision = 4) const {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(precision);
        oss << z.real();
        if (z.imag() >= 0) oss << " + " << z.imag() << "j";
        else oss << " - " << -z.imag() << "j";
        return oss.str();
    }

    std::string toPolarString(int precision = 4) const {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(precision);
        oss << magnitude() << " < " << phaseDeg() << " deg";
        return oss.str();
    }
};

class ElectricalEngine {
public:
    // Konstanta Fisika dan Elektro
    static constexpr double EPSILON_0 = 8.8541878128e-12; // F/m
    static constexpr double MU_0      = 1.25663706212e-6;  // H/m
    static constexpr double Q_E       = 1.602176634e-19;   // Coulomb
    static constexpr double H_PLANCK  = 6.62607015e-34;    // J*s
    static constexpr double H_BAR     = 1.054571817e-34;   // J*s
    static constexpr double K_B       = 1.380649e-23;      // J/K
    static constexpr double C_LIGHT   = 299792458.0;       // m/s
    static constexpr double MASS_ELECTRON = 9.1093837015e-31;  // kg (massa elektron)
    static constexpr double MASS_PROTON   = 1.67262192369e-27;  // kg (massa proton)

    // Reaktansi & Impedansi
    static double inductiveReactance(double freqHz, double L_Henry) {
        return 2.0 * 3.14159265358979323846 * freqHz * L_Henry;
    }

    static double capacitiveReactance(double freqHz, double C_Farad) {
        if (freqHz <= 0.0 || C_Farad <= 0.0) return 0.0;
        return 1.0 / (2.0 * 3.14159265358979323846 * freqHz * C_Farad);
    }

    // Resonansi RLC Seri/Paralel: f0 = 1 / (2 * pi * sqrt(L * C))
    struct ResonanceResult {
        double f0 = 0.0;       // Hz
        double omega0 = 0.0;   // rad/s
        double Q = 0.0;        // Quality factor
        double bandwidth = 0.0;// Hz
    };

    static ResonanceResult rlcResonance(double R, double L, double C) {
        ResonanceResult res;
        if (L <= 0.0 || C <= 0.0) return res;
        res.omega0 = 1.0 / std::sqrt(L * C);
        res.f0 = res.omega0 / (2.0 * 3.14159265358979323846);
        if (R > 0.0) {
            res.Q = (res.omega0 * L) / R;
            res.bandwidth = res.f0 / res.Q;
        }
        return res;
    }

    // Analisis Daya AC (Single Phase)
    struct ACPowerResult {
        double realPower = 0.0;     // P (Watt)
        double reactivePower = 0.0; // Q (VAR)
        double apparentPower = 0.0; // S (VA)
        double powerFactor = 0.0;   // cos(phi)
        bool isLagging = true;      // Induktif (lagging) atau Kapasitif (leading)
    };

    static ACPowerResult calculateACPower(double Vrms, double Irms, double phaseDiffDeg) {
        ACPowerResult res;
        double rad = phaseDiffDeg * (3.14159265358979323846 / 180.0);
        res.apparentPower = Vrms * Irms;
        res.realPower = res.apparentPower * std::cos(rad);
        res.reactivePower = res.apparentPower * std::sin(rad);
        res.powerFactor = std::abs(std::cos(rad));
        res.isLagging = (phaseDiffDeg >= 0.0);
        return res;
    }

    // Konversi Wye (Y) ke Delta (Delta)
    // R_A = (R1*R2 + R2*R3 + R3*R1)/R1, dst
    struct DeltaWyeResult {
        double r1 = 0.0, r2 = 0.0, r3 = 0.0; // Wye
        double ra = 0.0, rb = 0.0, rc = 0.0; // Delta
    };

    static DeltaWyeResult wyeToDelta(double r1, double r2, double r3) {
        DeltaWyeResult res;
        res.r1 = r1; res.r2 = r2; res.r3 = r3;
        double num = r1 * r2 + r2 * r3 + r3 * r1;
        if (r1 > 0) res.ra = num / r1;
        if (r2 > 0) res.rb = num / r2;
        if (r3 > 0) res.rc = num / r3;
        return res;
    }

    static DeltaWyeResult deltaToWye(double ra, double rb, double rc) {
        DeltaWyeResult res;
        res.ra = ra; res.rb = rb; res.rc = rc;
        double denom = ra + rb + rc;
        if (denom > 0) {
            res.r1 = (rb * rc) / denom;
            res.r2 = (ra * rc) / denom;
            res.r3 = (ra * rb) / denom;
        }
        return res;
    }

    // Helper format Engineering Notation (Prefix SI)
    static std::string toEngineeringString(double val, const std::string& unit = "") {
        if (val == 0.0) return "0 " + unit;
        if (!std::isfinite(val)) return "NaN";

        const char* prefixes[] = {"f", "p", "n", "u", "m", "", "k", "M", "G", "T"};
        int exp3 = 0;
        double absVal = std::abs(val);

        if (absVal >= 1.0) {
            while (absVal >= 1000.0 && exp3 < 4) {
                absVal /= 1000.0;
                exp3++;
            }
        } else {
            while (absVal < 1.0 && exp3 > -5) {
                absVal *= 1000.0;
                exp3--;
            }
        }

        int index = exp3 + 5;
        if (index < 0) index = 0;
        if (index > 9) index = 9;

        double scaled = val / std::pow(10.0, exp3 * 3);
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(3) << scaled << " " << prefixes[index] << unit;
        return oss.str();
    }
};

// ---------------------------------------------------------------------------
// Kalkulator elektrikal terpadu (konversi & rumus praktis).
// Dipisah dari class ElectricalEngine di atas agar API lama (RLC, phasor,
// engineering notation) tetap utuh.
// ---------------------------------------------------------------------------
namespace ElectricalCalc {

enum class CircuitType { DC, AC_1PHASE, AC_3PHASE };

using CalcResult = Vektorix::CalcResult;
using Vektorix::fmtNumber;

inline CalcResult makeResult(double value, const char* unit, const char* formula) {
    CalcResult res;
    res.value = value;
    res.unit = unit;
    res.formula = formula;
    res.success = true;
    return res;
}

inline CalcResult makeError(const char* message) {
    CalcResult res;
    res.errorMsg = message;
    return res;
}

inline double phaseFactor(CircuitType type) {
    return (type == CircuitType::AC_3PHASE) ? std::sqrt(3.0) : 1.0;
}

inline double powerMultiplier(CircuitType type, double pf) {
    if (type == CircuitType::DC) return 1.0;
    return phaseFactor(type) * pf;
}

inline bool validPowerFactor(double pf) {
    return pf > 0.0 && pf <= 1.0;
}

// --- Power & arus ---------------------------------------------------------

inline CalcResult ampsToWatts(double amps, double volts, CircuitType type, double pf) {
    if (amps < 0.0 || volts < 0.0) return makeError("Arus dan tegangan tidak boleh negatif");
    if (type != CircuitType::DC && !validPowerFactor(pf))
        return makeError("Power factor harus di antara 0 dan 1");
    const double value = volts * amps * powerMultiplier(type, pf);
    const char* formula = (type == CircuitType::DC)
        ? "P(W) = V(V) x I(A)"
        : (type == CircuitType::AC_1PHASE
            ? "P(W) = V(V) x I(A) x PF"
            : "P(W) = sqrt(3) x V(V) x I(A) x PF");
    return makeResult(value, "W", formula);
}

inline CalcResult ampsToKw(double amps, double volts, CircuitType type, double pf) {
    CalcResult res = ampsToWatts(amps, volts, type, pf);
    if (!res.success) return res;
    res.value /= 1000.0;
    res.unit = "kW";
    res.formula = (type == CircuitType::DC)
        ? "P(kW) = V(V) x I(A) / 1000"
        : (type == CircuitType::AC_1PHASE
            ? "P(kW) = V(V) x I(A) x PF / 1000"
            : "P(kW) = sqrt(3) x V(V) x I(A) x PF / 1000");
    return res;
}

inline CalcResult ampsToVa(double amps, double volts, CircuitType type) {
    if (amps < 0.0 || volts < 0.0) return makeError("Arus dan tegangan tidak boleh negatif");
    const double value = volts * amps * phaseFactor(type);
    const char* formula = (type == CircuitType::AC_3PHASE)
        ? "S(VA) = sqrt(3) x V(V) x I(A)"
        : "S(VA) = V(V) x I(A)";
    return makeResult(value, "VA", formula);
}

inline CalcResult ampsToKva(double amps, double volts, CircuitType type) {
    CalcResult res = ampsToVa(amps, volts, type);
    if (!res.success) return res;
    res.value /= 1000.0;
    res.unit = "kVA";
    res.formula = (type == CircuitType::AC_3PHASE)
        ? "S(kVA) = sqrt(3) x V(V) x I(A) / 1000"
        : "S(kVA) = V(V) x I(A) / 1000";
    return res;
}

inline CalcResult wattsToAmps(double watts, double volts, CircuitType type, double pf) {
    if (watts < 0.0 || volts < 0.0) return makeError("Daya dan tegangan tidak boleh negatif");
    if (type != CircuitType::DC && !validPowerFactor(pf))
        return makeError("Power factor harus di antara 0 dan 1");
    const double multiplier = powerMultiplier(type, pf);
    if (volts == 0.0 || multiplier == 0.0)
        return makeError("Tegangan atau PF tidak boleh 0");
    const char* formula = (type == CircuitType::DC)
        ? "I(A) = P(W) / V(V)"
        : (type == CircuitType::AC_1PHASE
            ? "I(A) = P(W) / (V(V) x PF)"
            : "I(A) = P(W) / (sqrt(3) x V(V) x PF)");
    return makeResult(watts / (volts * multiplier), "A", formula);
}

inline CalcResult kwToAmps(double kw, double volts, CircuitType type, double pf) {
    CalcResult res = wattsToAmps(kw * 1000.0, volts, type, pf);
    if (res.success) {
        res.formula = (type == CircuitType::DC)
            ? "I(A) = P(kW) x 1000 / V(V)"
            : (type == CircuitType::AC_1PHASE
                ? "I(A) = P(kW) x 1000 / (V(V) x PF)"
                : "I(A) = P(kW) x 1000 / (sqrt(3) x V(V) x PF)");
    }
    return res;
}

inline CalcResult vaToWatts(double va, CircuitType type, double pf) {
    if (va < 0.0) return makeError("Daya semu tidak boleh negatif");
    if (type != CircuitType::DC && !validPowerFactor(pf))
        return makeError("Power factor harus di antara 0 dan 1");
    const double value = (type == CircuitType::DC) ? va : va * pf;
    return makeResult(value, "W", "P(W) = S(VA) x PF");
}

inline CalcResult kwToKva(double kw, double pf) {
    if (kw < 0.0) return makeError("Daya tidak boleh negatif");
    if (!validPowerFactor(pf)) return makeError("Power factor harus di antara 0 dan 1");
    return makeResult(kw / pf, "kVA", "S(kVA) = P(kW) / PF");
}

inline CalcResult kvaToKw(double kva, double pf) {
    if (kva < 0.0) return makeError("Daya semu tidak boleh negatif");
    if (!validPowerFactor(pf)) return makeError("Power factor harus di antara 0 dan 1");
    return makeResult(kva * pf, "kW", "P(kW) = S(kVA) x PF");
}

inline CalcResult kvaToAmps(double kva, double volts, CircuitType type) {
    if (kva < 0.0 || volts < 0.0) return makeError("Nilai tidak boleh negatif");
    const double denominator = volts * phaseFactor(type);
    if (denominator == 0.0) return makeError("Tegangan tidak boleh 0");
    const char* formula = (type == CircuitType::AC_3PHASE)
        ? "I(A) = S(kVA) x 1000 / (sqrt(3) x V(V))"
        : "I(A) = S(kVA) x 1000 / V(V)";
    return makeResult((kva * 1000.0) / denominator, "A", formula);
}

inline CalcResult wattsToKwh(double watts, double hours) {
    if (watts < 0.0 || hours < 0.0) return makeError("Daya dan waktu tidak boleh negatif");
    return makeResult((watts * hours) / 1000.0, "kWh",
                      "E(kWh) = P(W) x t(h) / 1000");
}

inline CalcResult kwhToWatts(double kwh, double hours) {
    if (kwh < 0.0) return makeError("Energi tidak boleh negatif");
    if (hours <= 0.0) return makeError("Waktu harus lebih besar dari 0");
    return makeResult((kwh * 1000.0) / hours, "W",
                      "P(W) = E(kWh) x 1000 / t(h)");
}

inline CalcResult hpToWatts(double hp) {
    if (hp < 0.0) return makeError("Horsepower tidak boleh negatif");
    return makeResult(hp * 746.0, "W", "P(W) = HP x 746");
}

inline CalcResult wattsToHp(double watts) {
    if (watts < 0.0) return makeError("Daya tidak boleh negatif");
    return makeResult(watts / 746.0, "HP", "HP = P(W) / 746");
}

// --- Hukum Ohm ------------------------------------------------------------

inline CalcResult voltsToAmps(double volts, double ohms) {
    if (volts < 0.0 || ohms < 0.0) return makeError("Nilai tidak boleh negatif");
    if (ohms == 0.0) return makeError("Resistansi tidak boleh 0");
    return makeResult(volts / ohms, "A", "I(A) = V(V) / R(Ohm)");
}

inline CalcResult ampsToVolts(double amps, double ohms) {
    if (amps < 0.0 || ohms < 0.0) return makeError("Nilai tidak boleh negatif");
    return makeResult(amps * ohms, "V", "V(V) = I(A) x R(Ohm)");
}

inline CalcResult voltsToWattsResistive(double volts, double ohms) {
    if (volts < 0.0 || ohms < 0.0) return makeError("Nilai tidak boleh negatif");
    if (ohms == 0.0) return makeError("Resistansi tidak boleh 0");
    return makeResult((volts * volts) / ohms, "W", "P(W) = V(V)^2 / R(Ohm)");
}

inline CalcResult ampsToWattsResistive(double amps, double ohms) {
    if (amps < 0.0 || ohms < 0.0) return makeError("Nilai tidak boleh negatif");
    return makeResult(amps * amps * ohms, "W", "P(W) = I(A)^2 x R(Ohm)");
}

// --- Baterai & energi -----------------------------------------------------

inline CalcResult mahToWh(double mah, double volts) {
    if (mah < 0.0 || volts < 0.0) return makeError("Nilai tidak boleh negatif");
    return makeResult((mah * volts) / 1000.0, "Wh",
                      "E(Wh) = Q(mAh) x V(V) / 1000");
}

inline CalcResult whToMah(double wh, double volts) {
    if (wh < 0.0 || volts < 0.0) return makeError("Nilai tidak boleh negatif");
    if (volts == 0.0) return makeError("Tegangan tidak boleh 0");
    return makeResult((wh * 1000.0) / volts, "mAh",
                      "Q(mAh) = E(Wh) x 1000 / V(V)");
}

inline CalcResult ahToWh(double ah, double volts) {
    if (ah < 0.0 || volts < 0.0) return makeError("Nilai tidak boleh negatif");
    return makeResult(ah * volts, "Wh", "E(Wh) = Q(Ah) x V(V)");
}

inline CalcResult whToAh(double wh, double volts) {
    if (wh < 0.0 || volts < 0.0) return makeError("Nilai tidak boleh negatif");
    if (volts == 0.0) return makeError("Tegangan tidak boleh 0");
    return makeResult(wh / volts, "Ah", "Q(Ah) = E(Wh) / V(V)");
}

inline CalcResult ahToCoulombs(double ah) {
    if (ah < 0.0) return makeError("Kapasitas tidak boleh negatif");
    return makeResult(ah * 3600.0, "C", "Q(C) = Q(Ah) x 3600");
}

inline CalcResult coulombsToAh(double coulombs) {
    if (coulombs < 0.0) return makeError("Muatan tidak boleh negatif");
    return makeResult(coulombs / 3600.0, "Ah", "Q(Ah) = Q(C) / 3600");
}

inline CalcResult voltsToJoules(double volts, double coulombs) {
    if (volts < 0.0 || coulombs < 0.0) return makeError("Nilai tidak boleh negatif");
    return makeResult(volts * coulombs, "J", "E(J) = V(V) x Q(C)");
}

// Runtime = kapasitas / beban x efisiensi (persen).
inline CalcResult batteryRuntime(double mah, double loadMa, double efficiencyPercent) {
    if (mah < 0.0 || loadMa < 0.0) return makeError("Nilai tidak boleh negatif");
    if (loadMa == 0.0) return makeError("Arus beban tidak boleh 0");
    if (efficiencyPercent <= 0.0 || efficiencyPercent > 100.0)
        return makeError("Efisiensi harus di antara 0 dan 100%");
    const double hours = (mah / loadMa) * (efficiencyPercent / 100.0);
    return makeResult(hours, "h",
                      "t(h) = Q(mAh) / I(mA) x efisiensi(%) / 100");
}

// C-rate = arus / kapasitas (1C berarti habis dalam 1 jam).
inline CalcResult batteryCRate(double currentMa, double capacityMah) {
    if (currentMa < 0.0 || capacityMah <= 0.0)
        return makeError("Arus >= 0 dan kapasitas > 0");
    const double cRate = currentMa / capacityMah;
    CalcResult res = makeResult(cRate, "C", "C = I(mA) / Q(mAh)");
    if (cRate > 0.0)
        res.note = "Runtime teoretis ~= " + fmtNumber(1.0 / cRate, 6) + " jam";
    return res;
}

// --- Embedded / praktis ---------------------------------------------------

inline CalcResult voltageDivider(double vin, double r1, double r2) {
    if (vin < 0.0 || r1 < 0.0 || r2 < 0.0) return makeError("Nilai tidak boleh negatif");
    if (r1 + r2 == 0.0) return makeError("R1 + R2 tidak boleh 0");
    return makeResult(vin * (r2 / (r1 + r2)), "V",
                      "Vout = Vin x R2 / (R1 + R2)");
}

inline CalcResult ledResistor(double vsource, double vled, double iledMa) {
    if (vsource < 0.0 || vled < 0.0 || iledMa < 0.0)
        return makeError("Nilai tidak boleh negatif");
    if (iledMa == 0.0) return makeError("Arus LED tidak boleh 0");
    if (vsource < vled) return makeError("Vsource harus >= Vled");
    return makeResult((vsource - vled) / (iledMa / 1000.0), "Ohm",
                      "R(Ohm) = (Vsource - Vled) / I(A)");
}

inline CalcResult dbmToMw(double dbm) {
    return makeResult(std::pow(10.0, dbm / 10.0), "mW",
                      "P(mW) = 10^(dBm / 10)");
}

inline CalcResult mwToDbm(double mw) {
    if (mw <= 0.0) return makeError("Daya harus lebih besar dari 0");
    return makeResult(10.0 * std::log10(mw), "dBm",
                      "dBm = 10 x log10(P(mW))");
}

// --- Sensor & ADC ---------------------------------------------------------

inline bool isWholeNumber(double v) {
    return std::abs(v - std::round(v)) < 1e-9;
}

inline bool validAdcBits(double bits, int& n) {
    if (!isWholeNumber(bits)) return false;
    n = static_cast<int>(std::lround(bits));
    return n >= 1 && n <= 32;
}

inline CalcResult adcResolution(double vRef, double bits) {
    if (vRef <= 0.0) return makeError("V_ref harus lebih besar dari 0");
    int n = 0;
    if (!validAdcBits(bits, n)) return makeError("Jumlah bit harus bulat 1-32");
    const double levels = std::pow(2.0, n) - 1.0;
    CalcResult res = makeResult(vRef / levels, "V/LSB",
                                "V_LSB = V_ref / (2^N - 1)");
    res.note = "Jumlah level = " + fmtNumber(levels, 15) +
               "; full-scale = " + fmtNumber(vRef) + " V";
    return res;
}

inline CalcResult adcCodeToVolt(double code, double vRef, double bits) {
    if (vRef <= 0.0) return makeError("V_ref harus lebih besar dari 0");
    int n = 0;
    if (!validAdcBits(bits, n)) return makeError("Jumlah bit harus bulat 1-32");
    const double levels = std::pow(2.0, n) - 1.0;
    if (code < 0.0 || code > levels)
        return makeError("Kode ADC di luar rentang 0..(2^N - 1)");
    CalcResult res = makeResult(code * vRef / levels, "V",
                                "V = kode x V_ref / (2^N - 1)");
    res.note = "Persentase full-scale = " +
               fmtNumber(100.0 * code / levels, 6) + " %";
    return res;
}

inline CalcResult adcDividerR1(double vInMax, double vAdcMax, double r2) {
    if (vAdcMax <= 0.0 || r2 <= 0.0)
        return makeError("V_adc_max dan R2 harus lebih besar dari 0");
    if (vInMax <= vAdcMax)
        return makeError("V_in_max harus lebih besar dari V_adc_max");
    CalcResult res = makeResult(r2 * (vInMax / vAdcMax - 1.0), "Ohm",
                                "R1 = R2 x (V_in_max / V_adc_max - 1)");
    res.note = "Arus pembagi ~= " +
               fmtNumber(1000.0 * vAdcMax / r2, 6) + " mA saat V_adc_max";
    return res;
}

// V_drop dalam mV (mis. 50 mV), I_max dalam A.
inline CalcResult shuntResistor(double vDropMv, double iMax) {
    if (vDropMv <= 0.0 || iMax <= 0.0)
        return makeError("V_drop dan I_max harus lebih besar dari 0");
    const double vDrop = vDropMv / 1000.0;
    CalcResult res = makeResult(vDrop / iMax, "Ohm",
                                "R_shunt = V_drop / I_max");
    const double power = vDrop * iMax;
    res.note = "Disipasi = " + fmtNumber(power, 6) +
               " W; pilih resistor minimal ~" +
               fmtNumber(power * 2.0, 6) + " W";
    return res;
}

// Loop arus industri 4-20 mA -> rentang tegangan pada R_load.
inline CalcResult currentLoop420(double rLoad) {
    if (rLoad <= 0.0) return makeError("R_load harus lebih besar dari 0");
    CalcResult res = makeResult(0.020 * rLoad, "V",
                                "V = I_loop x R_load (0.004 - 0.020 A)");
    res.note = "Rentang 4-20 mA = " + fmtNumber(0.004 * rLoad, 6) + " V .. " +
               fmtNumber(0.020 * rLoad, 6) + " V";
    return res;
}

// Pull-up I2C maksimum: Rp_max = tr / (0.8473 x C_bus), tr dalam ns, C dalam pF.
inline CalcResult i2cPullupMax(double trNs, double cBusPf) {
    if (trNs <= 0.0 || cBusPf <= 0.0)
        return makeError("Rise time dan C_bus harus lebih besar dari 0");
    const double rKohm = (trNs / cBusPf) / 0.8473;
    CalcResult res = makeResult(rKohm * 1000.0, "Ohm",
                                "Rp_max = tr / (0.8473 x C_bus)");
    res.note = "Rp_max = " + fmtNumber(rKohm, 6) +
               " kOhm (tr " + fmtNumber(trNs, 6) + " ns, C_bus " +
               fmtNumber(cBusPf, 6) + " pF)";
    return res;
}

// Oversampling: setiap 4x sampel menambah ~1 bit efektif (SNR +6.02 dB).
inline CalcResult adcOversampling(double baseBits, double extraBits) {
    int base = 0, extra = 0;
    if (!isWholeNumber(baseBits) || !isWholeNumber(extraBits))
        return makeError("Jumlah bit harus bilangan bulat");
    base = static_cast<int>(std::lround(baseBits));
    extra = static_cast<int>(std::lround(extraBits));
    if (base < 1 || base > 32) return makeError("Base bit harus 1-32");
    if (extra < 0 || extra > 8)
        return makeError("Extra bit harus 0-8 (hardware standar)");
    const double osr = std::pow(4.0, extra);
    const double snrGain = 6.02 * extra;
    CalcResult res = makeResult(osr, "samples",
                                "OSR = 4^w, SNR gain = 6.02 x w (dB)");
    res.note = "Resolusi efektif: " + fmtNumber(base + extra, 6) +
               "-bit. Peningkatan SNR: +" + fmtNumber(snrGain, 6) +
               " dB. Rata-ratakan " + fmtNumber(osr, 15) + " sampel";
    return res;
}

// Kalibrasi 2 titik: Y = m x X + b, m = slope, b = offset.
inline CalcResult sensorCalibration(double raw1, double act1, double raw2,
                                    double act2) {
    if (std::abs(raw2 - raw1) < 1e-9)
        return makeError("Raw 1 dan Raw 2 tidak boleh sama");
    const double m = (act2 - act1) / (raw2 - raw1);
    const double b = act1 - m * raw1;
    CalcResult res = makeResult(m, "unit/ADC", "Y = m x X + b");
    res.showEngineering = false;
    res.note = "Offset (b) = " + fmtNumber(b, 10) +
               " unit. Firmware: nilai = (" + fmtNumber(m, 10) +
               " x raw) + (" + fmtNumber(b, 10) + ")";
    return res;
}

// --- PCB Design -----------------------------------------------------------

// IPC-2221: A(mils^2) = (I / (k x dT^b))^(1/c), lebar = A / tebal tembaga.
inline CalcResult ipcTraceWidth(double current, double tempRise,
                                double copperOz, bool internalLayer) {
    if (current <= 0.0 || tempRise <= 0.0 || copperOz <= 0.0)
        return makeError("Arus, kenaikan suhu, dan tebal Cu harus > 0");
    const double k = internalLayer ? 0.024 : 0.048;
    const double b = 0.44;
    const double c = 0.725;
    const double areaMils2 =
        std::pow(current / (k * std::pow(tempRise, b)), 1.0 / c);
    const double thicknessMils = copperOz * 1.378;
    const double widthMils = areaMils2 / thicknessMils;
    CalcResult res = makeResult(widthMils * 0.0254, "mm",
                                "W = [(I / (k x dT^0.44))^(1/0.725)] / (oz x 1.378)");
    res.note = std::string(internalLayer ? "Internal" : "External") +
               ": lebar minimum = " + fmtNumber(widthMils, 6) +
               " mils; area = " + fmtNumber(areaMils2, 6) +
               " mils^2; tebal Cu = " + fmtNumber(thicknessMils, 6) + " mils";
    return res;
}

// Kapasitas arus via (barrel) dengan pendekatan IPC-2221.
inline CalcResult viaCurrent(double diameterMm, double platingUm,
                             double tempRise) {
    if (diameterMm <= 0.0 || platingUm <= 0.0 || tempRise <= 0.0)
        return makeError("Diameter, plating, dan dT harus > 0");
    const double areaMm2 = std::numbers::pi * diameterMm * (platingUm / 1000.0);
    const double areaMils2 = areaMm2 / 0.00064516;
    const double iMax = 0.048 * std::pow(tempRise, 0.44) *
                        std::pow(areaMils2, 0.725);
    CalcResult res = makeResult(iMax, "A",
                                "I_max = 0.048 x dT^0.44 x A_barrel^0.725");
    res.note = "Area barrel = " + fmtNumber(areaMm2, 6) + " mm^2 (" +
               fmtNumber(areaMils2, 6) + " mils^2)";
    return res;
}

// Microstrip impedance (IPC-2141): Z0 = 87/sqrt(Er+1.41) x ln(5.98H/(0.8W+T)).
inline CalcResult microstripZ0(double hMm, double wMm, double tMm, double er) {
    if (hMm <= 0.0 || wMm <= 0.0 || tMm < 0.0)
        return makeError("H dan W harus > 0, T tidak boleh negatif");
    if (er <= 1.0) return makeError("Konstanta dielektrik (Er) harus > 1");
    const double ratio = 5.98 * hMm / (0.8 * wMm + tMm);
    if (ratio <= 0.0) return makeError("Geometri trace tidak valid");
    const double z0 = (87.0 / std::sqrt(er + 1.41)) * std::log(ratio);
    CalcResult res = makeResult(z0, "Ohm",
                                "Z0 = 87/sqrt(Er+1.41) x ln(5.98H / (0.8W + T))");
    const double wh = wMm / hMm;
    res.note = "W/H = " + fmtNumber(wh, 4) +
               (wh >= 0.1 && wh <= 2.0
                    ? " (dalam rentang akurasi 0.1-2.0)"
                    : " (di luar rentang akurasi 0.1-2.0, hasil perkiraan)");
    return res;
}

// Resistansi trace tembaga + jatuh tegangan pada arus tertentu.
inline CalcResult traceResistance(double lengthMm, double widthMm,
                                  double copperOz, double currentA) {
    if (lengthMm <= 0.0 || widthMm <= 0.0 || copperOz <= 0.0)
        return makeError("Panjang, lebar, dan tebal Cu harus > 0");
    if (currentA < 0.0) return makeError("Arus tidak boleh negatif");
    constexpr double rho = 1.72e-8;   // Ohm.m (tembaga)
    const double thicknessM = copperOz * 35e-6;
    const double resistance = rho * (lengthMm / 1000.0) /
                              ((widthMm / 1000.0) * thicknessM);
    CalcResult res = makeResult(resistance, "Ohm",
                                "R = rho x L / (W x t); rho = 1.72e-8 Ohm.m");
    const double vDrop = currentA * resistance;
    res.note = "Pada " + fmtNumber(currentA, 6) + " A: V_drop = " +
               fmtNumber(vDrop * 1000.0, 6) + " mV, P = " +
               fmtNumber(vDrop * currentA * 1000.0, 6) + " mW";
    return res;
}

// Annular ring = (pad - drill)/2 - toleransi fabrikasi.
inline CalcResult annularRing(double padDia, double drillDia, double fabTol) {
    if (padDia <= 0.0 || drillDia <= 0.0)
        return makeError("Diameter pad dan drill harus > 0");
    if (padDia <= drillDia)
        return makeError("Diameter pad harus lebih besar dari drill");
    if (fabTol < 0.0) return makeError("Toleransi fabrikasi tidak boleh negatif");
    const double nominal = (padDia - drillDia) / 2.0;
    const double actual = nominal - fabTol;
    CalcResult res = makeResult(actual, "mm",
                                "Ring = (Pad - Drill) / 2 - Toleransi_Fab");
    res.note = actual < 0.05
        ? "PERINGATAN: ring efektif < 0.05 mm, risiko break-out tinggi!"
        : "Nominal ring = " + fmtNumber(nominal, 6) +
              " mm; aman untuk fabrikasi standar";
    return res;
}

// --- Thermal --------------------------------------------------------------

// Tj = Ta + P x Rth_JA; tjMax (opsional) untuk cek margin.
inline CalcResult junctionTemperature(double tAmbient, double power,
                                      double rthJa, double tjMax) {
    if (power < 0.0) return makeError("Disipasi daya tidak boleh negatif");
    if (rthJa <= 0.0) return makeError("Rth_JA harus lebih besar dari 0");
    const double tj = tAmbient + power * rthJa;
    CalcResult res = makeResult(tj, "degC", "Tj = Ta + (P x Rth_JA)");
    res.showEngineering = false;
    if (tjMax > 0.0) {
        const double margin = tjMax - tj;
        res.note = margin >= 0.0
            ? "Margin ke Tj_max (" + fmtNumber(tjMax, 6) + " degC) = " +
                  fmtNumber(margin, 4) + " degC (aman)"
            : "MELEBIHI Tj_max (" + fmtNumber(tjMax, 6) + " degC) sebesar " +
                  fmtNumber(-margin, 4) + " degC!";
    }
    return res;
}

// --- Power elektronika ----------------------------------------------------

inline CalcResult buckDutyCycle(double vin, double vout, double vd) {
    if (vin <= 0.0 || vout <= 0.0)
        return makeError("Vin dan Vout harus lebih besar dari 0");
    if (vd < 0.0) return makeError("Tegangan diode (Vd) tidak boleh negatif");
    if (vout >= vin) return makeError("Vout harus lebih kecil dari Vin (buck)");
    const double duty = (vout + vd) / (vin + vd);
    CalcResult res = makeResult(duty, "",
                                "D = (Vout + Vd) / (Vin + Vd)");
    res.showEngineering = false;
    res.note = "Duty cycle = " + fmtNumber(duty * 100.0, 6) +
               " % (asumsi CCM, Vd = jatuh tegangan diode)";
    return res;
}

inline CalcResult boostDutyCycle(double vin, double vout, double vd) {
    if (vin <= 0.0 || vout <= 0.0)
        return makeError("Vin dan Vout harus lebih besar dari 0");
    if (vd < 0.0) return makeError("Tegangan diode (Vd) tidak boleh negatif");
    if (vout <= vin) return makeError("Vout harus lebih besar dari Vin (boost)");
    if (vd >= vin || vd >= vout)
        return makeError("Vd harus lebih kecil dari Vin dan Vout");
    const double duty = 1.0 - (vin - vd) / (vout - vd);
    CalcResult res = makeResult(duty, "",
                                "D = 1 - (Vin - Vd) / (Vout - Vd)");
    res.showEngineering = false;
    res.note = "Duty cycle = " + fmtNumber(duty * 100.0, 6) +
               " % (asumsi CCM, Vd = jatuh tegangan diode)";
    return res;
}

// --- Sensor lanjutan ------------------------------------------------------
// NTC Steinhart-Hart (3 koefisien): 1/T = A + B ln(R) + C (ln R)^3.
inline CalcResult ntcSteinhartHart(double rMeas, double a, double b, double c) {
    if (rMeas <= 0.0)
        return makeError("Resistansi NTC harus lebih besar dari 0");
    const double lnR = std::log(rMeas);
    const double invT = a + b * lnR + c * lnR * lnR * lnR;
    if (invT <= 0.0)
        return makeError("Hasil suhu tidak valid (cek koefisien A/B/C)");
    CalcResult res = makeResult(1.0 / invT - 273.15, "degC",
                                "1/T = A + B x ln(R) + C x ln(R)^3");
    res.showEngineering = false;
    res.note = "Lebih presisi daripada rumus Beta (2 koefisien); koefisien dari datasheet NTC";
    return res;
}

// Load cell / strain gauge: berat dari tegangan terukur (mV) pada eksitasi tertentu.
inline CalcResult loadCellWeight(double vExc, double sensMvV, double capacityKg,
                                 double measuredMv) {
    if (vExc <= 0.0 || sensMvV <= 0.0 || capacityKg <= 0.0)
        return makeError("Eksitasi, sensitivitas, dan kapasitas harus > 0");
    const double ratedMv = vExc * sensMvV;   // tegangan full-scale dalam mV
    const double load = (measuredMv / ratedMv) * capacityKg;
    CalcResult res = makeResult(load, "kg",
                                "Berat = (V_meas / V_exc) x (1000 / Sens) x Kapasitas");
    res.note = "Full-scale = " + fmtNumber(ratedMv, 8) + " mV untuk " +
               fmtNumber(capacityKg, 6) + " kg; terukur " +
               fmtNumber(100.0 * measuredMv / ratedMv, 6) + " % FS";
    return res;
}

// NTC beta equation. R0 = resistansi pada 25 degC, B = konstanta beta.
inline CalcResult ntcBeta(double r0, double beta, double rMeas) {
    if (r0 <= 0.0 || beta <= 0.0 || rMeas <= 0.0)
        return makeError("R0, Beta, dan R harus lebih besar dari 0");
    constexpr double t0Kelvin = 298.15;
    const double invT = 1.0 / t0Kelvin +
                        (1.0 / beta) * std::log(rMeas / r0);
    if (invT <= 0.0)
        return makeError("Kombinasi nilai menghasilkan suhu tidak valid");
    CalcResult res = makeResult(1.0 / invT - 273.15, "degC",
                                "T = 1 / (1/T0 + (1/B) x ln(R/R0)) - 273.15");
    res.showEngineering = false;
    res.note = "T0 = 25 degC (298.15 K); gunakan R0 dan Beta dari datasheet NTC";
    return res;
}

// Skala loop arus 4-20 mA ke rentang engineering (mis. 0-100 %).
inline CalcResult currentLoopScaling(double iMeasMa, double rangeMin,
                                     double rangeMax) {
    if (rangeMax == rangeMin)
        return makeError("Range min dan max tidak boleh sama");
    if (iMeasMa < 0.0 || iMeasMa > 25.0)
        return makeError("Arus loop harus di antara 0 dan 25 mA");
    const double value =
        (iMeasMa - 4.0) / 16.0 * (rangeMax - rangeMin) + rangeMin;
    CalcResult res = makeResult(value, "",
                                "Nilai = (I - 4) / 16 x (Max - Min) + Min");
    res.showEngineering = false;
    res.note = (iMeasMa < 4.0 || iMeasMa > 20.0)
        ? "PERINGATAN: arus di luar rentang 4-20 mA (under/over-range)"
        : "Arus dalam rentang normal 4-20 mA";
    return res;
}

// PT100 Callendar-Van Dusen (T >= 0 degC): R = R0 x (1 + A T + B T^2).
inline CalcResult pt100Temperature(double rMeas) {
    if (rMeas <= 0.0)
        return makeError("Resistansi PT100 harus lebih besar dari 0");
    constexpr double r0 = 100.0;
    constexpr double a = 3.9083e-3;
    constexpr double b = -5.775e-7;
    const double disc = a * a - 4.0 * b * (1.0 - rMeas / r0);
    if (disc < 0.0)
        return makeError("Resistansi di luar rentang PT100 yang valid");
    const double t = (-a + std::sqrt(disc)) / (2.0 * b);
    CalcResult res = makeResult(t, "degC",
                                "R = R0 x (1 + A x T + B x T^2), R0 = 100 Ohm");
    res.showEngineering = false;
    res.note = "A = 3.9083e-3, B = -5.775e-7; akurat untuk T >= 0 degC";
    return res;
}

// Pembagi tegangan worst-case dengan toleransi resistor simetris.
inline CalcResult dividerWorstCase(double vin, double r1, double r2,
                                   double tolPercent) {
    if (vin < 0.0 || r1 <= 0.0 || r2 <= 0.0)
        return makeError("Vin >= 0 dan R1, R2 harus > 0");
    if (tolPercent < 0.0 || tolPercent >= 100.0)
        return makeError("Toleransi harus di antara 0 dan 100 %");
    const double t = tolPercent / 100.0;
    const double r1Min = r1 * (1.0 - t), r1Max = r1 * (1.0 + t);
    const double r2Min = r2 * (1.0 - t), r2Max = r2 * (1.0 + t);
    const double vNom = vin * r2 / (r1 + r2);
    const double vMin = vin * r2Min / (r1Max + r2Min);
    const double vMax = vin * r2Max / (r1Min + r2Max);
    CalcResult res = makeResult(vNom, "V",
                                "Vout = Vin x R2 / (R1 + R2); R1, R2 +/- toleransi");
    res.note = "Vout min = " + fmtNumber(vMin, 8) + " V, max = " +
               fmtNumber(vMax, 8) + " V (toleransi " +
               fmtNumber(tolPercent, 4) + " %)";
    return res;
}

// R1 pada divider feedback: Vout = Vref x (1 + R1/R2).
inline CalcResult feedbackDividerR1(double voutTarget, double vref,
                                    double rBottom) {
    if (voutTarget <= 0.0 || vref <= 0.0 || rBottom <= 0.0)
        return makeError("Tegangan dan resistor harus lebih dari 0");
    if (voutTarget <= vref)
        return makeError("Vout target harus lebih besar dari Vref");
    const double rTop = rBottom * (voutTarget / vref - 1.0);
    CalcResult res = makeResult(rTop, "Ohm",
                                "R1 = R2 x (Vout / Vref - 1)");
    res.note = "Rasio R1/R2 = " + fmtNumber(voutTarget / vref - 1.0, 6) +
               "; gunakan resistor presisi (0.1%) untuk akurasi tinggi";
    return res;
}

// Induktor buck: L = (Vin - Vout) x Vout / (Vin x fsw x I_ripple).
inline CalcResult buckInductor(double vin, double vout, double fswKhz,
                               double iRipple) {
    if (vin <= 0.0 || vout <= 0.0 || fswKhz <= 0.0 || iRipple <= 0.0)
        return makeError("Semua input harus lebih besar dari 0");
    if (vout >= vin) return makeError("Vout harus lebih kecil dari Vin (buck)");
    const double fsw = fswKhz * 1000.0;
    const double lMicro = ((vin - vout) * vout) / (vin * fsw * iRipple) * 1e6;
    CalcResult res = makeResult(lMicro, "uH",
                                "L = (Vin - Vout) x Vout / (Vin x fsw x I_ripple)");
    res.note = "Pilih induktor standar >= " + fmtNumber(lMicro, 8) +
               " uH; rating saturasi Isat harus > I_out + I_ripple/2";
    return res;
}

// Induktor boost: L = Vin x (Vout - Vin) / (Vout x fsw x I_ripple).
inline CalcResult boostInductor(double vin, double vout, double fswKhz,
                                double iRipple) {
    if (vin <= 0.0 || vout <= 0.0 || fswKhz <= 0.0 || iRipple <= 0.0)
        return makeError("Semua input harus lebih besar dari 0");
    if (vout <= vin) return makeError("Vout harus lebih besar dari Vin (boost)");
    const double fsw = fswKhz * 1000.0;
    const double lMicro = (vin * (vout - vin)) / (vout * fsw * iRipple) * 1e6;
    CalcResult res = makeResult(lMicro, "uH",
                                "L = Vin x (Vout - Vin) / (Vout x fsw x I_ripple)");
    res.note = "Pilih induktor >= " + fmtNumber(lMicro, 8) +
               " uH; rating arus DC harus > arus input (bukan arus output)";
    return res;
}

// Konfigurasi register timer PWM 16-bit (STM32/AVR style).
inline CalcResult pwmTimerConfig(double clkMhz, double prescaler,
                                 double pwmFreqKhz, double dutyPercent) {
    if (clkMhz <= 0.0 || pwmFreqKhz <= 0.0)
        return makeError("F_clk dan F_pwm harus lebih besar dari 0");
    if (!isWholeNumber(prescaler))
        return makeError("Prescaler harus bilangan bulat");
    const int psc = static_cast<int>(std::lround(prescaler));
    if (psc < 1) return makeError("Prescaler minimal 1");
    if (dutyPercent < 0.0 || dutyPercent > 100.0)
        return makeError("Duty cycle harus di antara 0 dan 100 %");
    const double arrExact =
        clkMhz * 1e6 / (static_cast<double>(psc) * pwmFreqKhz * 1000.0) - 1.0;
    if (arrExact < 0.0 || arrExact > 65535.0)
        return makeError("ARR di luar batas 16-bit (0-65535); ubah prescaler/frekuensi");
    const long arr = std::lround(arrExact);
    const long ccr = std::lround(static_cast<double>(arr + 1) *
                                 dutyPercent / 100.0);
    CalcResult res = makeResult(static_cast<double>(arr), "ARR",
                                "ARR = (F_clk / (Prescaler x F_pwm)) - 1");
    res.showEngineering = false;
    res.note = "ARR = " + std::to_string(arr) + ", CCR = " +
               std::to_string(ccr) + ", resolusi efektif = " +
               fmtNumber(std::log2(static_cast<double>(arr + 1)), 6) + " bit";
    return res;
}

// Kapasitor output buck: C = dI_L / (8 x fsw x dV_out).
inline CalcResult buckOutputCap(double iRipple, double fswKhz,
                                double vRippleMv) {
    if (iRipple <= 0.0 || fswKhz <= 0.0 || vRippleMv <= 0.0)
        return makeError("Input harus lebih besar dari 0");
    const double fsw = fswKhz * 1000.0;
    const double vRipple = vRippleMv / 1000.0;
    const double cMicro = iRipple / (8.0 * fsw * vRipple) * 1e6;
    CalcResult res = makeResult(cMicro, "uF",
                                "C_out = dI_L / (8 x fsw x dV_out)");
    res.note = "Gunakan kapasitor rating tegangan >= 1.5x tegangan output dan Low-ESR";
    return res;
}

// Kapasitor output boost: C = (I_out x D) / (fsw x dV_out), D ideal = 1 - Vin/Vout.
inline CalcResult boostOutputCap(double vin, double vout, double iOut,
                                 double fswKhz, double vRippleMv) {
    if (vin <= 0.0 || vout <= 0.0 || iOut <= 0.0 || fswKhz <= 0.0 ||
        vRippleMv <= 0.0)
        return makeError("Input harus lebih besar dari 0");
    if (vout <= vin) return makeError("Vout harus lebih besar dari Vin (boost)");
    const double fsw = fswKhz * 1000.0;
    const double vRipple = vRippleMv / 1000.0;
    const double duty = 1.0 - vin / vout;
    const double cMicro = (iOut * duty) / (fsw * vRipple) * 1e6;
    CalcResult res = makeResult(cMicro, "uF",
                                "C_out = (I_out x D) / (fsw x dV_out); D = 1 - Vin/Vout");
    res.note = "Duty ideal = " + fmtNumber(duty * 100.0, 6) +
               "%; kapasitor boost menanggung ripple RMS tinggi, gunakan Low-ESR";
    return res;
}

// Efisiensi konverter: eta = Pout / Pin x 100.
inline CalcResult converterEfficiency(double vin, double iin, double vout,
                                      double iout) {
    if (vin <= 0.0 || iin <= 0.0 || vout <= 0.0 || iout <= 0.0)
        return makeError("Input harus lebih besar dari 0");
    const double pIn = vin * iin;
    const double pOut = vout * iout;
    if (pOut > pIn)
        return makeError("Pout > Pin (periksa kembali hasil pengukuran)");
    const double eff = pOut / pIn * 100.0;
    CalcResult res = makeResult(eff, "%",
                                "eta = (Vout x Iout) / (Vin x Iin) x 100");
    res.showEngineering = false;
    res.note = "Daya hilang (loss) = " + fmtNumber(pIn - pOut, 6) +
               " W (switching + konduksi + core loss)";
    return res;
}

// Decode timer input capture: frekuensi & duty dari ARR/CCR.
inline CalcResult timerInputCapture(double clkMhz, double prescaler,
                                    double arr, double ccr) {
    if (clkMhz <= 0.0) return makeError("F_clk harus lebih besar dari 0");
    if (!isWholeNumber(prescaler) || !isWholeNumber(arr) ||
        !isWholeNumber(ccr))
        return makeError("Prescaler, ARR, dan CCR harus bilangan bulat");
    const long psc = std::lround(prescaler);
    const long arrReg = std::lround(arr);
    const long ccrReg = std::lround(ccr);
    if (psc < 1) return makeError("Prescaler minimal 1");
    if (arrReg < 1) return makeError("ARR harus lebih besar dari 0");
    if (ccrReg < 0 || ccrReg > arrReg)
        return makeError("CCR harus di antara 0 dan ARR");
    const double freqKhz = clkMhz * 1000.0 /
                           (static_cast<double>(psc) *
                            static_cast<double>(arrReg + 1));
    const double duty = static_cast<double>(ccrReg) /
                        static_cast<double>(arrReg + 1) * 100.0;
    CalcResult res = makeResult(freqKhz, "kHz",
                                "F = F_clk / (Prescaler x (ARR + 1))");
    res.note = "Duty Cycle = " + fmtNumber(duty, 6) +
               "%; pastikan filter RC pada pin input capture memadai";
    return res;
}

// --- Filter & kontrol -----------------------------------------------------

// PID anti-windup: batas integral agar P_term + I_term tidak melebihi output.
inline CalcResult pidAntiWindup(double kp, double ki, double maxOutput,
                                double minOutput) {
    if (kp <= 0.0 || ki <= 0.0 || maxOutput <= minOutput)
        return makeError("Kp, Ki > 0 dan Max > Min");
    const double iMax = maxOutput / ki;
    const double iMin = minOutput / ki;
    CalcResult res = makeResult(iMax, "Integral Limit",
                                "I_max = Output_max / Ki, I_min = Output_min / Ki");
    res.showEngineering = false;
    res.note = "Clamp I_term di firmware:\nif (I_term > " +
               fmtNumber(iMax, 6) + ") I_term = " + fmtNumber(iMax, 6) + ";\n" +
               "if (I_term < " + fmtNumber(iMin, 6) + ") I_term = " +
               fmtNumber(iMin, 6) + ";";
    return res;
}

// Trace L/C microstrip per inch (IPC-2141) — model fisik transmission line.
inline CalcResult traceLC(double traceWidthMm, double dielectricHeightMm,
                          double traceThickMm, double er) {
    if (traceWidthMm <= 0.0 || dielectricHeightMm <= 0.0 ||
        traceThickMm <= 0.0 || er <= 1.0)
        return makeError("Input tidak valid (Er harus > 1)");
    const double wMils = traceWidthMm * 39.3701;
    const double hMils = dielectricHeightMm * 39.3701;
    const double tMils = traceThickMm * 39.3701;
    const double ratio = 5.98 * hMils / (0.8 * wMils + tMils);
    if (ratio <= 1.0) return makeError("Geometri trace tidak valid (ratio <= 1)");
    const double cPF_inch =
        (0.67 * (er + 1.41)) / std::log(ratio);
    const double z0 = (87.0 / std::sqrt(er + 1.41)) * std::log(ratio);
    const double erEff = (er + 1.0) / 2.0;
    const double lNH_inch = z0 * std::sqrt(erEff) / 11.8;
    CalcResult res = makeResult(lNH_inch, "nH/inch",
                                "L = Z0 x sqrt(Er_eff) / 11.8,  "
                                "C = 0.67(Er+1.41) / ln(5.98h/(0.8w+t))");
    res.note = "Kapasitansi = " + fmtNumber(cPF_inch, 6) + " pF/inch.\n" +
               "Impedansi (Z0) = " + fmtNumber(z0, 6) + " Ohm.\n" +
               "Propagation delay = " + fmtNumber(std::sqrt(erEff) * 85.0, 3) +
               " ps/inch.";
    return res;
}

// Kapasitor output buck: I_rms dan rugi daya ESR.
inline CalcResult buckCapRmsLoss(double iRipple, double esrMilliOhm) {
    if (iRipple <= 0.0 || esrMilliOhm < 0.0)
        return makeError("Arus > 0, ESR >= 0");
    const double iRms = iRipple / std::sqrt(12.0);
    const double esrOhm = esrMilliOhm / 1000.0;
    const double pLoss = iRms * iRms * esrOhm;
    CalcResult res = makeResult(pLoss, "W",
                                "I_rms = dI_L / sqrt(12),  P_ESR = I_rms^2 x ESR");
    res.note = "I_rms = " + fmtNumber(iRms, 6) + " A.\n" +
               "Pilih kapasitor rating ripple current > " +
               fmtNumber(iRms, 6) + " A.";
    return res;
}

// Boost cap ESR loss: I_rms = I_out * sqrt(D/(1-D)), D = 1 - Vin/Vout.
inline CalcResult boostCapRmsLoss(double vin, double vout, double iout,
                                  double esrMilliOhm) {
    if (vin <= 0.0 || vout <= 0.0 || iout <= 0.0 || esrMilliOhm < 0.0)
        return makeError("Input tidak valid");
    if (vout <= vin) return makeError("Vout harus lebih besar dari Vin (boost)");
    const double duty = 1.0 - vin / vout;
    const double iRms = iout * std::sqrt(duty / (1.0 - duty));
    const double esrOhm = esrMilliOhm / 1000.0;
    const double pLoss = iRms * iRms * esrOhm;
    CalcResult res = makeResult(pLoss, "W",
                                "I_rms = I_out x sqrt(D/(1-D)), P_ESR = I_rms^2 x ESR");
    res.note = "I_rms = " + fmtNumber(iRms, 6) + " A. Duty = " +
               fmtNumber(duty * 100.0, 6) + "%.\n" +
               "Boost butuh kapasitor Low-ESR dengan rating ripple current tinggi.";
    return res;
}

// Differential pair impedance: Z_diff = 2 x Z0 x (1 - 0.48 x exp(-0.96 x s/h)).
inline CalcResult diffPairImpedance(double z0, double spacingMm,
                                    double dielectricHeightMm) {
    if (z0 <= 0.0 || spacingMm <= 0.0 || dielectricHeightMm <= 0.0)
        return makeError("Input harus lebih besar dari 0");
    const double sMils = spacingMm * 39.3701;
    const double hMils = dielectricHeightMm * 39.3701;
    const double couplingFactor = 0.48 * std::exp(-0.96 * (sMils / hMils));
    const double zdiff = 2.0 * z0 * (1.0 - couplingFactor);
    CalcResult res = makeResult(zdiff, "Ohm",
                                "Z_diff = 2 x Z0 x (1 - 0.48 x e^(-0.96 x s/h))");
    res.note = "Target umum: 90 Ohm (USB), 100 Ohm (Ethernet/CAN).\n" +
               std::string("Spacing (s) = ") + fmtNumber(spacingMm, 6) + " mm, h = " +
               fmtNumber(dielectricHeightMm, 6) + " mm.";
    return res;
}

// --- Komponen standar (E24/E96) ------------------------------------------

// Mencari nilai resistor standar E24 (tol 5%) atau E96 (tol 1%) terdekat.
inline CalcResult findNearestStandardResistor(double targetOhm, int series) {
    if (targetOhm <= 0.0) return makeError("Target harus > 0");
    if (series != 24 && series != 96) series = 24;

    static const double e24[] = {
        1.0, 1.1, 1.2, 1.3, 1.5, 1.6, 1.8, 2.0, 2.2, 2.4, 2.7, 3.0,
        3.3, 3.6, 3.9, 4.3, 4.7, 5.1, 5.6, 6.2, 6.8, 7.5, 8.2, 9.1
    };
    static const double e96[] = {
        1.00, 1.02, 1.05, 1.07, 1.10, 1.13, 1.15, 1.18, 1.21, 1.24, 1.27, 1.30,
        1.33, 1.37, 1.40, 1.43, 1.47, 1.50, 1.54, 1.58, 1.62, 1.65, 1.69, 1.74,
        1.78, 1.82, 1.87, 1.91, 1.96, 2.00, 2.05, 2.10, 2.15, 2.21, 2.26, 2.32,
        2.37, 2.43, 2.49, 2.55, 2.61, 2.67, 2.74, 2.80, 2.87, 2.94, 3.01, 3.09,
        3.16, 3.24, 3.32, 3.40, 3.48, 3.57, 3.65, 3.74, 3.83, 3.92, 4.02, 4.12,
        4.22, 4.32, 4.42, 4.53, 4.64, 4.75, 4.87, 4.99, 5.11, 5.23, 5.36, 5.49,
        5.62, 5.76, 5.90, 6.04, 6.19, 6.34, 6.49, 6.65, 6.81, 6.98, 7.15, 7.32,
        7.50, 7.68, 7.87, 8.06, 8.25, 8.45, 8.66, 8.87, 9.09, 9.31, 9.53, 9.76
    };

    const double* arr = (series == 96) ? e96 : e24;
    const int count = (series == 96) ? 96 : 24;

    double decade = std::pow(10.0, std::floor(std::log10(targetOhm)));
    double normTarget = targetOhm / decade;

    double bestDiff = 1e18;
    double bestVal = 0.0;
    for (int i = 0; i < count; ++i) {
        double diff = std::abs(arr[i] - normTarget);
        if (diff < bestDiff) {
            bestDiff = diff;
            bestVal = arr[i] * decade;
        }
    }

    std::string formulaStr = "Nilai standar E" + std::to_string(series) + " terdekat";
    CalcResult res = makeResult(bestVal, "Ohm", formulaStr.c_str());
    double errPct = (bestVal - targetOhm) / targetOhm * 100.0;
    res.note = "Target: " + fmtNumber(targetOhm) + " Ohm. Terdekat: " +
               fmtNumber(bestVal) + " Ohm. Error: " + fmtNumber(errPct, 4) + " %";
    return res;
}

// --- Registry untuk UI ----------------------------------------------------

// EMA (firmware): alpha = dt / (RC + dt).
// RC low-pass: fc = 1 / (2 pi R C); C dalam pF.
inline CalcResult rcLowPassFilter(double resistance, double capacitancePf) {
    if (resistance <= 0.0 || capacitancePf <= 0.0)
        return makeError("Resistansi dan kapasitansi harus > 0");
    const double capFarad = capacitancePf * 1e-12;
    const double fcHz = 1.0 / (2.0 * std::numbers::pi * resistance * capFarad);
    CalcResult res = makeResult(fcHz, "Hz", "fc = 1 / (2 pi x R x C)");
    res.note = "Tempatkan di depan pin ADC untuk anti-aliasing; "
               "pastikan fc < fsampling / 2";
    return res;
}

inline CalcResult emaAlpha(double rcTimeMs, double samplingTimeMs) {
    if (rcTimeMs <= 0.0 || samplingTimeMs <= 0.0)
        return makeError("RC time dan sampling time harus > 0");
    const double alpha = samplingTimeMs / (rcTimeMs + samplingTimeMs);
    CalcResult res = makeResult(alpha, "alpha", "alpha = dt / (RC + dt)");
    res.showEngineering = false;
    res.note = "Firmware: filtered = (alpha x new) + ((1 - alpha) x old); "
               "alpha kecil = filter lebih kuat (lebih lambat)";
    return res;
}

// Ziegler-Nichols (closed-loop) untuk PID: Kp = 0.6 Ku, Ti = 0.5 Tu, Td = 0.125 Tu.
inline CalcResult pidZieglerNichols(double ku, double tu) {
    if (ku <= 0.0 || tu <= 0.0)
        return makeError("Ku dan Tu harus lebih besar dari 0");
    const double kp = 0.6 * ku;
    const double ti = 0.5 * tu;
    const double td = 0.125 * tu;
    CalcResult res = makeResult(kp, "Kp",
                                "Kp = 0.6 x Ku, Ti = 0.5 x Tu, Td = 0.125 x Tu");
    res.showEngineering = false;
    res.note = "Ti = " + fmtNumber(ti, 8) + ", Td = " + fmtNumber(td, 8) +
               "; jadikan titik awal lalu fine-tune manual";
    return res;
}

// PID diskrit: Ki = Kp x Ts / Ti, Kd = Kp x Td / Ts (Ts dalam ms).
inline CalcResult pidDiscrete(double kp, double ti, double td,
                              double samplingTimeMs) {
    if (kp <= 0.0 || ti <= 0.0 || td < 0.0 || samplingTimeMs <= 0.0)
        return makeError("Input PID tidak valid (Kp, Ti, Ts > 0; Td >= 0)");
    const double ts = samplingTimeMs / 1000.0;
    const double ki = kp * ts / ti;
    const double kd = kp * td / ts;
    CalcResult res = makeResult(kp, "Kp",
                                "Ki = Kp x Ts / Ti, Kd = Kp x Td / Ts");
    res.showEngineering = false;
    res.note = "Kp = " + fmtNumber(kp, 8) + "\nKi = " + fmtNumber(ki, 8) +
               "\nKd = " + fmtNumber(kd, 8);
    return res;
}

// --- Registry untuk UI ----------------------------------------------------
// Satu tempat untuk menambah kalkulator baru; main.cpp tidak perlu diubah.

// Batas maksimum input per kalkulator (dipakai juga oleh UI sebagai stride).
inline constexpr int kMaxCalculatorInputs = 5;

struct CalculatorSpec {
    const char* group;
    const char* name;
    int inputCount;
    const char* inputLabels[kMaxCalculatorInputs];
    double defaults[kMaxCalculatorInputs];
    bool usesCircuit;
    CalcResult (*compute)(const double* in, CircuitType type, double pf);
    bool integerInputs[kMaxCalculatorInputs] = {};
};

inline const std::vector<CalculatorSpec>& calculatorSpecs() {
    static const std::vector<CalculatorSpec> specs = {
        {"Power", "Amps ke Watts", 2, {"Arus (A)", "Tegangan (V)", ""},
         {10.0, 12.0, 0.0}, true,
         [](const double* in, CircuitType t, double pf) {
             return ampsToWatts(in[0], in[1], t, pf); }},
        {"Power", "Amps ke kW", 2, {"Arus (A)", "Tegangan (V)", ""},
         {10.0, 12.0, 0.0}, true,
         [](const double* in, CircuitType t, double pf) {
             return ampsToKw(in[0], in[1], t, pf); }},
        {"Power", "Amps ke VA", 2, {"Arus (A)", "Tegangan (V)", ""},
         {10.0, 220.0, 0.0}, true,
         [](const double* in, CircuitType t, double) {
             return ampsToVa(in[0], in[1], t); }},
        {"Power", "Amps ke kVA", 2, {"Arus (A)", "Tegangan (V)", ""},
         {10.0, 380.0, 0.0}, true,
         [](const double* in, CircuitType t, double) {
             return ampsToKva(in[0], in[1], t); }},
        {"Power", "Watts ke Amps", 2, {"Daya (W)", "Tegangan (V)", ""},
         {1200.0, 220.0, 0.0}, true,
         [](const double* in, CircuitType t, double pf) {
             return wattsToAmps(in[0], in[1], t, pf); }},
        {"Power", "kW ke Amps", 2, {"Daya (kW)", "Tegangan (V)", ""},
         {1.2, 220.0, 0.0}, true,
         [](const double* in, CircuitType t, double pf) {
             return kwToAmps(in[0], in[1], t, pf); }},
        {"Power", "VA ke Watts", 2, {"Daya semu (VA)", "Power Factor", "", ""},
         {2200.0, 0.85, 0.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return vaToWatts(in[0], CircuitType::AC_1PHASE, in[1]); }},
        {"Power", "kW ke kVA", 2, {"Daya (kW)", "Power Factor", "", ""},
         {1.0, 0.85, 0.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return kwToKva(in[0], in[1]); }},
        {"Power", "kVA ke kW", 2, {"Daya semu (kVA)", "Power Factor", "", ""},
         {1.0, 0.85, 0.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return kvaToKw(in[0], in[1]); }},
        {"Power", "kVA ke Amps", 2, {"Daya semu (kVA)", "Tegangan (V)", ""},
         {10.0, 380.0, 0.0}, true,
         [](const double* in, CircuitType t, double) {
             return kvaToAmps(in[0], in[1], t); }},
        {"Power", "Watts ke kWh", 2, {"Daya (W)", "Waktu (jam)", ""},
         {1000.0, 2.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return wattsToKwh(in[0], in[1]); }},
        {"Power", "kWh ke Watts", 2, {"Energi (kWh)", "Waktu (jam)", ""},
         {2.0, 4.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return kwhToWatts(in[0], in[1]); }},
        {"Power", "HP ke Watts", 1, {"Horsepower (HP)", "", ""},
         {1.0, 0.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return hpToWatts(in[0]); }},
        {"Power", "Watts ke HP", 1, {"Daya (W)", "", ""},
         {746.0, 0.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return wattsToHp(in[0]); }},

        {"Hukum Ohm", "Volts ke Amps", 2, {"Tegangan (V)", "Resistansi (Ohm)", ""},
         {12.0, 100.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return voltsToAmps(in[0], in[1]); }},
        {"Hukum Ohm", "Amps ke Volts", 2, {"Arus (A)", "Resistansi (Ohm)", ""},
         {0.5, 100.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return ampsToVolts(in[0], in[1]); }},
        {"Hukum Ohm", "Volts ke Watts (V^2/R)", 2, {"Tegangan (V)", "Resistansi (Ohm)", ""},
         {12.0, 100.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return voltsToWattsResistive(in[0], in[1]); }},
        {"Hukum Ohm", "Amps ke Watts (I^2 R)", 2, {"Arus (A)", "Resistansi (Ohm)", ""},
         {2.0, 10.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return ampsToWattsResistive(in[0], in[1]); }},

        {"Baterai & Energi", "mAh ke Wh", 2, {"Kapasitas (mAh)", "Tegangan (V)", ""},
         {5000.0, 3.7, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return mahToWh(in[0], in[1]); }},
        {"Baterai & Energi", "Wh ke mAh", 2, {"Energi (Wh)", "Tegangan (V)", ""},
         {18.5, 3.7, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return whToMah(in[0], in[1]); }},
        {"Baterai & Energi", "Ah ke Wh", 2, {"Kapasitas (Ah)", "Tegangan (V)", ""},
         {5.0, 12.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return ahToWh(in[0], in[1]); }},
        {"Baterai & Energi", "Wh ke Ah", 2, {"Energi (Wh)", "Tegangan (V)", ""},
         {60.0, 12.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return whToAh(in[0], in[1]); }},
        {"Baterai & Energi", "Ah ke Coulombs", 1, {"Kapasitas (Ah)", "", ""},
         {2.0, 0.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return ahToCoulombs(in[0]); }},
        {"Baterai & Energi", "Coulombs ke Ah", 1, {"Muatan (C)", "", ""},
         {7200.0, 0.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return coulombsToAh(in[0]); }},
        {"Baterai & Energi", "Volts ke Joules", 2, {"Tegangan (V)", "Muatan (C)", ""},
         {12.0, 10.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return voltsToJoules(in[0], in[1]); }},
        {"Baterai & Energi", "Runtime Baterai", 3,
         {"Kapasitas (mAh)", "Beban (mA)", "Efisiensi (%)"},
         {2000.0, 200.0, 85.0}, false,
         [](const double* in, CircuitType, double) {
             return batteryRuntime(in[0], in[1], in[2]); }},
        {"Baterai & Energi", "Battery C-Rate", 2,
         {"Arus (mA)", "Kapasitas (mAh)", "", ""},
         {1000.0, 2000.0, 0.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return batteryCRate(in[0], in[1]); }},

        {"Embedded", "Voltage Divider", 3,
         {"Vin (V)", "R1 (Ohm)", "R2 (Ohm)"},
         {12.0, 10000.0, 4700.0}, false,
         [](const double* in, CircuitType, double) {
             return voltageDivider(in[0], in[1], in[2]); }},
        {"Embedded", "Resistor LED", 3,
         {"Vsource (V)", "Vled (V)", "Iled (mA)"},
         {5.0, 2.0, 20.0}, false,
         [](const double* in, CircuitType, double) {
             return ledResistor(in[0], in[1], in[2]); }},
        {"Embedded", "dBm ke mW", 1, {"Daya (dBm)", "", ""},
         {0.0, 0.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return dbmToMw(in[0]); }},
        {"Embedded", "mW ke dBm", 1, {"Daya (mW)", "", ""},
         {100.0, 0.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return mwToDbm(in[0]); }},
        {"Embedded", "Divider Worst-Case", 4,
         {"Vin (V)", "R1 (Ohm)", "R2 (Ohm)", "Toleransi (%)"},
         {12.0, 10000.0, 4700.0, 1.0}, false,
         [](const double* in, CircuitType, double) {
             return dividerWorstCase(in[0], in[1], in[2], in[3]); }},
        {"Embedded", "Konfigurasi Timer PWM", 4,
         {"F_clk (MHz)", "Prescaler", "F_pwm (kHz)", "Duty (%)"},
         {72.0, 72.0, 10.0, 50.0}, false,
         [](const double* in, CircuitType, double) {
             return pwmTimerConfig(in[0], in[1], in[2], in[3]); },
         {false, true, false, false}},
        {"Embedded", "Timer Input Capture", 4,
         {"F_clk (MHz)", "Prescaler", "ARR", "CCR"},
         {72.0, 72.0, 99.0, 25.0}, false,
         [](const double* in, CircuitType, double) {
             return timerInputCapture(in[0], in[1], in[2], in[3]); },
         {false, true, true, true}},
        {"Embedded", "RC Low-Pass Filter", 2,
         {"Resistansi (Ohm)", "Kapasitansi (pF)", "", ""},
         {10000.0, 100000.0, 0.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return rcLowPassFilter(in[0], in[1]); }},
        {"Embedded", "EMA Filter Alpha", 2,
         {"RC time (ms)", "Sampling (ms)", "", ""},
         {10.0, 1.0, 0.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return emaAlpha(in[0], in[1]); }},

        {"Sensor & ADC", "ADC Resolusi (LSB)", 2,
         {"V_ref (V)", "Jumlah bit (N)", "", ""},
         {3.3, 12.0, 0.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return adcResolution(in[0], in[1]); },
         {false, true, false, false}},
        {"Sensor & ADC", "ADC Kode ke Volt", 3,
         {"Kode ADC", "V_ref (V)", "Jumlah bit (N)", ""},
         {2048.0, 3.3, 12.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return adcCodeToVolt(in[0], in[1], in[2]); },
         {false, false, true, false}},
        {"Sensor & ADC", "ADC Divider (R1)", 3,
         {"V_in_max (V)", "V_adc_max (V)", "R2 (Ohm)", ""},
         {12.0, 3.3, 1000.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return adcDividerR1(in[0], in[1], in[2]); }},
        {"Sensor & ADC", "Shunt Resistor", 2,
         {"V_drop (mV)", "I_max (A)", "", ""},
         {50.0, 2.0, 0.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return shuntResistor(in[0], in[1]); }},
        {"Sensor & ADC", "Loop 4-20mA ke Volt", 1,
         {"R_load (Ohm)", "", "", ""},
         {250.0, 0.0, 0.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return currentLoop420(in[0]); }},
        {"Sensor & ADC", "I2C Pull-up (max)", 2,
         {"Rise time tr (ns)", "C_bus (pF)", "", ""},
         {300.0, 200.0, 0.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return i2cPullupMax(in[0], in[1]); }},
        {"Sensor & ADC", "NTC Thermistor (Beta)", 3,
         {"R0 pada 25degC (Ohm)", "Beta (K)", "R terukur (Ohm)", ""},
         {10000.0, 3950.0, 10000.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return ntcBeta(in[0], in[1], in[2]); }},
        {"Sensor & ADC", "PT100 ke Suhu", 1,
         {"R terukur (Ohm)", "", "", ""},
         {138.5055, 0.0, 0.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return pt100Temperature(in[0]); }},
        {"Sensor & ADC", "Skala Loop 4-20mA", 3,
         {"I terukur (mA)", "Range min", "Range max", ""},
         {12.0, 0.0, 100.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return currentLoopScaling(in[0], in[1], in[2]); }},
        {"Sensor & ADC", "Load Cell (Berat)", 4,
         {"V_exc (V)", "Sens (mV/V)", "Kapasitas (kg)", "V_meas (mV)"},
         {5.0, 2.0, 10.0, 10.0}, false,
         [](const double* in, CircuitType, double) {
             return loadCellWeight(in[0], in[1], in[2], in[3]); }},
        {"Sensor & ADC", "NTC Steinhart-Hart", 4,
         {"R (Ohm)", "Koef A", "Koef B", "Koef C"},
         {10000.0, 1.129148e-3, 2.34125e-4, 8.76741e-8}, false,
         [](const double* in, CircuitType, double) {
             return ntcSteinhartHart(in[0], in[1], in[2], in[3]); }},
        {"Sensor & ADC", "ADC Oversampling (ENOB)", 2,
         {"Base bits", "Extra bits", "", ""},
         {12.0, 2.0, 0.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return adcOversampling(in[0], in[1]); },
         {true, true, false, false}},
        {"Sensor & ADC", "Kalibrasi Sensor 2 Titik", 4,
         {"Raw 1", "Nilai 1", "Raw 2", "Nilai 2"},
         {100.0, 0.0, 900.0, 100.0}, false,
         [](const double* in, CircuitType, double) {
             return sensorCalibration(in[0], in[1], in[2], in[3]); }},

        {"PCB Design", "Trace Width IPC-2221 (Ext)", 3,
         {"Arus (A)", "Kenaikan suhu (degC)", "Tebal Cu (oz)"},
         {2.0, 10.0, 1.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return ipcTraceWidth(in[0], in[1], in[2], false); }},
        {"PCB Design", "Trace Width IPC-2221 (Int)", 3,
         {"Arus (A)", "Kenaikan suhu (degC)", "Tebal Cu (oz)"},
         {2.0, 10.0, 1.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return ipcTraceWidth(in[0], in[1], in[2], true); }},
        {"PCB Design", "Kapasitas Arus Via", 3,
         {"Diameter via (mm)", "Plating (um)", "Kenaikan suhu (degC)"},
         {0.3, 25.0, 10.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return viaCurrent(in[0], in[1], in[2]); }},
        {"PCB Design", "Microstrip Impedance (Z0)", 4,
         {"Tebal dielektrik H (mm)", "Lebar trace W (mm)", "Tebal Cu T (mm)",
          "Konstanta Er"},
         {0.2, 0.36, 0.035, 4.4}, false,
         [](const double* in, CircuitType, double) {
             return microstripZ0(in[0], in[1], in[2], in[3]); }},
        {"PCB Design", "Resistansi Trace", 4,
         {"Panjang L (mm)", "Lebar W (mm)", "Tebal Cu (oz)", "Arus (A)"},
         {100.0, 1.0, 1.0, 1.0}, false,
         [](const double* in, CircuitType, double) {
             return traceResistance(in[0], in[1], in[2], in[3]); }},
        {"PCB Design", "PCB Annular Ring", 3,
         {"Pad dia (mm)", "Drill dia (mm)", "Fab tol (mm)", ""},
         {0.6, 0.3, 0.05, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return annularRing(in[0], in[1], in[2]); }},
        {"PCB Design", "Trace L/C (Microstrip)", 4,
         {"Width (mm)", "Height (mm)", "Thickness (mm)", "Er"},
         {0.2, 0.2, 0.035, 4.4}, false,
         [](const double* in, CircuitType, double) {
             return traceLC(in[0], in[1], in[2], in[3]); }},
        {"PCB Design", "Differential Pair Impedance", 3,
         {"Z0 (Ohm)", "Spacing (mm)", "Height (mm)", ""},
         {50.0, 0.2, 0.2, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return diffPairImpedance(in[0], in[1], in[2]); }},

        {"Thermal", "Junction Temperature (Tj)", 4,
         {"Ta (degC)", "Disipasi P (W)", "Rth_JA (degC/W)", "Tj_max (degC)"},
         {25.0, 1.0, 50.0, 125.0}, false,
         [](const double* in, CircuitType, double) {
             return junctionTemperature(in[0], in[1], in[2], in[3]); }},

        {"Power Elektronika", "Buck Duty Cycle", 3,
         {"Vin (V)", "Vout (V)", "Vd diode (V)", ""},
         {12.0, 5.0, 0.5, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return buckDutyCycle(in[0], in[1], in[2]); }},
        {"Power Elektronika", "Boost Duty Cycle", 3,
         {"Vin (V)", "Vout (V)", "Vd diode (V)", ""},
         {5.0, 12.0, 0.5, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return boostDutyCycle(in[0], in[1], in[2]); }},
        {"Power Elektronika", "Feedback Divider (R1)", 3,
         {"Vout target (V)", "Vref (V)", "R_bottom (Ohm)", ""},
         {5.0, 1.25, 10000.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return feedbackDividerR1(in[0], in[1], in[2]); }},
        {"Power Elektronika", "Buck Induktor (L)", 4,
         {"Vin (V)", "Vout (V)", "fsw (kHz)", "I_ripple (A)"},
         {12.0, 5.0, 500.0, 0.5}, false,
         [](const double* in, CircuitType, double) {
             return buckInductor(in[0], in[1], in[2], in[3]); }},
        {"Power Elektronika", "Boost Induktor (L)", 4,
         {"Vin (V)", "Vout (V)", "fsw (kHz)", "I_ripple (A)"},
         {5.0, 12.0, 500.0, 0.3}, false,
         [](const double* in, CircuitType, double) {
             return boostInductor(in[0], in[1], in[2], in[3]); }},
        {"Power Elektronika", "Buck Output Cap (C)", 3,
         {"I_ripple (A)", "fsw (kHz)", "V_ripple (mV)", ""},
         {0.5, 500.0, 10.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return buckOutputCap(in[0], in[1], in[2]); }},
        {"Power Elektronika", "Boost Output Cap (C)", 5,
         {"Vin (V)", "Vout (V)", "Iout (A)", "fsw (kHz)", "V_ripple (mV)"},
         {5.0, 12.0, 1.0, 500.0, 10.0}, false,
         [](const double* in, CircuitType, double) {
             return boostOutputCap(in[0], in[1], in[2], in[3], in[4]); }},
        {"Power Elektronika", "Efisiensi Konverter", 4,
         {"Vin (V)", "Iin (A)", "Vout (V)", "Iout (A)"},
         {12.0, 1.0, 5.0, 2.0}, false,
         [](const double* in, CircuitType, double) {
             return converterEfficiency(in[0], in[1], in[2], in[3]); }},
        {"Power Elektronika", "Buck Cap ESR Loss", 2,
         {"I_ripple (A)", "ESR (mOhm)", "", ""},
         {0.5, 50.0, 0.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return buckCapRmsLoss(in[0], in[1]); }},
        {"Power Elektronika", "Boost Cap ESR Loss", 4,
         {"Vin (V)", "Vout (V)", "Iout (A)", "ESR (mOhm)"},
         {5.0, 12.0, 1.0, 50.0}, false,
         [](const double* in, CircuitType, double) {
             return boostCapRmsLoss(in[0], in[1], in[2], in[3]); }},

        {"Control System", "Tuning PID (Ziegler-Nichols)", 2,
         {"Ku", "Tu (detik)", "", ""},
         {10.0, 2.0, 0.0, 0.0}, false,
         [](const double* in, CircuitType, double) {
             return pidZieglerNichols(in[0], in[1]); }},
        {"Control System", "Discrete PID Coefficients", 4,
         {"Kp", "Ti (detik)", "Td (detik)", "Ts (ms)"},
         {6.0, 1.0, 0.25, 10.0}, false,
         [](const double* in, CircuitType, double) {
             return pidDiscrete(in[0], in[1], in[2], in[3]); }},
        {"Control System", "PID Anti-Windup (Clamp)", 4,
         {"Kp", "Ki", "Max Output", "Min Output"},
         {6.0, 0.06, 255.0, -255.0}, false,
         [](const double* in, CircuitType, double) {
             return pidAntiWindup(in[0], in[1], in[2], in[3]); }},
         {"Radio & RF", "Free Space Path Loss", 2,
          {"Jarak (km)", "Frekuensi (MHz)", "", ""},
          {1.0, 100.0, 0.0, 0.0}, false,
          [](const double* in, CircuitType, double) {
              return Vektorix::RFCalc::fspl(in[0], in[1]); }},
         {"Radio & RF", "VSWR to Return Loss", 1,
          {"VSWR", "", "", ""},
          {2.0, 0.0, 0.0, 0.0}, false,
          [](const double* in, CircuitType, double) {
              return Vektorix::RFCalc::vswrToReturnLoss(in[0]); }},
         {"Radio & RF", "Noise Figure to Temp", 1,
          {"NF (dB)", "", "", ""},
          {3.0, 0.0, 0.0, 0.0}, false,
          [](const double* in, CircuitType, double) {
              return Vektorix::RFCalc::nfToNoiseTemp(in[0]); }},
         {"Radio & RF", "Antenna Wavelength", 2,
          {"Frekuensi (MHz)", "Velocity Factor", "", ""},
          {100.0, 0.95, 0.0, 0.0}, false,
          [](const double* in, CircuitType, double) {
              return Vektorix::RFCalc::antennaLength(in[0], in[1]); }},
         {"Komponen", "Resistor E24/E96 Terdekat", 2,
          {"Target (Ohm)", "Seri (24/96)", "", ""},
          {10000.0, 24.0, 0.0, 0.0}, false,
          [](const double* in, CircuitType, double) {
              return findNearestStandardResistor(in[0], static_cast<int>(std::lround(in[1]))); },
          {false, true, false, false}},
          {"Telecom & EMC", "OFDM Parameters", 3,
           {"Bandwidth (MHz)", "FFT Size (N)", "CP Ratio (0-1)", ""},
           {20.0, 1024.0, 0.25, 0.0}, false,
           [](const double* in, CircuitType, double) {
               return Vektorix::RFCalc::ofdmParams(in[0], in[1], in[2]); },
           {false, true, false, false}},
          {"Telecom & EMC", "GSM TDMA Time Slot", 3,
           {"Slot Duration (ms)", "Guard Period (us)", "Bits per Slot", ""},
           {0.577, 30.5, 156.25, 0.0}, false,
           [](const double* in, CircuitType, double) {
               return Vektorix::RFCalc::gsmTimeSlot(in[0], in[1], in[2]); }},
          {"Telecom & EMC", "FDMA Channel Capacity", 3,
           {"Total BW (kHz)", "Channel Spacing (kHz)", "Guard Band (kHz)", ""},
           {200.0, 25.0, 5.0, 0.0}, false,
           [](const double* in, CircuitType, double) {
               return Vektorix::RFCalc::fdmaCapacity(in[0], in[1], in[2]); }},

          {"Signal Processing", "FFT Parameters", 2,
           {"Sampling Rate (kHz)", "FFT Size (N)", "", ""},
           {48.0, 1024.0, 0.0, 0.0}, false,
           [](const double* in, CircuitType, double) {
               return Vektorix::RFCalc::fftParameters(in[0], static_cast<int>(std::lround(in[1]))); },
           {false, true, false, false}},

          {"EMC & Shielding", "Shielding Effectiveness", 3,
           {"Frekuensi (MHz)", "Ketebalan (mm)", "Sigma rel (vs Cu)", ""},
           {100.0, 1.0, 1.0, 0.0}, false,
           [](const double* in, CircuitType, double) {
               return Vektorix::RFCalc::shieldingEffectiveness(in[0], in[1], in[2]); }},
          {"EMC & Shielding", "Radiated Emission (Loop)", 4,
           {"Frekuensi (MHz)", "Loop Area (cm2)", "Arus (mA)", "Jarak (m)"},
           {100.0, 1.0, 10.0, 3.0}, false,
           [](const double* in, CircuitType, double) {
               return Vektorix::RFCalc::radiatedEmission(in[0], in[1], in[2], in[3]); }},
          {"EMC & Shielding", "Crosstalk (NEXT)", 4,
           {"Spacing (mm)", "Height (mm)", "Rise Time (ns)", "Prop Delay (ns)"},
           {0.2, 0.2, 1.0, 0.5}, false,
           [](const double* in, CircuitType, double) {
               return Vektorix::RFCalc::crosstalkNext(in[0], in[1], in[2], in[3]); }},
    };
    return specs;
}

} // namespace ElectricalCalc

} // namespace Vektorix
